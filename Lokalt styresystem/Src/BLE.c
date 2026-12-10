// STM32F303VCT6: PA9 TX, PA10 RX, PF6 reset, 115200 8N1.
// The IRQ receives bytes. Main parses events and sends commands.

#include <stdint.h>
#include <string.h>
#include <cmsis_boot/stm32f30x.h>
#include <cmsis_lib/stm32f30x_gpio.h>
#include <cmsis_lib/stm32f30x_usart.h>
#include <cmsis_lib/stm32f30x_rcc.h>
#include "BLE.h"
#include "GATT.h"

extern volatile uint32_t tick;
extern volatile uint16_t active;

// Save the HCI reply so GATT can read the returned handles.
volatile uint16_t ble_event_len = 0;
uint8_t ble_event[258];

// Main checks this result after BLE_Init().
volatile int ble_status = BLE_NOT_READY;

// Keep the next RX write until main reads it.
volatile uint8_t ble_data[BLE_MAX_DATA];
volatile uint8_t ble_data_len = 0;
volatile uint8_t ble_data_ready = 0;
volatile uint8_t ble_connected = 0;
volatile uint8_t ble_notify_enabled = 0;
volatile uint16_t ble_connection_handle = 0xFFFF;
volatile uint16_t ble_service_handle = 0;
volatile uint16_t ble_rx_char_handle = 0;
volatile uint16_t ble_tx_char_handle = 0;

#define UART_RX_MASK (BLE_UART_RX_SIZE - 1u)
#define UART_RX_GAP  0x01u
#define UART_RX_LOSS 0x02u
#define UART_ERRORS (USART_FLAG_ORE | USART_FLAG_FE | USART_FLAG_NE | USART_FLAG_PE)

// The IRQ moves head when it saves a byte. Main moves tail after reading it.
static volatile uint8_t uart_rx_data[BLE_UART_RX_SIZE];
static volatile uint8_t uart_rx_marks[BLE_UART_RX_SIZE];
static volatile uint16_t uart_rx_head;
static volatile uint16_t uart_rx_tail;
static uint32_t uart_rx_last_tick;
static uint8_t uart_rx_have_tick;
static uint8_t uart_rx_loss_pending;

// Only this IRQ reads the UART receive register.
void USART1_IRQHandler(void)
{
    uint32_t flags = USART1->ISR;
    uint32_t errors = flags & UART_ERRORS;

    // Clear UART errors and mark the loss for the next saved byte.
    if (errors) {
        USART_ClearFlag(USART1, errors);
        uart_rx_loss_pending = 1;
    }

    // RXNE means a byte is ready to read.
    if (!(flags & USART_FLAG_RXNE)) return;

    uint8_t byte = (uint8_t)USART_ReceiveData(USART1);
    if (errors) return;

    uint16_t head = uart_rx_head;
    uint16_t next = (uint16_t)((head + 1u) & UART_RX_MASK);
    // Leave one slot empty to tell a full buffer from an empty one.
    if (next == uart_rx_tail) {
        uart_rx_loss_pending = 1;
        return;
    }

    uint32_t now = tick;
    uint8_t marks = uart_rx_loss_pending ? UART_RX_LOSS : 0;
    // Mark a gap over 100 ms once we have a previous byte to compare.
    if (uart_rx_have_tick && (uint32_t)(now - uart_rx_last_tick) > 100u) {
        marks |= UART_RX_GAP;
    }
    uart_rx_last_tick = now;
    uart_rx_have_tick = 1;

    // Save the byte and its marks before moving head.
    uart_rx_data[head] = byte;
    uart_rx_marks[head] = marks;
    __DMB();
    uart_rx_head = next;
    uart_rx_loss_pending = 0;
}

// Main reads the bytes saved in the queue.
static uint8_t uart_receive_byte(uint8_t *data, uint8_t *marks)
{
    uint16_t tail = uart_rx_tail;

    if (tail == uart_rx_head) {
        return 0;
    }
    // Read the byte and its marks before freeing the slot.
    __DMB();
    *data = uart_rx_data[tail];
    *marks = uart_rx_marks[tail];
    __DMB();
    uart_rx_tail = (uint16_t)((tail + 1u) & UART_RX_MASK);
    return 1;
}

// BlueNRG commands send UUID bytes in reverse order.
static const uint8_t service_uuid[16] = {
    0x9E, 0xCA, 0xDC, 0x24, 0x0E, 0xE5, 0xA9, 0xE0,
    0x93, 0xF3, 0xA3, 0xB5, 0x01, 0x00, 0x40, 0x6E
};

static const uint8_t advertise[] = {
    0x01, 0x83, 0xFC, 0x19, 0x00, 0x00, 0x08, 0x00, 0x09, 0x00, 0x00,
    0x0C, 0x09, 'B', 'L', 'E', ' ', '6', ' ', 'c', 'l', 'i', 'c', 'k',
    0x00, 0x00, 0x00, 0x00, 0x00
};

static uint8_t event_packet[258];
static uint16_t event_pos;
static uint16_t event_total;
static uint8_t command_busy;
static uint8_t command_done;
static int command_result;
static uint16_t expected_opcode;
static uint8_t initialized;
static uint8_t restart_advertising;

// A zero token means there is no reference waiting for main.
static int32_t pending_reference_mm;
static uint32_t pending_reference_token;

static uint16_t read_le16(const uint8_t *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t read_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void write_le16(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static void handle_attribute_modified(const uint8_t *p, uint16_t length)
{
    uint16_t connection;
    uint16_t attribute;
    uint16_t offset;
    uint16_t count;
    uint16_t data_start;
    uint8_t i;

    if (length < 12) {
        return;
    }
    connection = read_le16(p + 5);
    attribute = read_le16(p + 7);
    offset = read_le16(p + 9);

    // BlueNRG supports both length layouts. Require an exact event size.
    if (length >= 13 && (uint16_t)(13u + read_le16(p + 11)) == length) {
        count = read_le16(p + 11);
        data_start = 13;
    } else if ((uint16_t)(12u + p[11]) == length) {
        count = p[11];
        data_start = 12;
    } else {
        return;
    }

    // Accept complete writes from the current connection.
    if (offset != 0) {
        return;
    }
    if (ble_connected && connection != ble_connection_handle) {
        return;
    }

    // The TX CCCD turns notifications on or off.
    if (ble_tx_char_handle && attribute == ble_tx_char_handle + 2u) {
        if (count != 2) {
            return;
        }
        ble_connection_handle = connection;
        ble_connected = 1;
        ble_notify_enabled = (uint8_t)(p[data_start] & 0x01u);
        return;
    }

    // Keep one reference write until main consumes it.
    if (gatt_handles[GATT_REFERENCE_WRITE].value &&
        attribute == gatt_handles[GATT_REFERENCE_WRITE].value) {
        uint32_t reference_mm;
        uint32_t token;

        if (count != 8) {
            return;
        }
        reference_mm = read_le32(p + data_start);
        token = read_le32(p + data_start + 4);
        if (reference_mm < 200u || reference_mm > 1200u || token == 0) {
            return;
        }
        if (pending_reference_token) {
            return;
        }
        ble_connection_handle = connection;
        ble_connected = 1;
        pending_reference_mm = (int32_t)reference_mm;
        pending_reference_token = token;
        return;
    }

    // Keep one RX packet. Main handles Start and Stop commands.
    if (!ble_rx_char_handle || attribute != ble_rx_char_handle + 1u) {
        return;
    }
    if (count == 0 || count > BLE_MAX_DATA) {
        return;
    }
    ble_connection_handle = connection;
    ble_connected = 1;
    if (ble_data_ready) {
        return;
    }
    for (i = 0; i < count; i++) {
        ble_data[i] = p[data_start + i];
    }
    ble_data_len = (uint8_t)count;
    ble_data_ready = 1;
}

static void handle_event(const uint8_t *p, uint16_t length)
{
    // Command Complete carries the reply to the current HCI command.
    if (command_busy && !command_done && length >= 7 && p[1] == 0x0E &&
        read_le16(p + 4) == expected_opcode) {
        memcpy(ble_event, p, length);
        ble_event_len = length;
        command_result = p[6];
        command_done = 1;
        return;
    }

    // Command Status only completes the command when it reports an error.
    if (command_busy && !command_done && length == 7 && p[1] == 0x0F &&
        read_le16(p + 5) == expected_opcode && p[3] != 0) {
        memcpy(ble_event, p, length);
        ble_event_len = length;
        command_result = p[3];
        command_done = 1;
        return;
    }

    switch (p[1]) {
        case 0x3E: // LE connection complete.
            if (length >= 8 && (p[3] == 0x01 || p[3] == 0x0A) && p[4] == 0) {
                ble_connection_handle = read_le16(p + 5);
                ble_connected = 1;
                ble_notify_enabled = 0;
                restart_advertising = 0;
            }
            break;

        case 0x05: // Disconnection complete.
            if (length == 7 && p[3] == 0 &&
                (!ble_connected || read_le16(p + 4) == ble_connection_handle))
            {
                ble_connected = 0;
                ble_notify_enabled = 0;
                ble_connection_handle = 0xFFFF;
                ble_data_ready = 0;
                ble_data_len = 0;
                pending_reference_token = 0;
                restart_advertising = 1;
            }
            break;

        case 0xFF: // BlueNRG attribute modified.
            if (length >= 5 && read_le16(p + 3) == 0x0C01) {
                handle_attribute_modified(p, length);
            }
            break;
    }
}

// Use the same parser during HCI commands and normal BLE polling.
static void consume_byte(uint8_t byte, uint8_t transport_marks)
{
    // Drop a partial event after a lost byte or a long pause.
    if ((transport_marks & UART_RX_LOSS) ||
        (event_pos && (transport_marks & UART_RX_GAP))) {
        event_pos = 0;
        event_total = 0;
    }
    // An HCI event starts with packet type 0x04.
    if (event_pos == 0 && byte != 0x04) {
        return;
    }

    event_packet[event_pos++] = byte;

    // The third header byte gives the number of payload bytes.
    if (event_pos == 3) {
        event_total = (uint16_t)(3u + event_packet[2]);
    }
    if (event_total && event_pos == event_total) {
        handle_event(event_packet, event_total);
        event_pos = 0;
        event_total = 0;
    }
}

static void receive_available(void)
{
    uint8_t byte;
    uint8_t marks;

    while (uart_receive_byte(&byte, &marks)) {
        consume_byte(byte, marks);
    }
}

// Sending on USART1 and reading bytes from the RX queue.
void USART1_skriv(uint8_t data)
{
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET) {
    }
    USART_SendData(USART1, data);
}

void USART1_skriv_buffer(const uint8_t *data, uint16_t length)
{
    for (uint16_t i = 0; i < length; i++) {
        USART1_skriv(data[i]);
    }

    // Wait until USART1 has sent the last byte.
    while (USART_GetFlagStatus(USART1, USART_FLAG_TC) == RESET) {
    }
}

uint8_t USART1_les(void)
{
    uint8_t data;
    while (!USART1_prov_les(&data)) {
    }
    return data;
}

uint8_t USART1_prov_les(uint8_t *data)
{
    uint8_t marks;
    if (!data) return 0;
    return uart_receive_byte(data, &marks);
}

enum {
    BLE_RESET_HOLD_MS = 30,
    BLE_STARTUP_WAIT_MS = 1000,
    BLE_COMMAND_TIMEOUT_MS = 1000
};

void BLE_reset(uint8_t run)
{
    if (run) {
        GPIO_SetBits(GPIOF, GPIO_Pin_6);
    } else {
        pending_reference_token = 0;
        GPIO_ResetBits(GPIOF, GPIO_Pin_6);
    }
}

void BLE_poll(void)
{
    receive_available();
    if (!initialized || !restart_advertising || command_busy) return;

    // Advertise again with the same GATT service after disconnect.
    restart_advertising = 0;
    BLE_command(advertise, sizeof(advertise));
}

int BLE_command(const uint8_t *cmd, uint16_t length)
{
    if (__get_IPSR() != 0u) return BLE_ISR_CONTEXT;
    if (!cmd || length < 4 || cmd[0] != 0x01 || length != 4u + cmd[3]) {
        return BLE_BAD_ARGUMENT;
    }
    if (command_busy) return BLE_BUSY;

    // Process buffered events before starting a new command.
    receive_available();
    command_busy = 1;
    command_done = 0;
    command_result = BLE_TIMEOUT;
    // Match the reply to the command we just sent.
    expected_opcode = read_le16(cmd + 1);
    ble_event_len = 0;

    USART1_skriv_buffer(cmd, length);
    uint32_t started = tick;

    // Keep reading events while waiting for the command reply.
    while ((uint32_t)(tick - started) < BLE_COMMAND_TIMEOUT_MS) {
        receive_available();
        if (command_done) break;
    }

    command_busy = 0;
    if (!command_done) {
        // Clear a partial event if the command timed out.
        event_pos = 0;
        event_total = 0;
    }
    return command_result;
}

int BLE_read_data(uint8_t *data, uint8_t capacity, uint8_t *length)
{
    if (__get_IPSR() != 0u) return BLE_ISR_CONTEXT;
    if (!data || !length) return BLE_BAD_ARGUMENT;

    *length = 0;
    if (!ble_data_ready) return 0;
    if (capacity < ble_data_len) return BLE_BAD_ARGUMENT;

    *length = ble_data_len;
    for (uint8_t i = 0; i < *length; i++) {
        data[i] = ble_data[i];
    }

    // The packet has been copied and the slot can be reused.
    ble_data_ready = 0;
    return 1;
}

int BLE_read_reference(int32_t *reference_mm, uint32_t *token)
{
    if (__get_IPSR() != 0u) return BLE_ISR_CONTEXT;
    if (!reference_mm || !token) return BLE_BAD_ARGUMENT;
    if (!pending_reference_token) return 0;

    *reference_mm = pending_reference_mm;
    *token = pending_reference_token;
    pending_reference_token = 0;
    return 1;
}

int BLE_send(const uint8_t *data, uint8_t length)
{
    if (!data || length == 0 || length > BLE_MAX_DATA) return BLE_BAD_ARGUMENT;
    if (!ble_service_handle || !ble_tx_char_handle) return BLE_NOT_READY;

    // Update the TX characteristic. A subscribed client gets a notification.
    uint8_t cmd[10 + BLE_MAX_DATA] = {0x01, 0x06, 0xFD};
    cmd[3] = (uint8_t)(6u + length);
    write_le16(cmd + 4, ble_service_handle);
    write_le16(cmd + 6, ble_tx_char_handle);
    cmd[8] = 0; // Start at the first byte of the value.
    cmd[9] = length;
    memcpy(cmd + 10, data, length);

    return BLE_command(cmd, (uint16_t)(10u + length));
}

// Set up USART1 while the BLE module is held in reset.
void BLE_oppstart(void)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef uart;

    NVIC_DisableIRQ(USART1_IRQn);
    NVIC_ClearPendingIRQ(USART1_IRQn);
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_GPIOA | RCC_AHBPeriph_GPIOF, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1, ENABLE);

    // PF6 holds the BLE module in reset when low.
    GPIO_ResetBits(GPIOF, GPIO_Pin_6);
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = GPIO_Pin_6;
    gpio.GPIO_Mode = GPIO_Mode_OUT;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_Speed = GPIO_Speed_Level_1;
    gpio.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_Init(GPIOF, &gpio);

    // PA9 is USART1 TX, and PA10 is USART1 RX.
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = GPIO_Pin_9 | GPIO_Pin_10;
    gpio.GPIO_Mode = GPIO_Mode_AF;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_Speed = GPIO_Speed_Level_1;
    gpio.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_Init(GPIOA, &gpio);
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource9, GPIO_AF_7);
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource10, GPIO_AF_7);

    RCC_APB2PeriphResetCmd(RCC_APB2Periph_USART1, ENABLE);
    RCC_APB2PeriphResetCmd(RCC_APB2Periph_USART1, DISABLE);

    USART_StructInit(&uart);
    uart.USART_BaudRate = 115200;
    uart.USART_WordLength = USART_WordLength_8b;
    uart.USART_StopBits = USART_StopBits_1;
    uart.USART_Parity = USART_Parity_No;
    uart.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    uart.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_Init(USART1, &uart);

    // Start with an empty queue before enabling RX interrupts.
    uart_rx_head = 0;
    uart_rx_tail = 0;
    uart_rx_last_tick = 0;
    uart_rx_have_tick = 0;
    uart_rx_loss_pending = 0;

    USART_ClearFlag(USART1, UART_ERRORS);
    USART_Cmd(USART1, ENABLE);
    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
    USART_ITConfig(USART1, USART_IT_ERR, ENABLE);
    USART_ITConfig(USART1, USART_IT_PE, ENABLE);
    NVIC_ClearPendingIRQ(USART1_IRQn);
    NVIC_SetPriority(USART1_IRQn, 0);
    NVIC_EnableIRQ(USART1_IRQn);
}

void USART1_oppstart(void)
{
    BLE_oppstart();
}

void BLE_start(void)
{
    GPIO_SetBits(GPIOF, GPIO_Pin_6);
}

static void clear_ble_state(void)
{
    ble_event_len = 0;
    ble_status = BLE_NOT_READY;

    ble_data_ready = 0;
    ble_data_len = 0;
    pending_reference_token = 0;
    ble_connected = 0;
    ble_notify_enabled = 0;
    ble_connection_handle = 0xFFFF;
    ble_service_handle = 0;
    ble_rx_char_handle = 0;
    ble_tx_char_handle = 0;

    event_pos = 0;
    event_total = 0;
    command_busy = 0;
    command_done = 0;
    initialized = 0;
    restart_advertising = 0;
}

static void wait_for_module_start(void)
{
    // Keep the module in reset before releasing PF6.
    uint32_t now = tick;
    while ((uint32_t)(tick - now) < BLE_RESET_HOLD_MS) {
    }
    BLE_start();

    // Read out the startup bytes while the module gets ready.
    uint8_t data;
    now = tick;
    while ((uint32_t)(tick - now) < BLE_STARTUP_WAIT_MS) {
        USART1_prov_les(&data);
    }

    // Empty the queue before sending the first command.
    while (USART1_prov_les(&data)) {
    }
    USART_ClearFlag(USART1, USART_FLAG_ORE | USART_FLAG_FE | USART_FLAG_NE);
}

void BLE_Init(void)
{
    clear_ble_state();
    BLE_oppstart();
    wait_for_module_start();

    ble_status = BLE_advertising_init();
    initialized = (uint8_t)(ble_status == BLE_OK);
}

static int returned_handle(volatile uint16_t *handle)
{
    if (ble_event_len < 9) return BLE_BAD_RESPONSE;

    uint16_t value = read_le16(ble_event + 7);
    if (value == 0) return BLE_BAD_RESPONSE;

    *handle = value;
    return BLE_OK;
}

int BLE_advertising_init(void)
{
    static const uint8_t set_address[] = {
        0x01, 0x0C, 0xFC, 0x08,
        0x00, 0x06,
        0x03, 0xEE, 0x00, 0xE1, 0x80, 0x02
    };
    static const uint8_t gatt_init[] = {0x01, 0x01, 0xFD, 0x00};

    // Peripheral role, privacy off and 11 bytes for the device name.
    static const uint8_t gap_init[] = {
        0x01, 0x8A, 0xFC, 0x03,
        0x01, 0x00, 0x0B
    };

    // Enable the controller and GATT events used by the receive handler.
    static const uint8_t hci_events[] = {
        0x01, 0x01, 0x0C, 0x08, 0x10, 0xE0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20
    };
    static const uint8_t gatt_events[] = {
        0x01, 0x0A, 0xFD, 0x04, 0x01, 0x00, 0x00, 0x00
    };

    static const struct {
        const uint8_t *data;
        uint16_t length;
    } setup_commands[] = {
        {set_address, sizeof(set_address)},
        {gatt_init, sizeof(gatt_init)},
        {gap_init, sizeof(gap_init)},
        {hci_events, sizeof(hci_events)},
        {gatt_events, sizeof(gatt_events)}
    };

    // Stop setup if any of the commands fails.
    for (uint8_t i = 0; i < sizeof(setup_commands) / sizeof(setup_commands[0]); i++) {
        int status = BLE_command(setup_commands[i].data, setup_commands[i].length);
        if (status != BLE_OK) return status;
    }

    // Add the primary service and save its handle.
    uint8_t add_service[23] = {0x01, 0x02, 0xFD, 0x13, 0x02};
    memcpy(add_service + 5, service_uuid, sizeof(service_uuid));
    add_service[21] = 0x01;
    add_service[22] = GATT_Table_RecordCount();
    int status = BLE_command(add_service, sizeof(add_service));
    if (status != BLE_OK) return status;

    status = returned_handle(&ble_service_handle);
    if (status != BLE_OK) return status;

    status = GATT_Table_Create();
    if (status != BLE_OK) return status;

    // Fill the initial values before advertising.
    status = GATT_Table_UpdateUptime();
    if (status != BLE_OK) return status;

    static const uint8_t greeting[] = {'R', 'E', 'A', 'D', 'Y'};
    status = BLE_send(greeting, sizeof(greeting));
    if (status != BLE_OK) return status;

    // Put the service UUID in the scan response and start advertising.
    uint8_t scan_response[36] = {0x01, 0x09, 0x20, 0x20, 0x12, 0x11, 0x07};
    memcpy(scan_response + 7, service_uuid, sizeof(service_uuid));
    status = BLE_command(scan_response, sizeof(scan_response));
    if (status != BLE_OK) return status;

    return BLE_command(advertise, sizeof(advertise));
}

void BLE_echo_task(void)
{
    uint8_t packet[BLE_MAX_DATA];
    uint8_t length;

    // Test the connection by sending the received packet back.
    BLE_poll();
    if (BLE_read_data(packet, sizeof(packet), &length) == 1) {
        BLE_send(packet, length);
    }
}

void BLE_control_task(void)
{
    uint8_t data[BLE_MAX_DATA];
    uint8_t length;

    BLE_poll();
    if (BLE_read_data(data, sizeof(data), &length) != 1) return;
    if (length != 4 || data[0] != 0xA5 || data[1] != 1) return;

    switch (data[3]) {
    case 2: // Start
        active = 1;
        break;
    case 3: // Stop
        active = 0;
        break;
    }
}

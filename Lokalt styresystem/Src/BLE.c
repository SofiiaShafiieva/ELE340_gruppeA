/*
 * BLE exchange with an interrupt-driven UART receive queue.
 * STM32F303VCT6, SPL, PA9 TX / PA10 RX, PF6 reset, 115200 8N1.
 * Only USART1_IRQHandler reads the hardware receive register.
 * BLE_poll, BLE_command and BLE_echo_task run in main, not in an interrupt.
 */

#include<stdint.h>
#include <string.h>
#include <cmsis_boot/stm32f30x.h>
#include <cmsis_lib/stm32f30x_gpio.h>
#include <cmsis_lib/stm32f30x_usart.h>
#include <cmsis_lib/stm32f30x_rcc.h>
#include"BLE.h"
#include"GATT.h"

#define RX_BUFFER_SIZE 256
volatile uint8_t rx_buffer[RX_BUFFER_SIZE];
volatile uint16_t rx_count = 0;
extern volatile uint32_t tick;
volatile uint8_t ble_rx[256];
volatile uint16_t ble_rx_count=0;
volatile uint16_t ble_event_len = 0;
volatile int ble_status = 0;
volatile uint8_t ble_step = 0;
uint8_t ble_event[258];
volatile uint8_t ble_trace[258];
volatile uint16_t ble_trace_count = 0;
volatile uint32_t ble_errors = 0;

volatile uint8_t ble_data[BLE_MAX_DATA];
volatile uint8_t ble_data_len = 0;
volatile uint8_t ble_data_ready = 0;
volatile uint32_t ble_packets_received = 0;
volatile uint32_t ble_packets_dropped = 0;
volatile uint8_t ble_connected = 0;
volatile uint8_t ble_notify_enabled = 0;
volatile uint16_t ble_connection_handle = 0xFFFF;
volatile uint16_t ble_service_handle = 0;
volatile uint16_t ble_rx_char_handle = 0;
volatile uint16_t ble_tx_char_handle = 0;

#if BLE_UART_RX_SIZE < 2 || (BLE_UART_RX_SIZE & (BLE_UART_RX_SIZE - 1u)) != 0
#error "BLE_UART_RX_SIZE must be a power of two"
#endif
#define UART_RX_MASK (BLE_UART_RX_SIZE - 1u)
#define UART_RX_GAP  0x01u
#define UART_RX_LOSS 0x02u
#define UART_ERRORS (USART_FLAG_ORE | USART_FLAG_FE | USART_FLAG_NE | USART_FLAG_PE)

static volatile uint8_t uart_rx_data[BLE_UART_RX_SIZE];
static volatile uint8_t uart_rx_marks[BLE_UART_RX_SIZE];
static volatile uint16_t uart_rx_head;
static volatile uint16_t uart_rx_tail;
static uint32_t uart_rx_last_tick;
static uint8_t uart_rx_have_tick;
static uint8_t uart_rx_loss_pending;

volatile uint32_t usart1_rx_irq_count;
volatile uint32_t usart1_rx_error_count;
volatile uint32_t usart1_rx_error_flags;
volatile uint32_t usart1_rx_dropped;
volatile uint16_t usart1_rx_high_water;
volatile int ble_echo_status = 0;
extern volatile uint16_t active;

/* Single producer: this IRQ. It saves bytes and returns; no HCI commands,
   sensor operations, waiting or application callbacks are executed here. */
void USART1_IRQHandler(void)
{
    for (;;)
    {
        uint32_t flags = USART1->ISR;
        uint32_t errors = flags & UART_ERRORS;
        uint16_t next;
        uint16_t used;
        uint8_t byte;
        uint8_t marks = 0;
        uint32_t now;

        if (errors)
        {
            usart1_rx_error_count++;
            usart1_rx_error_flags |= errors;
            uart_rx_loss_pending = 1;
            USART_ClearFlag(USART1, errors);
        }
        if (!(flags & USART_FLAG_RXNE)) break;

        byte = (uint8_t)USART_ReceiveData(USART1);
        usart1_rx_irq_count++;
        now = tick;
        if (uart_rx_have_tick && (uint32_t)(now - uart_rx_last_tick) > 100u)
            marks |= UART_RX_GAP;
        uart_rx_last_tick = now;
        uart_rx_have_tick = 1;

        /* Do not deliver a byte with bad parity, framing or noise to HCI. */
        if (errors & (USART_FLAG_FE | USART_FLAG_NE | USART_FLAG_PE)) continue;
        if (uart_rx_loss_pending) marks |= UART_RX_LOSS;

        next = (uint16_t)((uart_rx_head + 1u) & UART_RX_MASK);
        if (next == uart_rx_tail)
        {
            usart1_rx_dropped++;
            uart_rx_loss_pending = 1;
            continue;
        }
        uart_rx_data[uart_rx_head] = byte;
        uart_rx_marks[uart_rx_head] = marks;
        __DMB();
        uart_rx_head = next;
        uart_rx_loss_pending = 0;
        used = (uint16_t)((next - uart_rx_tail) & UART_RX_MASK);
        if (used > usart1_rx_high_water) usart1_rx_high_water = used;
    }
}

/* Single consumer: main (including BLE_command). Never reads hardware RDR. */
static uint8_t uart_receive_byte(uint8_t *data, uint8_t *marks)
{
    uint16_t tail = uart_rx_tail;
    if (tail == uart_rx_head) return 0;
    __DMB();
    *data = uart_rx_data[tail];
    *marks = uart_rx_marks[tail];
    __DMB();
    uart_rx_tail = (uint16_t)((tail + 1u) & UART_RX_MASK);
    return 1;
}

/* UUIDs are sent least significant byte first in BlueNRG commands. */
static const uint8_t service_uuid[16] = {
    0x9E,0xCA,0xDC,0x24,0x0E,0xE5,0xA9,0xE0,
    0x93,0xF3,0xA3,0xB5,0x01,0x00,0x40,0x6E
};

/* The advertising packet and intervals are the same as in the working file. */
static const uint8_t advertise[] = {
    0x01,0x83,0xFC,0x19,0x00,0x00,0x08,0x00,0x09,0x00,0x00,
    0x0C,0x09,'B','L','E',' ','6',' ','c','l','i','c','k',
    0x00,0x00,0x00,0x00,0x00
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

/* Parsed and consumed in main. A zero token marks an empty reference slot. */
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
    uint16_t connection, attribute, offset, count;
    uint16_t data_start;
    uint8_t i;

    if (length < 12) { ble_errors++; return; }
    connection = read_le16(p + 5);
    attribute = read_le16(p + 7);
    offset = read_le16(p + 9);

    /* BlueNRG-2 releases use either a 16-bit or an 8-bit data length.
       Check the complete event length before accepting either layout. */
    if (length >= 13 && (uint16_t)(13u + read_le16(p + 11)) == length)
    {
        count = read_le16(p + 11);
        data_start = 13;
    }
    else if ((uint16_t)(12u + p[11]) == length)
    {
        count = p[11];
        data_start = 12;
    }
    else { ble_errors++; return; }

    /* This example accepts complete writes at offset 0, up to 20 bytes. */
    if (offset != 0) { ble_errors++; return; }
    if (ble_connected && connection != ble_connection_handle) return;

    if (ble_tx_char_handle && attribute == ble_tx_char_handle + 2u)
    {
        /* TX CCCD is a subscription, not an application command. */
        if (count != 2) { ble_errors++; return; }
        ble_connection_handle = connection;
        ble_connected = 1;
        ble_notify_enabled = (uint8_t)(p[data_start] & 0x01u);
        return;
    }
    if (gatt_handles[GATT_REFERENCE_WRITE].value &&
        attribute == gatt_handles[GATT_REFERENCE_WRITE].value)
    {
        if (count != 8) { ble_errors++; return; }
        uint32_t reference_mm = read_le32(p + data_start);
        uint32_t token = read_le32(p + data_start + 4);
        if (reference_mm < 200u || reference_mm > 1200u || token == 0) {
            ble_errors++;
            return;
        }
        if (pending_reference_token) { ble_packets_dropped++; return; }
        ble_connection_handle = connection;
        ble_connected = 1;
        pending_reference_mm = (int32_t)reference_mm;
        pending_reference_token = token;
        return;
    }
    if (!ble_rx_char_handle || attribute != ble_rx_char_handle + 1u) return;
    if (count == 0 || count > BLE_MAX_DATA) { ble_errors++; return; }

    ble_connection_handle = connection;
    ble_connected = 1;
    if (ble_data_ready) { ble_packets_dropped++; return; }
    for (i = 0; i < count; i++) ble_data[i] = p[data_start + i];
    ble_data_len = (uint8_t)count;
    ble_packets_received++;
    ble_data_ready = 1;
}

static void handle_event(const uint8_t *p, uint16_t length)
{
    if (command_busy && !command_done && length >= 7 && p[1] == 0x0E &&
        read_le16(p + 4) == expected_opcode)
    {
        memcpy(ble_event, p, length);
        ble_event_len = length;
        command_result = p[6];
        command_done = 1;
        return;
    }
    /* The commands used here complete with 0x0E. Capture error Status too. */
    if (command_busy && !command_done && length == 7 && p[1] == 0x0F &&
        read_le16(p + 5) == expected_opcode && p[3] != 0)
    {
        memcpy(ble_event, p, length);
        ble_event_len = length;
        command_result = p[3];
        command_done = 1;
        return;
    }
    if (p[1] == 0x3E && length >= 8 &&
        (p[3] == 0x01 || p[3] == 0x0A) && p[4] == 0)
    {
        ble_connection_handle = read_le16(p + 5);
        ble_connected = 1;
        ble_notify_enabled = 0;
        restart_advertising = 0;
    }
    else if (p[1] == 0x05 && length == 7 && p[3] == 0 &&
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
    else if (p[1] == 0xFF && length >= 5 && read_le16(p + 3) == 0x0C01)
    {
        handle_attribute_modified(p, length);
    }
}

/* One parser serves initialization commands AND run-time BLE writes.
   An asynchronous write received during BLE_send is not thrown away. */
static void consume_byte(uint8_t byte, uint8_t transport_marks)
{
    /* Use the gap measured on receipt in the IRQ, not a pause in main.
       Slow sensor reads must not invalidate bytes already saved in RAM. */
    if ((transport_marks & UART_RX_LOSS) ||
        (event_pos && (transport_marks & UART_RX_GAP)))
    {
        event_pos = 0;
        event_total = 0;
        ble_errors++;
    }
    if (event_pos == 0 && byte != 0x04) return;
    event_packet[event_pos++] = byte;
    if (event_pos == 3) event_total = (uint16_t)(3u + event_packet[2]);
    if (event_total && event_pos == event_total)
    {
        handle_event(event_packet, event_total);
        event_pos = 0;
        event_total = 0;
    }
}

static void receive_available(void)
{
    uint8_t byte;
    uint8_t marks;
    while (uart_receive_byte(&byte, &marks))
    {
        if (rx_count < RX_BUFFER_SIZE) rx_buffer[rx_count++] = byte;
        if (command_busy && ble_trace_count < sizeof(ble_trace))
            ble_trace[ble_trace_count++] = byte;
        consume_byte(byte, marks);
    }
}

void USART1_skriv(uint8_t data)
{
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET)
    {
    }
    USART_SendData(USART1, data);
}

void USART1_skriv_buffer(const uint8_t *data, uint16_t length)
{
    uint16_t i;

    for (i = 0; i < length; i++)
    {
        USART1_skriv(data[i]);
    }

    while (USART_GetFlagStatus(USART1, USART_FLAG_TC) == RESET)
    {
    }
}

uint8_t USART1_les(void)
{
    uint8_t data;
    while (!USART1_prov_les(&data))
    {
    }

    return data;
}

/* Reads the queue filled by the interrupt, never the hardware RXNE/RDR. */
uint8_t USART1_prov_les(uint8_t *data)
{
    uint8_t marks;
    if (!data) return 0;
    return uart_receive_byte(data, &marks);
}


void BLE_reset(uint8_t run)
{
    if (run)
    {
        GPIO_SetBits(GPIOF, GPIO_Pin_6);
    }
    else
    {
        pending_reference_token = 0;
        GPIO_ResetBits(GPIOF, GPIO_Pin_6);
    }
}

void BLE_poll(void)
{
    if (__get_IPSR() != 0u) return;
    receive_available();
    if (initialized && restart_advertising && !command_busy)
    {
        restart_advertising = 0;
        /* Reuse the existing service/handles after a disconnect. */
        ble_status = BLE_command(advertise, sizeof(advertise));
    }
}



int BLE_command(const uint8_t *cmd, uint16_t length)
{
    uint32_t started;

    if (__get_IPSR() != 0u) return BLE_ISR_CONTEXT;
    if (!cmd || length < 4 || cmd[0] != 0x01 || length != 4u + cmd[3])
        return BLE_BAD_ARGUMENT;
    if (command_busy) return BLE_BUSY;
    /* Dispatch pending run-time events before starting a new transaction. */
    receive_available();
    command_busy = 1;
    command_done = 0;
    command_result = BLE_TIMEOUT;
    expected_opcode = read_le16(cmd + 1);
    ble_event_len = 0;
    ble_trace_count = 0;
    USART1_skriv_buffer(cmd, length);
    started = tick;

    while ((uint32_t)(tick - started) < 1000)
    {
        receive_available();
        if (command_done) break;
    }
    command_busy = 0;
    if (!command_done) { event_pos = 0; event_total = 0; }
    return command_result;
}

int BLE_read_data(uint8_t *data, uint8_t capacity, uint8_t *length)
{
    uint8_t i;
    if (__get_IPSR() != 0u) return BLE_ISR_CONTEXT;
    if (!data || !length) return BLE_BAD_ARGUMENT;
    *length = 0;
    if (!ble_data_ready) return 0;
    if (capacity < ble_data_len) return BLE_BAD_ARGUMENT;
    *length = ble_data_len;
    for (i = 0; i < *length; i++) data[i] = ble_data[i];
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
    uint8_t cmd[10 + BLE_MAX_DATA];
    if (!data || length == 0 || length > BLE_MAX_DATA) return BLE_BAD_ARGUMENT;
    if (!ble_service_handle || !ble_tx_char_handle) return BLE_NOT_READY;
    cmd[0] = 0x01; cmd[1] = 0x06; cmd[2] = 0xFD;
    cmd[3] = (uint8_t)(6u + length);
    write_le16(cmd + 4, ble_service_handle);
    write_le16(cmd + 6, ble_tx_char_handle);
    cmd[8] = 0; /* Value offset */
    cmd[9] = length;
    memcpy(cmd + 10, data, length);
    /* Updates the readable value; also notifies if the client subscribed.
       Success means the module accepted it, not an application-level ACK. */
    ble_status = BLE_command(cmd, (uint16_t)(10u + length));
    return ble_status;
}


/* Инициализация USART1 и PF6.
   После вызова BLE удерживается в сбросе. */
void BLE_oppstart(void)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef uart;

    /* Disable the old configuration while resetting USART1 and its queue. */
    NVIC_DisableIRQ(USART1_IRQn);
    NVIC_ClearPendingIRQ(USART1_IRQn);

    RCC_AHBPeriphClockCmd(
        RCC_AHBPeriph_GPIOA | RCC_AHBPeriph_GPIOF,
        ENABLE
    );

    /* USART1 находится на APB2 */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1, ENABLE);

    /* PF6: сброс BLE, активный уровень 0 */
    GPIO_ResetBits(GPIOF, GPIO_Pin_6);

    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = GPIO_Pin_6;
    gpio.GPIO_Mode = GPIO_Mode_OUT;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_Speed = GPIO_Speed_Level_1;
    gpio.GPIO_PuPd = GPIO_PuPd_NOPULL;

    GPIO_Init(GPIOF, &gpio);

    /* PA9 = USART1_TX, PA10 = USART1_RX */
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = GPIO_Pin_9 | GPIO_Pin_10;
    gpio.GPIO_Mode = GPIO_Mode_AF;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_Speed = GPIO_Speed_Level_1;
    gpio.GPIO_PuPd = GPIO_PuPd_UP;

    GPIO_Init(GPIOA, &gpio);

    GPIO_PinAFConfig(GPIOA, GPIO_PinSource9, GPIO_AF_7);
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource10, GPIO_AF_7);

    /* Начинаем с чистого состояния USART1 */
    RCC_APB2PeriphResetCmd(RCC_APB2Periph_USART1, ENABLE);
    RCC_APB2PeriphResetCmd(RCC_APB2Periph_USART1, DISABLE);

    USART_StructInit(&uart);
    uart.USART_BaudRate = 115200;
    uart.USART_WordLength = USART_WordLength_8b;
    uart.USART_StopBits = USART_StopBits_1;
    uart.USART_Parity = USART_Parity_No;
    uart.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    uart.USART_HardwareFlowControl =
        USART_HardwareFlowControl_None;

    USART_Init(USART1, &uart);

    uart_rx_head = 0;
    uart_rx_tail = 0;
    uart_rx_last_tick = 0;
    uart_rx_have_tick = 0;
    uart_rx_loss_pending = 0;
    usart1_rx_irq_count = 0;
    usart1_rx_error_count = 0;
    usart1_rx_error_flags = 0;
    usart1_rx_dropped = 0;
    usart1_rx_high_water = 0;
    USART_ClearFlag(USART1, UART_ERRORS);
    USART_Cmd(USART1, ENABLE);
    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
    USART_ITConfig(USART1, USART_IT_ERR, ENABLE);
    USART_ITConfig(USART1, USART_IT_PE, ENABLE);
    NVIC_ClearPendingIRQ(USART1_IRQn);
    /* A short ISR at priority 0 can preempt sensor and Modbus processing. */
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

void BLE_Init(void)
{
    uint32_t now;
    uint8_t data;

    if (__get_IPSR() != 0u) { ble_status = BLE_ISR_CONTEXT; return; }
    ble_rx_count = 0;
    ble_event_len = 0;
    ble_step = 0;
    ble_status = 0;
    rx_count = 0;
    ble_trace_count = 0;
    ble_errors = 0;
    ble_data_ready = 0;
    ble_data_len = 0;
    pending_reference_token = 0;
    ble_packets_received = 0;
    ble_packets_dropped = 0;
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

    BLE_oppstart();

    /* Удерживаем модуль в сбросе 30 мс */
    now = tick;
    while ((uint32_t)(tick - now) < 30)
    {
    }

    BLE_start();

    /* Ждём запуска, постоянно читаем стартовые данные */
    now = tick;
    while ((uint32_t)(tick - now) < 1000)
    {
        if (USART1_prov_les(&data))
        {
            if (ble_rx_count < sizeof(ble_rx))
            {
                ble_rx[ble_rx_count++] = data;
            }
        }
    }

    /* Убираем оставшиеся байты перед первой командой */
    while (USART1_prov_les(&data))
    {
    }

    /* Очищаем флаги ошибок STM32F303 */
    USART_ClearFlag(
        USART1,
        USART_FLAG_ORE |
        USART_FLAG_FE |
        USART_FLAG_NE
    );

    ble_status = BLE_advertising_init();
    initialized = (uint8_t)(ble_status == BLE_OK);
}

static int returned_handle(volatile uint16_t *handle)
{
    if (ble_event_len < 9 || read_le16(ble_event + 7) == 0)
        return BLE_BAD_RESPONSE;
    *handle = read_le16(ble_event + 7);
    return BLE_OK;
}

//static int add_characteristic(uint8_t uuid_id, uint8_t properties,
//                              volatile uint16_t *handle)
//{
//    uint8_t cmd[30];
//    int status;
//    cmd[0] = 0x01; cmd[1] = 0x04; cmd[2] = 0xFD; cmd[3] = 26;
//    write_le16(cmd + 4, ble_service_handle);
//    cmd[6] = 0x02; /* 128-bit UUID */
//    memcpy(cmd + 7, service_uuid, sizeof(service_uuid));
//    cmd[19] = uuid_id; /* UUID 6e400002 = RX, 6e400003 = TX */
//    write_le16(cmd + 23, BLE_MAX_DATA);
//    cmd[25] = properties;
//    cmd[26] = 0x00; /* No authentication/encryption requirement */
//    cmd[27] = 0x01; /* Attribute modified event, no write-permit handshake */
//    cmd[28] = 0x10; /* Encryption key size 16 */
//    cmd[29] = 0x01; /* Variable value length */
//    status = BLE_command(cmd, sizeof(cmd));
//    if (status != BLE_OK) return status;
//    return returned_handle(handle);
//}

int BLE_advertising_init(void)
{
    static const uint8_t set_address[] =
    {
        0x01, 0x0C, 0xFC, 0x08,
        0x00, 0x06,
        0x03, 0xEE, 0x00, 0xE1, 0x80, 0x02
    };

    static const uint8_t gatt_init[] =
    {
        0x01, 0x01, 0xFD, 0x00
    };

    /* Peripheral, privacy выключен, длина имени 11 */
    static const uint8_t gap_init[] =
    {
        0x01, 0x8A, 0xFC, 0x03,
        0x01, 0x00, 0x0B
    };

    /* Disconnection, Command Complete/Status, Hardware Error and LE Meta.
       LE Connection Complete is included in the default LE event mask. */
    static const uint8_t hci_events[] = {
        0x01,0x01,0x0C,0x08,0x10,0xE0,0x00,0x00,0x00,0x00,0x00,0x20
    };
    static const uint8_t gatt_events[] = {
        0x01,0x0A,0xFD,0x04,0x01,0x00,0x00,0x00
    };
    static const uint8_t greeting[] = {'R','E','A','D','Y'};
    uint8_t add_service[23] = {0x01,0x02,0xFD,0x13,0x02};
    uint8_t scan_response[36] = {0x01,0x09,0x20,0x20,0x12,0x11,0x07};

    ble_step = 1;
    ble_status = BLE_command(set_address, sizeof(set_address));
    if (ble_status != 0) return ble_status;

    ble_step = 2;
    ble_status = BLE_command(gatt_init, sizeof(gatt_init));
    if (ble_status != 0) return ble_status;

    ble_step = 3;
    ble_status = BLE_command(gap_init, sizeof(gap_init));
    if (ble_status != 0) return ble_status;

    ble_step = 4;
    ble_status = BLE_command(hci_events, sizeof(hci_events));
    if (ble_status != 0) return ble_status;

    ble_step = 5;
    ble_status = BLE_command(gatt_events, sizeof(gatt_events));
    if (ble_status != 0) return ble_status;

    ble_step = 6;
    memcpy(add_service + 5, service_uuid, sizeof(service_uuid));
    add_service[21] = 0x01; /* Primary service */
    add_service[22] = GATT_Table_RecordCount();
    ble_status = BLE_command(add_service, sizeof(add_service));
    if (ble_status != 0) return ble_status;
    ble_status = returned_handle(&ble_service_handle);
    if (ble_status != 0) return ble_status;

    ble_step = 7;
    ble_status = GATT_Table_Create();
    if (ble_status != BLE_OK) return ble_status;
    if (ble_status != 0) return ble_status;

    ble_step = 8;
    ble_status = GATT_Table_UpdateUptime();
    if (ble_status != 0) return ble_status;

    ble_step = 9;
    ble_status = BLE_send(greeting, sizeof(greeting));
    if (ble_status != 0) return ble_status;

    ble_step = 10;
    /* Service UUID in scan response, name stays in the original advertising. */
    memcpy(scan_response + 7, service_uuid, sizeof(service_uuid));
    ble_status = BLE_command(scan_response, sizeof(scan_response));
    if (ble_status != 0) return ble_status;

    ble_step = 11;
    ble_status = BLE_command(advertise, sizeof(advertise));
    if (ble_status != 0) return ble_status;

    ble_step = 12;
    return 0;
}
void BLE_echo_task(void)
{
    uint8_t packet[BLE_MAX_DATA];
    uint8_t length;

    BLE_poll();
    if (BLE_read_data(packet, sizeof(packet), &length) == 1)
    {
        /* First test: return exactly the bytes received from the computer.
           Later replace this with command handling and BLE_send(response). */
        ble_echo_status = BLE_send(packet, length);
    }
}


void BLE_control_task(void)
{
    uint8_t data[BLE_MAX_DATA];
    uint8_t length;

    BLE_poll();

    if (BLE_read_data(data, sizeof(data), &length) != 1)
        return;

    if (length != 4 || data[0] != 0xA5 || data[1] != 1)
        return;

    switch (data[3])
    {
    case 2:                 /* Start */
        active = 1;
        break;

    case 3:                 /* Stop */
        active = 0;
        break;
    }
}


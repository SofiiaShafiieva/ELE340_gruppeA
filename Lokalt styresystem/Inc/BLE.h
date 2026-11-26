#ifndef BLE_H_
#define BLE_H_

#include <stdint.h>

#define BLE_MAX_DATA 20u
#define BLE_UART_RX_SIZE 512u /* power of two; 511 usable bytes */
#define BLE_OK 0
#define BLE_TIMEOUT (-1)
#define BLE_BAD_ARGUMENT (-2)
#define BLE_BUSY (-3)
#define BLE_BAD_RESPONSE (-4)
#define BLE_NOT_READY (-5)
#define BLE_ISR_CONTEXT (-6)

void USART1_oppstart(void);
void USART1_skriv(uint8_t data);
void USART1_skriv_buffer(const uint8_t *data, uint16_t length);
uint8_t USART1_les(void);
uint8_t USART1_prov_les(uint8_t *data);
/* Implemented in BLE.c; the legacy vector wrapper may call this directly. */
void USART1_IRQHandler(void);
void USART1_EXTI25_IRQHandler(void);

void BLE_oppstart(void);
void BLE_reset(uint8_t run);
void BLE_start(void);
void BLE_Init(void);
void BLE_poll(void);
void BLE_echo_task(void);
int BLE_command(const uint8_t *cmd, uint16_t length);
int BLE_advertising_init(void);
/* Call from main, never from an interrupt handler. */
int BLE_send(const uint8_t *data, uint8_t length);
/* 1 = packet copied, 0 = no packet, negative = error; consumes one packet. */
int BLE_read_data(uint8_t *data, uint8_t capacity, uint8_t *length);
/* After BLE_poll in main: 1 = request copied, 0 = none, negative = error. */
int BLE_read_reference(int32_t *reference_mm, uint32_t *token);
void BLE_echo_task(void);
void BLE_control_task(void);

extern volatile uint8_t ble_data[BLE_MAX_DATA];
extern volatile uint8_t ble_data_len;
extern volatile uint8_t ble_data_ready;
extern volatile uint32_t ble_packets_received;
extern volatile uint32_t ble_packets_dropped;
extern volatile uint8_t ble_connected;
extern volatile uint8_t ble_notify_enabled;
extern volatile uint16_t ble_connection_handle;
extern volatile uint16_t ble_service_handle;
extern volatile uint16_t ble_rx_char_handle;
extern volatile uint16_t ble_tx_char_handle;
extern volatile uint32_t usart1_rx_irq_count;
extern volatile uint32_t usart1_rx_error_count;
extern volatile uint32_t usart1_rx_error_flags;
extern volatile uint32_t usart1_rx_dropped;
extern volatile uint16_t usart1_rx_high_water;
extern volatile uint32_t ble_echo_calls;
extern volatile uint32_t ble_echo_replies;
extern volatile int ble_echo_status;

extern volatile uint8_t ble_step;
extern volatile int ble_status;
extern uint8_t ble_event[258];
extern volatile uint16_t ble_event_len;
extern volatile uint8_t ble_trace[258];
extern volatile uint16_t ble_trace_count;
extern volatile uint32_t ble_errors;
extern volatile uint8_t ble_rx[256];
extern volatile uint16_t ble_rx_count;
extern volatile uint8_t rx_buffer[256];
extern volatile uint16_t rx_count;

#endif

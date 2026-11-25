/*
 * ModbusRTU.c
 *
 *  Created on: Sep 17, 2026
 *      Author: sofiiashafiieva
 */


#include"ModbusRTU.h"
#include"CAT24.h"
#include <string.h>

// Some functions and external variables that we need
extern void USART2_skriv(uint8_t ch);
extern void USART3_skriv(uint8_t ch);
extern uint16_t ADC3_les_reg(void);
extern uint32_t a_xf_k;
extern uint32_t a_yf_k;
extern uint32_t a_zf_k;
extern volatile uint8_t modbus_packet_ready_pc;
extern volatile uint8_t rx_buf_pc[256];
extern volatile uint16_t rx_len_pc;
extern volatile uint16_t expected_len_pc;

extern volatile uint8_t modbus_packet_ready_sensor;
extern volatile uint8_t rx_buf_sensor[256];
extern volatile uint16_t rx_len_sensor;
extern volatile uint16_t expected_len_sensor;
volatile uint16_t distance_reg = 0;

extern volatile uint32_t tick;
volatile uint32_t last_time1 = 0;
volatile uint32_t last_time2 = 0;
uint32_t start_time = 0;
extern volatile ModbusRTU_t modbus;
volatile ModbusMode_t modbus_mode = sensor_node;
float Kp_new;
float Ki_new;
float Kd_new;
extern volatile uint16_t active;

// Set flags to zero to allow the next interrupt handler
static void ModbusRTU_ReleaseRxPC(void) {
  rx_len_pc = 0;
  expected_len_pc = 0;
  modbus_packet_ready_pc = 0;
}

static void ModbusRTU_ReleaseRxSensor(void) {
  rx_len_sensor = 0;
  expected_len_sensor = 0;
  modbus_packet_ready_sensor = 0;
}

void Modbus_init(ModbusRTU_t *modbus, uint16_t slave_id, uint8_t PC_slave_id) {
  modbus->slave_id = slave_id;
  modbus->PC_slave_id = PC_slave_id;
  modbus->holding_registers[MB_REG_ACTIVE] = 0;
  // Just writing values to an array/list
  modbus->holding_registers[MB_REG_SLAVE_ID] = 10;
  modbus->holding_registers[MB_REG_CRC_VERSION] = 16;

  modbus->holding_registers[MB_REG_MODE] = settings.mode;
  modbus->holding_registers[MB_REG_KP] = settings.Kp;
  modbus->holding_registers[MB_REG_KI] = settings.Ki;
  modbus->holding_registers[MB_REG_KD] = settings.Kd;
}

// If need to write int32 or uint32 to registers, reminder: 1 register is 16
// bits, so need to write the value into 2 registers
void WriteUint32ToRegisters(ModbusRTU_t *modbus, uint32_t value,
                            uint16_t mb_register) {
  modbus->holding_registers[mb_register] = (uint16_t)(value >> 16);
  modbus->holding_registers[mb_register + 1] = (uint16_t)(value & 0xFFFF);
}

void WriteFloatToRegisters(ModbusRTU_t *modbus,float value,uint16_t mb_register){
	  uint32_t bits;
	  memcpy(&bits, &value, sizeof(bits));
	  modbus->holding_registers[mb_register]     = (uint16_t)(bits >> 16);
	  modbus->holding_registers[mb_register + 1] = (uint16_t)bits;
}
// TODO: alternative functions: WriteFloatToRegister, ReadInt32FromRegisters, ReadFloatFromRegisters
// Float is 32 bits



// CRC computation needs to check bitwise failures during transmission
// Standard part of ModbusRTU protocol (CRC16)
// Standard algorithm, comes first if you google CRC check Modbus
// TODO: can be interesting to use the CRC module from STM32F3, this MCU has a
// special dedicated CRC module
uint16_t GetCRC16(uint8_t *buffer, uint8_t len) {
  uint16_t crc = 0xFFFF;
  unsigned int i = 0;
  uint8_t bit = 0;

  for (i = 0; i < len; i++) {
    crc ^= buffer[i];
    for (bit = 0; bit < 8; bit++) {
      if (crc & 0x0001) {
        crc >>= 1;
        crc ^= 0xA001;
      } else {
        crc >>= 1;
      }
    }
  }
  return crc;
}
// Idea just take part of the message without CRC, compute CRC by yourself, and
// check if it’s the same
uint8_t ModbusRTU_CheckCRC(uint8_t *buffer, uint16_t len) {
  if (len < 4)
    return 0;

  uint16_t crc_received;
  uint16_t crc_calculated;

  crc_received = buffer[len - 2] | (buffer[len - 1] << 8);
  crc_calculated = GetCRC16(buffer, len - 2);

  if (crc_received == crc_calculated) {
    return 1;
  }

  return 0;
}

void ModbusRTU_MasterSend(uint8_t *tx_buf, uint8_t len) {
  for (uint8_t i = 0; i < len; i++) {
    USART3_skriv(tx_buf[i]);
  }
}

void ModbusRTU_SlavePCSend(uint8_t *tx_buf, uint8_t len) {
  for (uint8_t i = 0; i < len; i++) {
    USART2_skriv(tx_buf[i]);
  }
}

void ModbusRTU_SlaveSendMotor(uint8_t *tx_buf, uint8_t len) {
  for (uint8_t i = 0; i < len; i++) {
    USART3_skriv(tx_buf[i]);
  }
}

// To log sensor data or other data to another node,
// OBS: registers have to be placed in order without any skips,
// or should call the function a few times with different base addresses

void ModbusRTU_WriteMultipleRegisters(ModbusRTU_t *modbus, uint16_t *registers,
                                      uint16_t start_address,
                                      uint8_t quantity) {
  uint8_t tx_buf[256];
  // Filling tx_buffer which is going to be sent

  tx_buf[0] = modbus->slave_id;                 // slave_id
  tx_buf[1] = write_multiple_holding_registers; // function

  // Address of registers is uint16
  // 1 cell in tx_buf is 8 bits, need to use 2 cells then
  tx_buf[2] = start_address >> 8;
  tx_buf[3] = start_address & 0xFF;

  // How many registers are going to be written
  tx_buf[4] = quantity >> 8;
  tx_buf[5] = quantity & 0xFF;
  tx_buf[6] = quantity * 2;

  // Filling buffer with registers which we want to send
  for (uint16_t i = 0; i < quantity; i++) {
    tx_buf[7 + i * 2] = registers[i] >> 8;
    tx_buf[8 + i * 2] = registers[i] & 0xFF;
  }
  // Computing length for CRC check
  uint8_t tx_len = 7 + quantity * 2;
  uint16_t crc = GetCRC16(tx_buf, tx_len);

  // Adding CRC to the end of the frame
  tx_buf[tx_len] = crc & 0xFF;
  tx_buf[tx_len + 1] = crc >> 8;

  ModbusRTU_MasterSend(tx_buf, tx_len + 2);
}
void ModbusRTU_WriteSingleRegister(ModbusRTU_t *modbus, uint16_t registers,
                                   uint16_t start_address) {
  uint8_t tx_buf[256];
  // Filling tx_buffer which is going to be sent

  tx_buf[0] = modbus->slave_id;              // slave_id
  tx_buf[1] = write_single_holding_register; // function

  // Register address
  tx_buf[2] = (start_address >> 8) & 0xFF;
  tx_buf[3] = start_address & 0xFF;

  // Register value
  tx_buf[4] = (registers >> 8) & 0xFF;
  tx_buf[5] = registers & 0xFF;

  // CRC16 for first 6 bytes
  uint16_t crc = GetCRC16(tx_buf, 6);

  // CRC: Low byte first
  tx_buf[6] = crc & 0xFF;
  tx_buf[7] = (crc >> 8) & 0xFF;

  // Send 8 bytes
  ModbusRTU_MasterSend(tx_buf, 8);
}

/* Shared state: local commands are explicit; received snapshots are not
 * commands. */
extern volatile uint32_t mb_uart3_last_rx_tick;
volatile uint32_t mb_master_replies = 0;
volatile uint32_t mb_master_timeouts = 0;
volatile uint32_t mb_master_bad_replies = 0;
volatile uint16_t mb_master_last_register = 0;
volatile uint16_t mb_master_active_confirmed = 0xFFFFu;

static uint8_t sensor_initialized = 0;
static uint16_t sensor_seen_active = 0;
static uint8_t sensor_command_pending = 0;
static uint32_t sensor_command_number = 0;
static uint8_t motor_initialized = 0;
static uint16_t motor_seen_active = 0;
static uint16_t motor_revision = 0;

void ModbusRTU_SyncActive(ModbusRTU_t *modbus) {
  if (modbus->holding_registers[MB_REG_MODE] == motor_node) {
    if (!motor_initialized) {
      motor_seen_active = active;
      motor_initialized = 1;
    } else if (active != motor_seen_active) {
      motor_revision++;
      motor_seen_active = active;
    }
    modbus->holding_registers[MB_REG_ACTIVE_SYNC] = active;
    modbus->holding_registers[MB_REG_ACTIVE_REV] = motor_revision;
  } else {
    if (!sensor_initialized) {
      sensor_seen_active = active;
      sensor_initialized = 1;
    } else if (active != sensor_seen_active) {
      ModbusRTU_SetActive(modbus, active);
    }
  }
  modbus->holding_registers[MB_REG_ACTIVE] = active;
}

/* Use for PC/BLE/buttons, including Stop when active is already zero. */
void ModbusRTU_SetActive(ModbusRTU_t *modbus, uint16_t value) {
  if (value > 1u)
    return;
  if (modbus->holding_registers[MB_REG_MODE] == motor_node) {
    active = value;
    motor_seen_active = value;
    motor_initialized = 1;
    motor_revision++; /* Even repeated Stop invalidates an older Start. */
  } else {
    /* Finish a pending Stop before accepting another local Start. */
    if (sensor_command_pending && sensor_seen_active == 0 && value == 1) {
      active = 0;
      modbus->holding_registers[MB_REG_ACTIVE] = 0;
      return;
    }
    active = value;
    sensor_seen_active = value;
    sensor_initialized = 1;
    sensor_command_pending = 1;
    sensor_command_number++;
  }
  ModbusRTU_SyncActive(modbus);
}

static void ModbusRTU_SendStateRead(ModbusRTU_t *modbus) {
  uint8_t frame[8] = {0, read_holding_registers, 0, MB_REG_ACTIVE_SYNC, 0, 2};
  frame[0] = (uint8_t)modbus->slave_id;
  uint16_t crc = GetCRC16(frame, 6);
  frame[6] = (uint8_t)crc;
  frame[7] = (uint8_t)(crc >> 8);
  ModbusRTU_MasterSend(frame, 8);
}

void ModbusRTU_MasterTask(ModbusRTU_t *modbus) {
  static uint8_t waiting = 0;
  static uint8_t next = 0; // Read state, accelerometer, distance.
  static uint8_t need_state = 1;
  static uint8_t remote_known = 0;
  static uint16_t remote_revision = 0;
  static uint8_t expected[6];
  static uint8_t command_sent = 0;
  static uint16_t sent_value = 0;
  static uint16_t sent_revision = 0;
  static uint32_t sent_command_number = 0;
  static uint32_t sent_at = 0;
  static uint32_t finished_at = 0;
  uint8_t reply[9];
  uint16_t length;
  uint8_t match = 0;
  uint8_t exception = 0;
  uint16_t registers[6];
  uint16_t address;
  uint16_t value;
  uint8_t function;

  if (modbus->holding_registers[MB_REG_MODE] != sensor_node)
    return;
  ModbusRTU_SyncActive(modbus);

  if (modbus_packet_ready_sensor) {
    length = rx_len_sensor;
    if (waiting && length >= 5 && length <= sizeof(reply)) {
      for (uint16_t i = 0; i < length; i++)
        reply[i] = rx_buf_sensor[i];
      if (reply[0] == expected[0] && ModbusRTU_CheckCRC(reply, length)) {
        exception = length == 5 && reply[1] == (uint8_t)(expected[1] | 0x80u);
        if (expected[1] == read_holding_registers) {
          match = length == 9 && reply[1] == expected[1] && reply[2] == 4 &&
                  reply[3] == 0 && reply[4] <= 1;
        } else if (length == 8) {
          match = 1;
          for (uint8_t i = 0; i < 6; i++) {
            if (reply[i] != expected[i])
              match = 0;
          }
        }
      }
    }
    ModbusRTU_ReleaseRxSensor();

    if (match) {
      mb_master_replies++;
      if (expected[1] == read_holding_registers) {
        uint16_t received_active = ((uint16_t)reply[3] << 8) | reply[4];
        uint16_t received_revision = ((uint16_t)reply[5] << 8) | reply[6];
        // A motor Stop since our last snapshot defeats a pending Start.
        if (sensor_command_pending && active == 1 && remote_known &&
            received_revision != remote_revision && received_active == 0) {
          sensor_command_pending = 0;
        }
        if (!sensor_command_pending) {
          active = received_active;
          sensor_seen_active = active;
          modbus->holding_registers[MB_REG_ACTIVE] = active;
        }
        remote_revision = received_revision;
        remote_known = 1;
        need_state = 0;
        mb_master_active_confirmed = received_active;
      } else if (command_sent) {
        /* The motor applies the conditional write before acknowledging. */
        remote_revision = (uint16_t)(sent_revision + 1u);
        if (sensor_command_number == sent_command_number)
          sensor_command_pending = 0;
        mb_master_active_confirmed = sent_value;
        need_state = 1;
      }
      waiting = 0;
      finished_at = tick;
    } else {
      mb_master_bad_replies++;
      if (exception) {
        /* A stale conditional write gets an exception; fetch a new snapshot. */
        if (command_sent && sent_value == 1 &&
            sensor_command_number == sent_command_number)
          sensor_command_pending = 0;
        waiting = 0;
        need_state = 1;
        finished_at = tick;
        return;
    }
    if ((uint32_t)(tick - finished_at) < 5u) return;
    if ((uint32_t)(tick - mb_uart3_last_rx_tick) < 5u) return;
    ModbusRTU_ReleaseRxSensor();

    command_sent = 0;
    if (need_state || !remote_known || (!sensor_command_pending && next == 0)) {
        function = read_holding_registers;
        address = MB_REG_ACTIVE_SYNC;
        value = 2;
        next = 1;
    } else if (sensor_command_pending) {
        function = write_multiple_holding_registers;
        address = MB_REG_ACTIVE_SYNC;
        value = 2;
        registers[0] = sent_value = active;
        registers[1] = sent_revision = remote_revision;
        sent_command_number = sensor_command_number;
        command_sent = 1;
    } else if (next == 1) {
        function = write_multiple_holding_registers;
        address = MB_REG_X_SENSOR_DATA;
        value = 6;
        for (uint8_t i = 0; i < 6; i++) registers[i] = modbus->holding_registers[address + i];
        next = 2;
    } else if (next==2){
    	function = write_multiple_holding_registers;
    	address = MB_REG_MOTOR_CONTROL_SIGNAL;
    	value = 2;
    	for (uint8_t i = 0; i < 2; i++) registers[i] = modbus->holding_registers[address + i];
    	next = 3;
    }
    	else{
        function = write_single_holding_register;
        address = MB_REG_DISTANCE_RAW;
        value = ADC3_les_reg();
        modbus->holding_registers[address] = distance_reg = value;
        next = 0;
    }
  }

  if (waiting) {
    if ((uint32_t)(tick - sent_at) < 500u)
      return;
    mb_master_timeouts++;
    // Never keep retrying an unconfirmed Start across a communication failure.
    if (sensor_command_pending && active == 1)
      sensor_command_pending = 0;
    waiting = 0;
    need_state = 1;
    finished_at = tick;
    return;
  }
  if ((uint32_t)(tick - finished_at) < 5u)
    return;
  if ((uint32_t)(tick - mb_uart3_last_rx_tick) < 5u)
    return;
  ModbusRTU_ReleaseRxSensor();

  command_sent = 0;
  if (need_state || !remote_known || (!sensor_command_pending && next == 0)) {
    function = read_holding_registers;
    address = MB_REG_ACTIVE_SYNC;
    value = 2;
    next = 1;
  } else if (sensor_command_pending) {
    function = write_multiple_holding_registers;
    address = MB_REG_ACTIVE_SYNC;
    value = 2;
    registers[0] = sent_value = active;
    registers[1] = sent_revision = remote_revision;
    sent_command_number = sensor_command_number;
    command_sent = 1;
  } else if (next == 1) {
    function = write_multiple_holding_registers;
    address = MB_REG_X_SENSOR_DATA;
    value = 6;
    for (uint8_t i = 0; i < 6; i++)
      registers[i] = modbus->holding_registers[address + i];
    next = 2;
  } else {
    function = write_single_holding_register;
    address = MB_REG_DISTANCE_RAW;
    value = ADC3_les_reg();
    modbus->holding_registers[address] = distance_reg = value;
    next = 0;
  }
  expected[0] = (uint8_t)modbus->slave_id;
  expected[1] = function;
  expected[2] = (uint8_t)(address >> 8);
  expected[3] = (uint8_t)address;
  expected[4] = (uint8_t)(value >> 8);
  expected[5] = (uint8_t)value;
  mb_master_last_register = address;
  waiting = 1;
  if (function == read_holding_registers)
    ModbusRTU_SendStateRead(modbus);
  else if (function == write_multiple_holding_registers)
    ModbusRTU_WriteMultipleRegisters(modbus, registers, address,
                                     (uint8_t)value);
  else
    ModbusRTU_WriteSingleRegister(modbus, value, address);
  sent_at = tick;
}

// Handle the two-register compare-and-set command from the sensor.
static uint8_t ModbusRTU_MotorStateCommand(ModbusRTU_t *modbus) {
  if (rx_buf_sensor[1] != write_multiple_holding_registers)
    return 0;
  uint16_t address = ((uint16_t)rx_buf_sensor[2] << 8) | rx_buf_sensor[3];
  if (address != MB_REG_ACTIVE_SYNC)
    return 0;
  uint8_t reply[8];
  uint8_t error = 0;
  uint8_t length;
  uint16_t requested = ((uint16_t)rx_buf_sensor[7] << 8) | rx_buf_sensor[8];
  uint16_t revision = ((uint16_t)rx_buf_sensor[9] << 8) | rx_buf_sensor[10];
  if (rx_len_sensor != 13 || rx_buf_sensor[4] != 0 || rx_buf_sensor[5] != 2 ||
      rx_buf_sensor[6] != 4 || requested > 1)
    error = 3;
  else if (revision != motor_revision)
    error = 6;

  reply[0] = (uint8_t)modbus->slave_id;
  if (error) {
    reply[1] = write_multiple_holding_registers | 0x80u;
    reply[2] = error;
    length = 3;
  } else {
    ModbusRTU_SetActive(modbus, requested);
    for (uint8_t i = 1; i < 6; i++)
      reply[i] = rx_buf_sensor[i];
    length = 6;
  }
  uint16_t crc = GetCRC16(reply, length);
  reply[length] = (uint8_t)crc;
  reply[length + 1] = (uint8_t)(crc >> 8);
  ModbusRTU_SlaveSendMotor(reply, length + 2);
  return 1;
}

// Task checker for slave PC UART2
void ModbusRTU_Slave_PCTask(ModbusRTU_t *modbus) {
  uint8_t tx_buf[256];
  uint16_t registers[6];
  uint16_t start_address;
  uint16_t quantity;
  uint16_t crc;
  uint16_t mode_last = modbus_mode;
  uint8_t active_written = 0;
  ModbusRTU_SyncActive(modbus);

  // TODO: make a function to update all regs
  // Updating data only if set to sensor node, if motor node is expecting data
  // from sensor node
  if (modbus->holding_registers[MB_REG_MODE] == sensor_node) {
    registers[0] = (uint16_t)(a_xf_k >> 16);
    registers[1] = (uint16_t)(a_xf_k & 0xFFFF);

    registers[2] = (uint16_t)(a_yf_k >> 16);
    registers[3] = (uint16_t)(a_yf_k & 0xFFFF);

    registers[4] = (uint16_t)(a_zf_k >> 16);
    registers[5] = (uint16_t)(a_zf_k & 0xFFFF);

    modbus->holding_registers[MB_REG_X_SENSOR_DATA] = registers[0];
    modbus->holding_registers[MB_REG_X_SENSOR_DATA + 1] = registers[1];

    modbus->holding_registers[MB_REG_Y_SENSOR_DATA] = registers[2];
    modbus->holding_registers[MB_REG_Y_SENSOR_DATA + 1] = registers[3];

    modbus->holding_registers[MB_REG_Z_SENSOR_DATA] = registers[4];
    modbus->holding_registers[MB_REG_Z_SENSOR_DATA + 1] = registers[5];
    modbus->holding_registers[MB_REG_ACTIVE] = active;
  }

  WriteUint32ToRegisters(modbus, tick, MB_REG_UPTIME);

  // uint16_t len=ModbusRTU_SlaveReceive(rx_buf_pc);
  if (!modbus_packet_ready_pc)
    return;
  if (rx_buf_pc[0] != modbus->PC_slave_id) {
    ModbusRTU_ReleaseRxPC();
    return;
  }
  if (!ModbusRTU_CheckCRC(rx_buf_pc, rx_len_pc)) {
    // TODO: slave_pack_lost counter
    ModbusRTU_ReleaseRxPC(); // TODO: instead can check if data was sent
                             // correctly, according to ModbusRTU protocol,
                             // slave should respond with
    // the same start of the buffer
    return;
  }

  uint8_t function = rx_buf_pc[1];
  switch (function) { // Checking function, making standard responses for
                      // different functions
  case read_holding_registers:
    start_address = (rx_buf_pc[2] << 8) | rx_buf_pc[3];
    quantity = (rx_buf_pc[4] << 8) | rx_buf_pc[5];
    tx_buf[0] = modbus->PC_slave_id;
    tx_buf[1] = function;
    tx_buf[2] = quantity * 2;
    // Filling registers which were requested to be read into tx buffer
    for (uint16_t i = 0; i < quantity; i++) {
      tx_buf[3 + i * 2] = modbus->holding_registers[start_address + i] >> 8;
      tx_buf[4 + i * 2] = modbus->holding_registers[start_address + i] & 0xFF;
    }
    uint8_t tx_len = 3 + quantity * 2;
    crc = GetCRC16(tx_buf, tx_len);
    tx_buf[tx_len] = crc & 0xFF;
    tx_buf[tx_len + 1] = crc >> 8;
    ModbusRTU_SlavePCSend(tx_buf, tx_len + 2);
    break;

  case write_single_holding_register:
    // Modbus expects that the response will repeat the first 6 bytes of the
    // request
    start_address = (rx_buf_pc[2] << 8) | rx_buf_pc[3];
    uint16_t value = (rx_buf_pc[4] << 8) | rx_buf_pc[5];
    // Writing value to the requested register
    modbus->holding_registers[start_address] = value;
    active_written = (start_address == MB_REG_ACTIVE);
    tx_buf[0] = modbus->PC_slave_id;
    tx_buf[1] = function;
    tx_buf[2] = rx_buf_pc[2];
    tx_buf[3] = rx_buf_pc[3];
    tx_buf[4] = rx_buf_pc[4];
    tx_buf[5] = rx_buf_pc[5];
    crc = GetCRC16(tx_buf, 6);
    tx_buf[6] = crc & 0xFF;
    tx_buf[7] = crc >> 8;
    ModbusRTU_SlavePCSend(tx_buf, 8);
    break;

  case write_multiple_holding_registers:
    start_address = (rx_buf_pc[2] << 8) | rx_buf_pc[3]; // getting 16bits value
    quantity = (rx_buf_pc[4] << 8) | rx_buf_pc[5];      // same
    tx_buf[0] = modbus->PC_slave_id;
    tx_buf[1] = function;
    tx_buf[2] = rx_buf_pc[2];
    tx_buf[3] = rx_buf_pc[3];
    tx_buf[4] = rx_buf_pc[4];
    tx_buf[5] = rx_buf_pc[5];
    crc = GetCRC16(tx_buf, 6);
    tx_buf[6] = crc & 0xFF;
    tx_buf[7] = crc >> 8;
    ModbusRTU_SlavePCSend(tx_buf, 8);
    active_written = (start_address <= MB_REG_ACTIVE &&
                      (uint32_t)start_address + quantity > MB_REG_ACTIVE);
    // Writing values to the requested registers
    for (uint16_t i = 0; i < quantity; i++) {
      modbus->holding_registers[start_address + i] =
          ((uint16_t)rx_buf_pc[7 + i * 2] << 8) | rx_buf_pc[8 + i * 2];
    }
    break;
  }
  modbus_mode = modbus->holding_registers[MB_REG_MODE];
  Ki_new = modbus->holding_registers[MB_REG_KI];
  Kp_new = modbus->holding_registers[MB_REG_KP];
  Kd_new = modbus->holding_registers[MB_REG_KD];
  if (active_written) {
    ModbusRTU_SetActive(modbus, modbus->holding_registers[MB_REG_ACTIVE]);
  }
  ModbusRTU_SyncActive(modbus);

  if ((mode_last != modbus_mode) || (Ki_new != settings.Ki) ||
      (Kp_new != settings.Kp) || (Kd_new != settings.Kd)) {

    settings.mode = modbus_mode;
    settings.Kp = Kp_new;
    settings.Kd = Kd_new;
    settings.Ki = Ki_new;

    CAT24_Write(&settings, MEMORY_START_ADDRESS, sizeof(settings));
  }

  ModbusRTU_ReleaseRxPC();
}

void ModbusRTUSlaveMotorTask(ModbusRTU_t *modbus) {
  if (modbus->holding_registers[MB_REG_MODE] != motor_node)
    return;
  WriteUint32ToRegisters(modbus, tick, MB_REG_UPTIME);
  ModbusRTU_SyncActive(modbus);

  uint8_t tx_buf[256];
  uint16_t registers[6];
  uint16_t start_address;
  uint16_t quantity;
  uint16_t crc;
  // uint16_t len=ModbusRTU_SlaveReceive(rx_buf_pc);
  if (!modbus_packet_ready_sensor)
    return;
  if (rx_buf_sensor[0] != modbus->slave_id) {
    ModbusRTU_ReleaseRxSensor();
    return;
  }
  if (!ModbusRTU_CheckCRC(rx_buf_sensor, rx_len_sensor)) {
    // slave_pack_lost counter todo
    ModbusRTU_ReleaseRxSensor();
    return;
  }

  if (ModbusRTU_MotorStateCommand(modbus)) {
    ModbusRTU_ReleaseRxSensor();
    return;
  }

  uint8_t function = rx_buf_sensor[1];
  switch (function) {
  case read_holding_registers:
    start_address = (rx_buf_sensor[2] << 8) | rx_buf_sensor[3];
    quantity = (rx_buf_sensor[4] << 8) | rx_buf_sensor[5];
    tx_buf[0] = modbus->slave_id;
    tx_buf[1] = function;
    tx_buf[2] = quantity * 2;
    for (uint16_t i = 0; i < quantity; i++) {
      tx_buf[3 + i * 2] = modbus->holding_registers[start_address + i] >> 8;
      tx_buf[4 + i * 2] = modbus->holding_registers[start_address + i] & 0xFF;
    }
    uint8_t tx_len = 3 + quantity * 2;
    crc = GetCRC16(tx_buf, tx_len);
    tx_buf[tx_len] = crc & 0xFF;
    tx_buf[tx_len + 1] = crc >> 8;
    ModbusRTU_SlaveSendMotor(tx_buf, tx_len + 2);
    break;

  case write_single_holding_register:
    start_address = (rx_buf_sensor[2] << 8) | rx_buf_sensor[3];
    uint16_t value = (rx_buf_sensor[4] << 8) | rx_buf_sensor[5];
    modbus->holding_registers[start_address] = value;
    tx_buf[0] = modbus->slave_id;
    tx_buf[1] = function;
    tx_buf[2] = rx_buf_sensor[2];
    tx_buf[3] = rx_buf_sensor[3];
    tx_buf[4] = rx_buf_sensor[4];
    tx_buf[5] = rx_buf_sensor[5];
    crc = GetCRC16(tx_buf, 6);
    tx_buf[6] = crc & 0xFF;
    tx_buf[7] = crc >> 8;
    ModbusRTU_SlaveSendMotor(tx_buf, 8);
    break;

  case write_multiple_holding_registers:
    start_address = (rx_buf_sensor[2] << 8) | rx_buf_sensor[3];
    quantity = (rx_buf_sensor[4] << 8) | rx_buf_sensor[5];
    tx_buf[0] = modbus->slave_id;
    tx_buf[1] = function;
    tx_buf[2] = rx_buf_sensor[2];
    tx_buf[3] = rx_buf_sensor[3];
    tx_buf[4] = rx_buf_sensor[4];
    tx_buf[5] = rx_buf_sensor[5];
    crc = GetCRC16(tx_buf, 6);
    tx_buf[6] = crc & 0xFF;
    tx_buf[7] = crc >> 8;
    ModbusRTU_SlaveSendMotor(tx_buf, 8);
    for (uint16_t i = 0; i < quantity; i++) {
      modbus->holding_registers[start_address + i] =
          ((uint16_t)rx_buf_sensor[7 + i * 2] << 8) | rx_buf_sensor[8 + i * 2];
    }
    break;
  }

  // Keep active in sync before main copies it back to the register.
  if (function == write_single_holding_register ||
      function == write_multiple_holding_registers) {
    active = modbus->holding_registers[MB_REG_ACTIVE];
  }

  ModbusRTU_SyncActive(modbus);
  ModbusRTU_ReleaseRxSensor();
}

/*
 * ModbusRTU.h
 *
 *  Created on: Sep 17, 2026
 *      Author: sofiiashafiieva
 */
#include<stdint.h>

#ifndef MODBUSRTU_H_
#define MODBUSRTU_H_

#define MODBUS_REGISTERS 100 // Total number of registers we are defining,
							//probably too many, possible to change in the future

// General Modbus table:
// 1 register is 16 bits
// In defines are addresses to registers, so if, for example, you want to read uptime,
// you need to read 2 registers beginning from address 1, MSB first


// Some standard info
#define MB_REG_SLAVE_ID 0
#define MB_REG_UPTIME 1
#define MB_REG_CRC_VERSION 3

// Settings and commands

#define MB_REG_ACTIVE 9 //hvis på 1
#define MB_REG_MODE 10
#define MB_REG_CMD  11

//sensor data
#define MB_REG_X_SENSOR_DATA 20
#define MB_REG_Y_SENSOR_DATA 22
#define MB_REG_Z_SENSOR_DATA 24

#define MB_REG_DISTANCE_RAW 30
#define MB_REG_DISTNACE_MM  31
#define MB_REG_MOTOR_CONTROL_SIGNAL 33
#define MB_REG_MOTOR_DIR 35
#define MB_REG_MOTOR_POS 37


#define MB_REG_KP 40
#define MB_REG_KI 42
#define MB_REG_KD 44
#define MB_REG_REFERANCE_DIST 46 /* int32, high word first; registers 46-47 */
#define MB_REG_AVVIK 48 /* int32 sensor error, high word first; registers 48-49 */

//sync av active tilstand
#define MB_REG_ACTIVE_SYNC 50
#define MB_REG_ACTIVE_REV 51

// Four records: value bits (2), logical revision (2), origin (1).
// Kp/Ki/Kd are float32; reference is int32.
#define MB_REG_PID_SYNC 52
#define MB_PID_RECORD_REGISTERS 5
#define MB_PID_FLOAT_COUNT 3
#define MB_PID_PARAMETER_COUNT 4
#define MB_PID_SYNC_REGISTERS (MB_PID_PARAMETER_COUNT * MB_PID_RECORD_REGISTERS)
#define MB_PID_REPLY_BYTES (2 * MB_PID_SYNC_REGISTERS)



// TODO: diagnostic registers and data

// What Modbus structure will contain:
// slave_id for communication with other MCU
// slave_id for communication with PC
// holding_registers (input/output), how many are defined by MODBUS_REGISTERS
// so possible to imagine as a huge list in Python or an array

typedef struct{
	uint16_t slave_id;
	uint8_t PC_slave_id;
	uint16_t holding_registers[MODBUS_REGISTERS];
}ModbusRTU_t;

// Some basic operational modes,
// guess it can be useful to have a possibility to change modes
// while the program is running
typedef enum{
	motor_node=0,
	sensor_node
}ModbusMode_t;

// Standard Modbus functions which I guess will be useful for us
// Possible to add more from the protocol, but for now we can begin by implementing these

typedef enum{
	read_holding_registers=3,
	read_input_registers=4,
	write_single_holding_register=6,
	write_multiple_holding_registers=16
}ModbusFunctioun_t;

// Modbus client on the sensor node
enum {
    MASTER_ACTIVE_POLL_MS = 50,
    MASTER_PID_POLL_MS = 100,
    MASTER_TELEMETRY_MS = 100,
    MASTER_CONTROL_HEARTBEAT_MS = 50,
    MASTER_REPLY_TIMEOUT_MS = 500,
    MASTER_FRAME_GAP_MS = 5
};

typedef enum {
    MASTER_OTHER_REQUEST,
    MASTER_ACTIVE_COMMAND,
    MASTER_PID_COMMAND,
    MASTER_CONTROL_COMMAND
} ModbusMasterCommand;

typedef struct {
    uint8_t waiting;
    uint8_t expected[6];
    ModbusMasterCommand command_sent;
    uint32_t sent_at;
    uint32_t finished_at;

    uint8_t remote_known;
    uint8_t need_state;
    uint16_t remote_revision;
    uint16_t sent_value;
    uint16_t sent_revision;
    uint32_t sent_command_number;
    uint8_t state_read_checks_start;
    uint32_t state_read_command_number;
    uint32_t checked_start_number;

    uint8_t control_known;
    uint8_t background_after_control;
    uint32_t confirmed_control_bits;
    uint32_t sent_control_bits;
    uint32_t last_control_ack_at;
    uint32_t last_state_at;
    uint32_t last_pid_at;
    uint32_t last_accel_at;
    uint32_t last_distance_at;
    uint32_t last_error_at;
} ModbusMasterState;

typedef struct {
    uint32_t bits;
    uint32_t revision;
    uint16_t origin;
} ModbusPIDRecord;

enum { PID_ORIGIN_SENSOR = 1, PID_ORIGIN_MOTOR = 2 };
void Modbus_init(ModbusRTU_t *modbus,uint16_t slave_id,uint8_t PC_slave_id);
uint16_t GetCRC16(uint8_t *buffer,uint8_t len);
void ModbusRTU_Send(uint16_t *buffer, uint16_t len);


//void ModbusRTU_Receive(void);

// Don’t need a receive function, will use EXTI interrupts (check startup_stm32f303vctx.s
// for names of interrupts)
// Don’t need to use SysTick the whole time then
void ModbusRTU_MasterTask(ModbusRTU_t *modbus);
void ModbusRTU_Slave_PCTask(ModbusRTU_t *modbus);
void ModbusRTUSlaveMotorTask(ModbusRTU_t *modbus);
void ModbusRTU_SetActive(ModbusRTU_t *modbus, uint16_t value);
void ModbusRTU_SyncActive(ModbusRTU_t *modbus);
void WriteUint32ToRegisters(ModbusRTU_t *modbus,uint32_t value,uint16_t mb_register);
void WriteFloatToRegisters(ModbusRTU_t *modbus, float value, uint16_t mb_register);
void ModbusRTU_SyncPID(ModbusRTU_t *modbus);
uint8_t ModbusRTU_SetPID(ModbusRTU_t *modbus, float kp, float ki, float kd);
float ReadFloatFromRegisters(ModbusRTU_t *modbus, uint16_t mb_register);
int32_t ReadInt32FromRegisters(ModbusRTU_t *modbus, uint16_t mb_register);
void ModbusRTU_SetReference(ModbusRTU_t *modbus, int32_t value);

#endif /* MODBUSRTU_H_ */

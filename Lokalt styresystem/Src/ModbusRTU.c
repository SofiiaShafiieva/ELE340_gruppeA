/*
 * ModbusRTU.c
 *
 * Created on: Sep 17, 2026
 * Author: sofiiashafiieva
 */

#include "ModbusRTU.h"
#include "CAT24.h"
#include <string.h>

extern void USART2_skriv(uint8_t ch);
extern void USART3_skriv(uint8_t ch);
extern uint16_t ADC3_les_reg(void);
extern uint32_t a_xf_k;
extern uint32_t a_yf_k;
extern uint32_t a_zf_k;
extern volatile uint32_t tick;
extern volatile ModbusRTU_t modbus;
extern volatile uint16_t active;
extern volatile int32_t referanseMM;

// The USART interrupts fill these buffers.
extern volatile uint8_t modbus_packet_ready_pc;
extern volatile uint8_t rx_buf_pc[256];
extern volatile uint16_t rx_len_pc;
extern volatile uint16_t expected_len_pc;

extern volatile uint8_t modbus_packet_ready_sensor;
extern volatile uint8_t rx_buf_sensor[256];
extern volatile uint16_t rx_len_sensor;
extern volatile uint16_t expected_len_sensor;

volatile uint16_t distance_reg = 0;
volatile uint32_t last_time1 = 0;
volatile uint32_t last_time2 = 0;
uint32_t start_time = 0;
volatile ModbusMode_t modbus_mode = sensor_node;
float Kp_new;
float Ki_new;
float Kd_new;
int32_t referanseMM_new;

static void ModbusRTU_InitPID(ModbusRTU_t *modbus);

// Clear the ready flag last so the interrupt can receive a new frame.
static void ModbusRTU_ReleaseRxPC(void)
{
    rx_len_pc = 0;
    expected_len_pc = 0;
    modbus_packet_ready_pc = 0;
}

static void ModbusRTU_ReleaseRxSensor(void)
{
    rx_len_sensor = 0;
    expected_len_sensor = 0;
    modbus_packet_ready_sensor = 0;
}

void Modbus_init(ModbusRTU_t *modbus, uint16_t slave_id, uint8_t PC_slave_id)
{
    modbus->slave_id = slave_id;
    modbus->PC_slave_id = PC_slave_id;
    modbus->holding_registers[MB_REG_ACTIVE] = 0;
    modbus->holding_registers[MB_REG_SLAVE_ID] = 10;
    modbus->holding_registers[MB_REG_CRC_VERSION] = 16;

    // Load the settings into the holding registers.
    modbus->holding_registers[MB_REG_MODE] = settings.mode;
    WriteFloatToRegisters(modbus, settings.Kp, MB_REG_KP);
    WriteFloatToRegisters(modbus, settings.Ki, MB_REG_KI);
    WriteFloatToRegisters(modbus, settings.Kd, MB_REG_KD);
    WriteUint32ToRegisters(modbus, (uint32_t)settings.referanse, MB_REG_REFERANCE_DIST);
    modbus_mode = (ModbusMode_t)settings.mode;
    ModbusRTU_InitPID(modbus);
}

// A 32-bit value uses two registers, high word first.
void WriteUint32ToRegisters(ModbusRTU_t *modbus, uint32_t value, uint16_t mb_register)
{
    modbus->holding_registers[mb_register] = (uint16_t)(value >> 16);
    modbus->holding_registers[mb_register + 1] = (uint16_t)value;
}

uint32_t ReadUint32FromRegisters(ModbusRTU_t *modbus, uint16_t mb_register)
{
    return ((uint32_t)modbus->holding_registers[mb_register] << 16) |
           modbus->holding_registers[mb_register + 1];
}

int32_t ReadInt32FromRegisters(ModbusRTU_t *modbus, uint16_t mb_register)
{
    return (int32_t)ReadUint32FromRegisters(modbus, mb_register);
}

// Copy the float bits so the value stays a float on the other node.
void WriteFloatToRegisters(ModbusRTU_t *modbus, float value, uint16_t mb_register)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    WriteUint32ToRegisters(modbus, bits, mb_register);
}

float ReadFloatFromRegisters(ModbusRTU_t *modbus, uint16_t mb_register)
{
    uint32_t bits = ReadUint32FromRegisters(modbus, mb_register);
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

// Each word in a frame is sent high byte first.
static uint16_t ModbusRTU_ReadWord(const uint8_t *data)
{
    return ((uint16_t)data[0] << 8) | data[1];
}

static void ModbusRTU_WriteWord(uint8_t *data, uint16_t value)
{
    data[0] = (uint8_t)(value >> 8);
    data[1] = (uint8_t)value;
}

uint16_t GetCRC16(uint8_t *buffer, uint8_t len)
{
    uint16_t crc = 0xFFFFu;

    for (uint8_t i = 0; i < len; i++) {
        crc ^= buffer[i];
        for (uint8_t bit = 0; bit < 8; bit++) {
            if (crc & 1u) {
                crc = (crc >> 1) ^ 0xA001u;
            } else {
                crc >>= 1;
            }
        }
    }

    return crc;
}

uint8_t ModbusRTU_CheckCRC(uint8_t *buffer, uint16_t len)
{
    if (len < 4) return 0;

    uint16_t received = buffer[len - 2] | ((uint16_t)buffer[len - 1] << 8);
    return received == GetCRC16(buffer, (uint8_t)(len - 2));
}

// CRC uses the opposite byte order: low byte first.
static void ModbusRTU_AppendCRC(uint8_t *frame, uint8_t length)
{
    uint16_t crc = GetCRC16(frame, length);
    frame[length] = (uint8_t)crc;
    frame[length + 1] = (uint8_t)(crc >> 8);
}

void ModbusRTU_MasterSend(uint8_t *tx_buf, uint8_t len)
{
    for (uint8_t i = 0; i < len; i++) {
        USART3_skriv(tx_buf[i]);
    }
}

void ModbusRTU_SlavePCSend(uint8_t *tx_buf, uint8_t len)
{
    for (uint8_t i = 0; i < len; i++) {
        USART2_skriv(tx_buf[i]);
    }
}

void ModbusRTU_SlaveSendMotor(uint8_t *tx_buf, uint8_t len)
{
    for (uint8_t i = 0; i < len; i++) {
        USART3_skriv(tx_buf[i]);
    }
}

void ModbusRTU_WriteMultipleRegisters(ModbusRTU_t *modbus, uint16_t *registers,
                                      uint16_t start_address, uint8_t quantity)
{
    uint8_t frame[256];
    frame[0] = (uint8_t)modbus->slave_id;
    frame[1] = write_multiple_holding_registers;
    ModbusRTU_WriteWord(frame + 2, start_address);
    ModbusRTU_WriteWord(frame + 4, quantity);
    frame[6] = (uint8_t)(2u * quantity);

    // FC16 writes consecutive registers starting at start_address.
    for (uint16_t i = 0; i < quantity; i++) {
        ModbusRTU_WriteWord(frame + 7 + 2u * i, registers[i]);
    }

    uint8_t length = (uint8_t)(7u + 2u * quantity);
    ModbusRTU_AppendCRC(frame, length);
    ModbusRTU_MasterSend(frame, (uint8_t)(length + 2));
}

void ModbusRTU_WriteSingleRegister(ModbusRTU_t *modbus, uint16_t value,
                                   uint16_t start_address)
{
    uint8_t frame[8];
    frame[0] = (uint8_t)modbus->slave_id;
    frame[1] = write_single_holding_register;
    ModbusRTU_WriteWord(frame + 2, start_address);
    ModbusRTU_WriteWord(frame + 4, value);
    ModbusRTU_AppendCRC(frame, 6);
    ModbusRTU_MasterSend(frame, sizeof(frame));
}

// PID, reference and EEPROM settings

static ModbusPIDRecord pid_records[MB_PID_PARAMETER_COUNT];
static uint32_t pid_clock;
static uint8_t pid_initialized;
static uint8_t pid_push_pending;
static uint8_t pid_need_read = 1;
static uint8_t settings_dirty;
static uint32_t settings_changed_at;
static uint32_t settings_last_attempt;
static const uint16_t pid_addresses[MB_PID_PARAMETER_COUNT] = {
    MB_REG_KP, MB_REG_KI, MB_REG_KD, MB_REG_REFERANCE_DIST
};

static uint32_t ModbusRTU_PIDBits(ModbusRTU_t *modbus, uint16_t address)
{
    return ReadUint32FromRegisters(modbus, address);
}

static uint8_t ModbusRTU_PIDFinite(uint32_t bits)
{
    // An all-ones float32 exponent means infinity or NaN.
    const uint32_t exponent_mask = 0x7F800000u;
    return (bits & exponent_mask) != exponent_mask;
}

static uint16_t ModbusRTU_PIDOrigin(const ModbusRTU_t *modbus)
{
    if (modbus->holding_registers[MB_REG_MODE] == motor_node) {
        return PID_ORIGIN_MOTOR;
    }
    return PID_ORIGIN_SENSOR;
}

static void ModbusRTU_SettingsChanged(void)
{
    settings_dirty = 1;
    settings_changed_at = tick;
}

static void ModbusRTU_FlushSettings(void)
{
    // Combine closely spaced edits and limit the rate of EEPROM retries.
    if (!settings_dirty || (uint32_t)(tick - settings_changed_at) < 50u ||
        (uint32_t)(tick - settings_last_attempt) < 100u) {
        return;
    }

    settings_last_attempt = tick;
    if (CAT24_Write(&settings, MEMORY_START_ADDRESS, sizeof(settings)) == CAT24_OK) {
        settings_dirty = 0;
    }
}

static void ModbusRTU_PIDReadSettings(ModbusRTU_t *modbus)
{
    Kp_new = ReadFloatFromRegisters(modbus, MB_REG_KP);
    Ki_new = ReadFloatFromRegisters(modbus, MB_REG_KI);
    Kd_new = ReadFloatFromRegisters(modbus, MB_REG_KD);
    referanseMM_new = ReadInt32FromRegisters(modbus, MB_REG_REFERANCE_DIST);
}

static void ModbusRTU_PIDUpdateSettings(ModbusRTU_t *modbus)
{
    ModbusRTU_PIDReadSettings(modbus);

    // Compare stored bits so a changed float encoding is saved.
    if (memcmp(&settings.Kp, &Kp_new, sizeof(Kp_new)) == 0 &&
        memcmp(&settings.Ki, &Ki_new, sizeof(Ki_new)) == 0 &&
        memcmp(&settings.Kd, &Kd_new, sizeof(Kd_new)) == 0 &&
        memcmp(&settings.referanse, &referanseMM_new, sizeof(referanseMM_new)) == 0) {
        return;
    }

    settings.Kp = Kp_new;
    settings.Ki = Ki_new;
    settings.Kd = Kd_new;
    settings.referanse = referanseMM_new;
    ModbusRTU_SettingsChanged();
}

static void ModbusRTU_PIDPublish(ModbusRTU_t *modbus)
{
    // Each record uses five registers: value, revision and origin.
    for (uint8_t i = 0; i < MB_PID_PARAMETER_COUNT; i++) {
        const ModbusPIDRecord *record = &pid_records[i];
        uint16_t address = MB_REG_PID_SYNC + i * MB_PID_RECORD_REGISTERS;

        WriteUint32ToRegisters(modbus, record->bits, address);
        WriteUint32ToRegisters(modbus, record->revision, address + 2);
        modbus->holding_registers[address + 4] = record->origin;
    }
    referanseMM = ReadInt32FromRegisters(modbus, MB_REG_REFERANCE_DIST);
}

void ModbusRTU_SyncPID(ModbusRTU_t *modbus)
{
    uint8_t changed = 0;
    if (!pid_initialized) {
        ModbusRTU_InitPID(modbus);
    }

    for (uint8_t i = 0; i < MB_PID_PARAMETER_COUNT; i++) {
        ModbusPIDRecord *record = &pid_records[i];
        uint16_t address = pid_addresses[i];
        uint32_t bits = ModbusRTU_PIDBits(modbus, address);
        if (bits == record->bits) {
            continue;
        }

        // Restore the old value if the edit cannot receive a new revision.
        if ((i < MB_PID_FLOAT_COUNT && !ModbusRTU_PIDFinite(bits)) || pid_clock == UINT32_MAX) {
            WriteUint32ToRegisters(modbus, record->bits, address);
            continue;
        }

        record->bits = bits;
        record->revision = ++pid_clock;
        record->origin = ModbusRTU_PIDOrigin(modbus);
        pid_push_pending = 1;
        changed = 1;
    }

    ModbusRTU_PIDPublish(modbus);
    if (changed) {
        ModbusRTU_PIDUpdateSettings(modbus);
    }
    if (!modbus_packet_ready_pc) {
        ModbusRTU_FlushSettings();
    }
}

uint8_t ModbusRTU_SetPID(ModbusRTU_t *modbus, float kp, float ki, float kd)
{
    const float values[MB_PID_FLOAT_COUNT] = { kp, ki, kd };
    uint32_t bits[MB_PID_FLOAT_COUNT];

    // Validate all three coefficients before writing any register.
    for (uint8_t i = 0; i < MB_PID_FLOAT_COUNT; i++) {
        memcpy(&bits[i], &values[i], sizeof(bits[i]));
        if (!ModbusRTU_PIDFinite(bits[i])) {
            return 0;
        }
    }
    for (uint8_t i = 0; i < MB_PID_FLOAT_COUNT; i++) {
        WriteUint32ToRegisters(modbus, bits[i], pid_addresses[i]);
    }

    ModbusRTU_SyncPID(modbus);
    return 1;
}

void ModbusRTU_SetReference(ModbusRTU_t *modbus, int32_t value)
{
    WriteUint32ToRegisters(modbus, (uint32_t)value, MB_REG_REFERANCE_DIST);
    ModbusRTU_SyncPID(modbus);
}

static int ModbusRTU_PIDCompare(const ModbusPIDRecord *a, const ModbusPIDRecord *b)
{
    if (a->revision != b->revision) {
        return a->revision > b->revision ? 1 : -1;
    }
    // At the same revision, the motor node's value wins.
    if (a->origin != b->origin) {
        return a->origin > b->origin ? 1 : -1;
    }
    return 0;
}

static uint8_t ModbusRTU_PIDMerge(ModbusRTU_t *modbus, const uint16_t *words)
{
    ModbusPIDRecord incoming[MB_PID_PARAMETER_COUNT];
    uint8_t changed = 0;
    uint8_t push = 0;

    // Decode and validate the whole snapshot before applying any record.
    for (uint8_t i = 0; i < MB_PID_PARAMETER_COUNT; i++) {
        const uint16_t *data = &words[i * MB_PID_RECORD_REGISTERS];
        ModbusPIDRecord *record = &incoming[i];
        record->bits = ((uint32_t)data[0] << 16) | data[1];
        record->revision = ((uint32_t)data[2] << 16) | data[3];
        record->origin = data[4];

        if ((i < MB_PID_FLOAT_COUNT && !ModbusRTU_PIDFinite(record->bits)) ||
            record->origin < PID_ORIGIN_SENSOR || record->origin > PID_ORIGIN_MOTOR) {
            return 0;
        }
        if (ModbusRTU_PIDCompare(record, &pid_records[i]) == 0 &&
            record->bits != pid_records[i].bits) {
            return 0;
        }
    }

    for (uint8_t i = 0; i < MB_PID_PARAMETER_COUNT; i++) {
        const ModbusPIDRecord *remote = &incoming[i];
        ModbusPIDRecord *local = &pid_records[i];
        int order = ModbusRTU_PIDCompare(remote, local);
        if (remote->revision > pid_clock) {
            pid_clock = remote->revision;
        }

        if (order > 0) {
            if (remote->bits != local->bits) {
                changed = 1;
            }
            *local = *remote;
            WriteUint32ToRegisters(modbus, remote->bits, pid_addresses[i]);
        } else if (order < 0) {
            push = 1;
        }
    }

    pid_push_pending = push;
    ModbusRTU_PIDPublish(modbus);
    if (changed) {
        ModbusRTU_PIDUpdateSettings(modbus);
    }
    return 1;
}

static uint8_t ModbusRTU_Overlap(uint16_t start, uint16_t count, uint16_t a, uint16_t n)
{
    // Register ranges end just after their last register.
    uint32_t end = (uint32_t)start + count;
    uint32_t other_end = (uint32_t)a + n;
    return start < other_end && end > a;
}

static uint8_t ModbusRTU_ValidatePIDWrite(const uint8_t *frame, uint16_t start,
                                        uint16_t count)
{
    // All four parameters must be written as complete register pairs.
    for (uint8_t i = 0; i < MB_PID_PARAMETER_COUNT; i++) {
        uint16_t address = pid_addresses[i];
        if (!ModbusRTU_Overlap(start, count, address, 2)) {
            continue;
        }
        if (frame[1] != write_multiple_holding_registers || start > address ||
            (uint32_t)start + count < (uint32_t)address + 2) {
            return 0;
        }

        if (i < MB_PID_FLOAT_COUNT) {
            uint16_t offset = 7 + 2 * (address - start);
            uint32_t bits = ((uint32_t)frame[offset] << 24) |
                            ((uint32_t)frame[offset + 1] << 16) |
                            ((uint32_t)frame[offset + 2] << 8) |
                            frame[offset + 3];
            if (!ModbusRTU_PIDFinite(bits)) {
                return 0;
            }
        }
    }
    return 1;
}

static void ModbusRTU_InitPID(ModbusRTU_t *modbus)
{
    uint8_t corrected = 0;
    pid_clock = 0;
    pid_initialized = 1;
    pid_push_pending = 0;
    pid_need_read = 1;
    settings_dirty = 0;
    settings_last_attempt = tick;

    // Initialize revisions and replace any non-finite saved gains with zero.
    for (uint8_t i = 0; i < MB_PID_PARAMETER_COUNT; i++) {
        ModbusPIDRecord *record = &pid_records[i];
        uint16_t address = pid_addresses[i];
        record->bits = ModbusRTU_PIDBits(modbus, address);
        if (i < MB_PID_FLOAT_COUNT && !ModbusRTU_PIDFinite(record->bits)) {
            record->bits = 0;
            WriteUint32ToRegisters(modbus, 0, address);
            corrected = 1;
        }
        record->revision = 0;
        record->origin = ModbusRTU_PIDOrigin(modbus);
    }

    ModbusRTU_PIDPublish(modbus);
    ModbusRTU_PIDReadSettings(modbus);
    if (corrected) {
        ModbusRTU_PIDUpdateSettings(modbus);
    }
}

// Start and Stop
// Diagnostics for the exchange between the nodes.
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

void ModbusRTU_SyncActive(ModbusRTU_t *modbus)
{
    if (modbus->holding_registers[MB_REG_MODE] == motor_node) {
        if (!motor_initialized) {
            motor_seen_active = active;
            motor_initialized = 1;
        } else if (active != motor_seen_active) {
            motor_revision++;
            motor_seen_active = active;
        }

        // The sensor reads the motor state together with its revision.
        modbus->holding_registers[MB_REG_ACTIVE_SYNC] = active;
        modbus->holding_registers[MB_REG_ACTIVE_REV] = motor_revision;
    } else if (!sensor_initialized) {
        sensor_seen_active = active;
        sensor_initialized = 1;
    } else if (active != sensor_seen_active) {
        ModbusRTU_SetActive(modbus, active);
    }

    modbus->holding_registers[MB_REG_ACTIVE] = active;
}

// Called for a local Start or Stop, including a repeated Stop.
void ModbusRTU_SetActive(ModbusRTU_t *modbus, uint16_t value)
{
    if (value > 1u) return;

    if (modbus->holding_registers[MB_REG_MODE] == motor_node) {
        active = value;
        motor_seen_active = value;
        motor_initialized = 1;
        // A repeated Stop also makes older Start commands stale.
        motor_revision++;
    } else {
        // Finish a pending Stop before accepting a new Start.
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



static ModbusMasterState master = { .need_state = 1 };

typedef struct {
    uint8_t function;
    uint16_t address;
    uint16_t value; // Register count, or the value for FC06.
    uint16_t registers[MB_PID_SYNC_REGISTERS];
} ModbusMasterRequest;

static void ModbusRTU_MasterFinishRequest(void)
{
    master.waiting = 0;
    master.finished_at = tick;
}

static void ModbusRTU_MasterRequireSync(void)
{
    master.need_state = 1;
    pid_need_read = 1;
    ModbusRTU_MasterFinishRequest();
}

static uint8_t ModbusRTU_MasterReplyMatches(const uint8_t *reply, uint16_t length)
{
    if (master.expected[1] == read_holding_registers) {
        uint16_t count = ModbusRTU_ReadWord(master.expected + 4);
        if (length != 5u + 2u * count || reply[1] != master.expected[1] ||
            reply[2] != 2u * count) return 0;
        // A state snapshot contains Active (0/1) followed by its revision.
        return count != 2 || (reply[3] == 0 && reply[4] <= 1);
    }
    return length == 8 && memcmp(reply, master.expected, sizeof(master.expected)) == 0;
}

static void ModbusRTU_MasterAcceptState(ModbusRTU_t *modbus, const uint8_t *reply)
{
    uint16_t received_active = ModbusRTU_ReadWord(reply + 3);
    uint16_t received_revision = ModbusRTU_ReadWord(reply + 5);

    // A newer motor Stop takes precedence over a pending sensor Start.
    if (sensor_command_pending && active == 1 && master.remote_known &&
        received_revision != master.remote_revision && received_active == 0)
        sensor_command_pending = 0;
    if (!sensor_command_pending) {
        active = received_active;
        sensor_seen_active = active;
        modbus->holding_registers[MB_REG_ACTIVE] = active;
    }
    master.remote_revision = received_revision;
    master.remote_known = 1;
    master.last_state_at = tick;
    if (master.state_read_checks_start)
        master.checked_start_number = master.state_read_command_number;
    master.need_state = 0;
    mb_master_active_confirmed = received_active;
}

static uint8_t ModbusRTU_MasterAcceptReply(ModbusRTU_t *modbus, const uint8_t *reply)
{
    if (master.expected[1] == read_holding_registers) {
        if (ModbusRTU_ReadWord(master.expected + 2) != MB_REG_PID_SYNC) {
            ModbusRTU_MasterAcceptState(modbus, reply);
            return 1;
        }
        uint16_t registers[MB_PID_SYNC_REGISTERS];
        for (uint8_t i = 0; i < MB_PID_SYNC_REGISTERS; i++)
            registers[i] = ModbusRTU_ReadWord(reply + 3 + 2 * i);
        uint8_t accepted = ModbusRTU_PIDMerge(modbus, registers);
        pid_need_read = !accepted;
        if (accepted) master.last_pid_at = tick;
        return accepted;
    }

    switch (master.command_sent) {
    case MASTER_ACTIVE_COMMAND:
        master.remote_revision = (uint16_t)(master.sent_revision + 1u);
        if (sensor_command_number == master.sent_command_number)
            sensor_command_pending = 0;
        mb_master_active_confirmed = master.sent_value;
        master.need_state = 1;
        break;
    case MASTER_PID_COMMAND:
        // Read back the PID values after the write.
        pid_push_pending = 0;
        pid_need_read = 1;
        break;
    case MASTER_CONTROL_COMMAND:
        // Track the control value from the acknowledged frame.
        master.confirmed_control_bits = master.sent_control_bits;
        master.control_known = 1;
        master.last_control_ack_at = tick;
        break;
    case MASTER_OTHER_REQUEST:
        break;
    }
    return 1;
}

static void ModbusRTU_MasterReceiveReply(ModbusRTU_t *modbus)
{
    uint8_t reply[5 + MB_PID_REPLY_BYTES];
    uint16_t length = rx_len_sensor;
    uint8_t match = 0;
    uint8_t exception = 0;

    if (master.waiting && length >= 5 && length <= sizeof(reply)) {
        for (uint16_t i = 0; i < length; i++) reply[i] = rx_buf_sensor[i];
        if (reply[0] == master.expected[0] && ModbusRTU_CheckCRC(reply, length)) {
            exception = length == 5 && reply[1] == (uint8_t)(master.expected[1] | 0x80u);
            match = ModbusRTU_MasterReplyMatches(reply, length);
        }
    }
    ModbusRTU_ReleaseRxSensor();

    if (match) {
        if (ModbusRTU_MasterAcceptReply(modbus, reply)) mb_master_replies++;
        else mb_master_bad_replies++;
        ModbusRTU_MasterFinishRequest();
        return;
    }

    mb_master_bad_replies++;
    // Corrupt/unrelated data leaves the request waiting for its normal timeout.
    if (!exception) return;
    if (master.command_sent == MASTER_ACTIVE_COMMAND && master.sent_value == 1 &&
        sensor_command_number == master.sent_command_number)
        sensor_command_pending = 0;
    if (master.command_sent == MASTER_CONTROL_COMMAND) master.control_known = 0;
    ModbusRTU_MasterRequireSync();
}

static void ModbusRTU_MasterTimeout(void)
{
    mb_master_timeouts++;
    // Keep a pending Stop and cancel an unconfirmed Start.
    if (sensor_command_pending && active == 1) sensor_command_pending = 0;
    if (master.command_sent == MASTER_CONTROL_COMMAND) master.control_known = 0;
    ModbusRTU_MasterRequireSync();
}

static void ModbusRTU_MasterSetRequest(ModbusMasterRequest *request,
                                       uint8_t function, uint16_t address, uint16_t value)
{
    request->function = function;
    request->address = address;
    request->value = value;
}

static void ModbusRTU_MasterCopyRegisters(const ModbusRTU_t *modbus,
                                          ModbusMasterRequest *request,
                                          uint16_t address, uint16_t count)
{
    ModbusRTU_MasterSetRequest(request, write_multiple_holding_registers, address, count);
    memcpy(request->registers, modbus->holding_registers + address,
           count * sizeof(request->registers[0]));
}

static uint8_t ModbusRTU_MasterSelectActive(ModbusMasterRequest *request, uint32_t now)
{
    uint8_t start_pending = sensor_command_pending && active == 1;
    uint8_t new_start = start_pending &&
        master.checked_start_number != sensor_command_number;
    uint8_t poll_due = !sensor_command_pending &&
        (uint32_t)(now - master.last_state_at) >= MASTER_ACTIVE_POLL_MS;

    // Read the motor state before sending a new Start.
    if (master.need_state || !master.remote_known || new_start || poll_due) {
        ModbusRTU_MasterSetRequest(request, read_holding_registers, MB_REG_ACTIVE_SYNC, 2);
        master.state_read_checks_start = start_pending;
        master.state_read_command_number = sensor_command_number;
        return 1;
    }

    if (!sensor_command_pending) return 0;

    // Save the command and revision so we can check the reply.
    ModbusRTU_MasterSetRequest(request, write_multiple_holding_registers, MB_REG_ACTIVE_SYNC, 2);
    master.sent_value = active;
    master.sent_revision = master.remote_revision;
    master.sent_command_number = sensor_command_number;
    request->registers[0] = master.sent_value;
    request->registers[1] = master.sent_revision;
    master.command_sent = MASTER_ACTIVE_COMMAND;
    return 1;
}

static uint8_t ModbusRTU_MasterSelectBackground(ModbusRTU_t *modbus,
                                               ModbusMasterRequest *request, uint32_t now)
{
    uint8_t pid_due = (uint32_t)(now - master.last_pid_at) >= MASTER_PID_POLL_MS;

    // A required PID read comes first. Otherwise send local changes before polling.
    if (pid_need_read || (!pid_push_pending && pid_due)) {
        ModbusRTU_MasterSetRequest(request, read_holding_registers, MB_REG_PID_SYNC,
                                  MB_PID_SYNC_REGISTERS);
    } else if (pid_push_pending) {
        ModbusRTU_MasterCopyRegisters(modbus, request, MB_REG_PID_SYNC, MB_PID_SYNC_REGISTERS);
        master.command_sent = MASTER_PID_COMMAND;
    } else if ((uint32_t)(now - master.last_error_at) >= MASTER_MEASUREMENT_MS) {
        ModbusRTU_MasterCopyRegisters(modbus, request, MB_REG_AVVIK, 2);
        master.last_error_at = tick;
    } else if ((uint32_t)(now - master.last_accel_at) >= MASTER_MEASUREMENT_MS) {
        ModbusRTU_MasterCopyRegisters(modbus, request, MB_REG_X_SENSOR_DATA, 6);
        master.last_accel_at = tick;
    } else if ((uint32_t)(now - master.last_distance_at) >= MASTER_MEASUREMENT_MS) {
        uint16_t distance = ADC3_les_reg();
        ModbusRTU_MasterSetRequest(request, write_single_holding_register,
                                  MB_REG_DISTANCE_RAW, distance);
        distance_reg = distance;
        modbus->holding_registers[MB_REG_DISTANCE_RAW] = distance;
        master.last_distance_at = tick;
    } else {
        return 0;
    }

    master.background_after_control = 0;
    return 1;
}

static uint8_t ModbusRTU_MasterSelectRequest(ModbusRTU_t *modbus,
                                            ModbusMasterRequest *request)
{
    uint32_t now = tick;
    master.command_sent = MASTER_OTHER_REQUEST;

    if (ModbusRTU_MasterSelectActive(request, now)) return 1;

    uint32_t control_bits = ReadUint32FromRegisters(modbus, MB_REG_MOTOR_CONTROL_SIGNAL);
    uint8_t control_due = !master.control_known ||
        control_bits != master.confirmed_control_bits ||
        (uint32_t)(now - master.last_control_ack_at) >= MASTER_CONTROL_HEARTBEAT_MS;

    // After a control write, give a waiting background request a turn.
    if ((pid_need_read || !control_due || master.background_after_control) &&
        ModbusRTU_MasterSelectBackground(modbus, request, now)) {
        return 1;
    }

    if (!control_due) return 0;

    ModbusRTU_MasterSetRequest(request, write_multiple_holding_registers,
                              MB_REG_MOTOR_CONTROL_SIGNAL, 2);
    request->registers[0] = (uint16_t)(control_bits >> 16);
    request->registers[1] = (uint16_t)control_bits;
    master.sent_control_bits = control_bits;
    master.command_sent = MASTER_CONTROL_COMMAND;
    master.background_after_control = 1;
    return 1;
}

static void ModbusRTU_MasterSendRequest(ModbusRTU_t *modbus,
                                       ModbusMasterRequest *request)
{
    master.expected[0] = (uint8_t)modbus->slave_id;
    master.expected[1] = request->function;
    ModbusRTU_WriteWord(master.expected + 2, request->address);
    ModbusRTU_WriteWord(master.expected + 4, request->value);
    mb_master_last_register = request->address;
    master.waiting = 1;

    if (request->function == read_holding_registers) {
        uint8_t frame[8];
        memcpy(frame, master.expected, sizeof(master.expected));
        ModbusRTU_AppendCRC(frame, 6);
        ModbusRTU_MasterSend(frame, sizeof(frame));
    } else if (request->function == write_multiple_holding_registers) {
        ModbusRTU_WriteMultipleRegisters(modbus, request->registers, request->address,
                                         (uint8_t)request->value);
    } else {
        ModbusRTU_WriteSingleRegister(modbus, request->value, request->address);
    }
    master.sent_at = tick;
}

void ModbusRTU_MasterTask(ModbusRTU_t *modbus)
{
    ModbusMasterRequest request;
    if (modbus->holding_registers[MB_REG_MODE] == sensor_node) {
          WriteUint32ToRegisters(modbus, a_xf_k, MB_REG_X_SENSOR_DATA);
          WriteUint32ToRegisters(modbus, a_yf_k, MB_REG_Y_SENSOR_DATA);
          WriteUint32ToRegisters(modbus, a_zf_k, MB_REG_Z_SENSOR_DATA);
      }

    if (modbus->holding_registers[MB_REG_MODE] != sensor_node) return;
    ModbusRTU_SyncActive(modbus);
    ModbusRTU_SyncPID(modbus);
    if (modbus_packet_ready_sensor) ModbusRTU_MasterReceiveReply(modbus);

    if (master.waiting) {
        if ((uint32_t)(tick - master.sent_at) >= MASTER_REPLY_TIMEOUT_MS)
            ModbusRTU_MasterTimeout();
        return;
    }
    // Wait 5 ms after the transaction and the last received byte.
    if ((uint32_t)(tick - master.finished_at) < MASTER_FRAME_GAP_MS ||
        (uint32_t)(tick - mb_uart3_last_rx_tick) < MASTER_FRAME_GAP_MS) return;
    ModbusRTU_ReleaseRxSensor();
    if (ModbusRTU_MasterSelectRequest(modbus, &request))
        ModbusRTU_MasterSendRequest(modbus, &request);
}

// Modbus server on the PC and motor links
enum {
    MB_ERR_VALUE = 3,
    MB_ERR_REVISION = 6
};

static void ModbusRTU_SendReply(uint8_t *reply, uint8_t length, uint8_t pc)
{
    ModbusRTU_AppendCRC(reply, length);

    if (pc) {
        ModbusRTU_SlavePCSend(reply, (uint8_t)(length + 2));
    } else {
        ModbusRTU_SlaveSendMotor(reply, (uint8_t)(length + 2));
    }
}

// Start and Stop from the sensor include the expected motor revision.
static uint8_t ModbusRTU_MotorStateCommand(ModbusRTU_t *modbus, const uint8_t *frame,
                                          uint16_t length)
{
    if (frame[1] != write_multiple_holding_registers ||
        ModbusRTU_ReadWord(frame + 2) != MB_REG_ACTIVE_SYNC) {
        return 0;
    }

    uint8_t error = 0;
    if (length != 13 || ModbusRTU_ReadWord(frame + 4) != 2 || frame[6] != 4) {
        error = MB_ERR_VALUE;
    } else {
        uint16_t requested = ModbusRTU_ReadWord(frame + 7);
        uint16_t revision = ModbusRTU_ReadWord(frame + 9);

        if (requested > 1u) {
            error = MB_ERR_VALUE;
        } else if (revision != motor_revision) {
            error = MB_ERR_REVISION;
        } else {
            ModbusRTU_SetActive(modbus, requested);
        }
    }

    uint8_t reply[8];
    reply[0] = (uint8_t)modbus->slave_id;
    if (error) {
        reply[1] = write_multiple_holding_registers | 0x80u;
        reply[2] = error;
        ModbusRTU_SendReply(reply, 3, 0);
    } else {
        memcpy(reply + 1, frame + 1, 5);
        ModbusRTU_SendReply(reply, 6, 0);
    }
    return 1;
}

static uint8_t ModbusRTU_ApplyRegisterWrite(ModbusRTU_t *modbus, const uint8_t *frame,
                                           uint16_t start, uint16_t count, uint8_t pc)
{
    const uint8_t *values = frame + (frame[1] == write_single_holding_register ? 4 : 7);

    // The complete sync block is part of the exchange between the nodes.
    if (ModbusRTU_Overlap(start, count, MB_REG_PID_SYNC, MB_PID_SYNC_REGISTERS)) {
        if (pc || frame[1] != write_multiple_holding_registers ||
            start != MB_REG_PID_SYNC || count != MB_PID_SYNC_REGISTERS) {
            return 0;
        }

        uint16_t words[MB_PID_SYNC_REGISTERS];
        for (uint16_t i = 0; i < count; i++) {
            words[i] = ModbusRTU_ReadWord(values + 2u * i);
        }
        return ModbusRTU_PIDMerge(modbus, words);
    }

    // Check the settings before writing any register.
    if (!ModbusRTU_ValidatePIDWrite(frame, start, count)) return 0;
    if (ModbusRTU_Overlap(start, count, MB_REG_MODE, 1) &&
        ModbusRTU_ReadWord(values + 2u * (MB_REG_MODE - start)) > sensor_node) {
        return 0;
    }

    for (uint16_t i = 0; i < count; i++) {
        modbus->holding_registers[start + i] = ModbusRTU_ReadWord(values + 2u * i);
    }

    ModbusRTU_SyncPID(modbus);
    if (ModbusRTU_Overlap(start, count, MB_REG_ACTIVE, 1)) {
        ModbusRTU_SetActive(modbus, modbus->holding_registers[MB_REG_ACTIVE]);
    }

    modbus_mode = (ModbusMode_t)modbus->holding_registers[MB_REG_MODE];
    if (settings.mode != modbus_mode) {
        settings.mode = modbus_mode;
        ModbusRTU_SettingsChanged();
    }
    return 1;
}

static void ModbusRTU_HandleRequest(ModbusRTU_t *modbus, const uint8_t *frame,
                                    uint16_t length, uint8_t pc)
{
    uint8_t reply[256];
    uint8_t function = frame[1];
    uint8_t accepted = 0;
    uint16_t start = 0, count = 0;
    uint8_t reply_length;

    // Check the register range and expected size before using the data.
    if (length >= 8 && (function == read_holding_registers ||
        function == write_single_holding_register ||
        function == write_multiple_holding_registers)) {
        uint8_t multiple_write = function == write_multiple_holding_registers;
        start = ModbusRTU_ReadWord(frame + 2);
        count = function == write_single_holding_register ? 1 :
                ModbusRTU_ReadWord(frame + 4);

        uint32_t data_bytes = 2u * count;
        uint32_t expected_length = multiple_write ? 9u + data_bytes : 8u;
        accepted = count != 0 && (uint32_t)start + count <= MODBUS_REGISTERS &&
                   length == expected_length &&
                   (!multiple_write || frame[6] == data_bytes);
    }

    if (accepted && function != read_holding_registers) {
        accepted = ModbusRTU_ApplyRegisterWrite(modbus, frame, start, count, pc);
    }

    reply[0] = pc ? modbus->PC_slave_id : (uint8_t)modbus->slave_id;
    reply[1] = function;

    if (!accepted) {
        // Use the same exception code for all rejected register requests.
        reply[1] |= 0x80u;
        reply[2] = MB_ERR_VALUE;
        reply_length = 3;
    } else if (function == read_holding_registers) {
        reply[2] = (uint8_t)(2u * count);
        for (uint16_t i = 0; i < count; i++) {
            ModbusRTU_WriteWord(reply + 3 + 2u * i, modbus->holding_registers[start + i]);
        }
        reply_length = (uint8_t)(3u + 2u * count);
    } else {
        // A write reply echoes the starting address and the value or count.
        memcpy(reply + 2, frame + 2, 4);
        reply_length = 6;
    }

    ModbusRTU_SendReply(reply, reply_length, pc);
}

// The ready flag keeps the USART interrupt from changing the buffered frame.
static uint8_t ModbusRTU_CopyRequest(uint8_t *frame, const volatile uint8_t *buffer,
                                    uint16_t length, uint16_t address)
{
    for (uint16_t i = 0; i < length; i++) {
        frame[i] = buffer[i];
    }
    return frame[0] == address && ModbusRTU_CheckCRC(frame, length);
}

// Both nodes respond to the PC.
void ModbusRTU_Slave_PCTask(ModbusRTU_t *modbus)
{
    uint8_t frame[256];
    ModbusRTU_SyncActive(modbus);
    ModbusRTU_SyncPID(modbus);

    WriteUint32ToRegisters(modbus, tick, MB_REG_UPTIME);
    if (!modbus_packet_ready_pc) return;

    uint16_t length = rx_len_pc;
    if (length >= 4 && length <= sizeof(frame) &&
        ModbusRTU_CopyRequest(frame, rx_buf_pc, length, modbus->PC_slave_id)) {
        ModbusRTU_HandleRequest(modbus, frame, length, 1);
    }

    ModbusRTU_SyncActive(modbus);
    ModbusRTU_ReleaseRxPC();
    ModbusRTU_FlushSettings();
}

// The motor responds to requests from the sensor.
void ModbusRTUSlaveMotorTask(ModbusRTU_t *modbus)
{
    uint8_t frame[256];
    if (modbus->holding_registers[MB_REG_MODE] != motor_node) return;

    WriteUint32ToRegisters(modbus, tick, MB_REG_UPTIME);
    ModbusRTU_SyncActive(modbus);
    ModbusRTU_SyncPID(modbus);
    if (!modbus_packet_ready_sensor) return;

    uint16_t length = rx_len_sensor;
    if (length >= 8 && length <= sizeof(frame) &&
        ModbusRTU_CopyRequest(frame, rx_buf_sensor, length, modbus->slave_id)) {
        if (!ModbusRTU_MotorStateCommand(modbus, frame, length)) {
            ModbusRTU_HandleRequest(modbus, frame, length, 0);
        }
    }

    ModbusRTU_SyncActive(modbus);
    ModbusRTU_ReleaseRxSensor();
    ModbusRTU_FlushSettings();
}

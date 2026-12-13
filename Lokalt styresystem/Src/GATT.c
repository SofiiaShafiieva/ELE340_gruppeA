/*
 * GATT.c
 *
 * Created on: Oct 4, 2026
 * Author: sofiiashafiieva
 */

#include <stdint.h>
#include <string.h>
#include "BLE.h"
#include "GATT.h"

// The characteristics share a base UUID. The id selects the characteristic.
#define UUID_LE(id) { \
    0x9E, 0xCA, 0xDC, 0x24, 0x0E, 0xE5, 0xA9, 0xE0, \
    0x93, 0xF3, 0xA3, 0xB5, (id), 0x00, 0x40, 0x6E \
}

const GATT_CharSpec gatt_specs[GATT_CHAR_COUNT] = {
    //                         UUID        Bytes  Properties                               Sec Evt Key Var
    [GATT_RX]                = { UUID_LE(2), 20, GATT_PROP_WRITE | GATT_PROP_WRITE_CMD,      0, 1, 16, 1 },
    [GATT_TX]                = { UUID_LE(3), 20, GATT_PROP_READ  | GATT_PROP_NOTIFY,         0, 1, 16, 1 },
    [GATT_UPTIME]            = { UUID_LE(4),  4, GATT_PROP_READ,                             0, 0, 16, 0 },
    [GATT_ACTIVE]              = { UUID_LE(5),  2, GATT_PROP_READ  | GATT_PROP_WRITE,          0, 1, 16, 0 },
    [GATT_SENS_ACCEL]        = { UUID_LE(6), 12, GATT_PROP_READ  | GATT_PROP_NOTIFY,         0, 1, 16, 0 },
    [GATT_SENS_DISTANCE_RAW] = { UUID_LE(7),  2, GATT_PROP_READ  | GATT_PROP_NOTIFY,         0, 1, 16, 0 },
    [GATT_SENS_DISTANCE_MM]  = { UUID_LE(8), 12, GATT_PROP_READ  | GATT_PROP_NOTIFY,         0, 0, 16, 0 },
    [GATT_REFERENCE_WRITE]   = { UUID_LE(9),  8, GATT_PROP_WRITE,                            0, 1, 16, 0 },
};

GATT_CharHandles gatt_handles[GATT_CHAR_COUNT];

static uint16_t get_le16(const uint8_t *data)
{
    return (uint16_t)data[0] | ((uint16_t)data[1] << 8);
}

static void put_le16(uint8_t *data, uint16_t value)
{
    data[0] = (uint8_t)value;
    data[1] = (uint8_t)(value >> 8);
}

static void put_u32_le(uint8_t *data, uint32_t value)
{
    data[0] = (uint8_t)value;
    data[1] = (uint8_t)(value >> 8);
    data[2] = (uint8_t)(value >> 16);
    data[3] = (uint8_t)(value >> 24);
}

uint8_t GATT_Table_RecordCount(void)
{
    uint8_t records = 1;  // Service declaration.

    for (uint8_t i = 0; i < GATT_CHAR_COUNT; i++) {
        records += 2;  // Characteristic declaration and value.
        if (gatt_specs[i].properties & GATT_PROP_NOTIFY) {
            records++;  // The client uses this record to enable notifications.
        }
    }
    return records;
}

int16_t GATT_Table_Create(void)
{
    if (!ble_service_handle) return BLE_NOT_READY;

    memset(gatt_handles, 0, sizeof(gatt_handles));
    ble_rx_char_handle = 0;
    ble_tx_char_handle = 0;

    for (unsigned i = 0; i < GATT_CHAR_COUNT; i++) {
        const GATT_CharSpec *spec = &gatt_specs[i];

        // Add Characteristic (0xFD04), with 26 parameter bytes.
        uint8_t cmd[30] = { 0x01, 0x04, 0xFD, 26 };
        put_le16(cmd + 4, ble_service_handle);
        cmd[6] = 0x02;  // 128-bit UUID.
        memcpy(cmd + 7, spec->uuid_le, 16);
        put_le16(cmd + 23, spec->max_length);
        cmd[25] = spec->properties;
        cmd[26] = spec->security;
        cmd[27] = spec->event_mask;
        cmd[28] = spec->min_key_size;
        cmd[29] = spec->variable_length;

        int status = BLE_command(cmd, sizeof(cmd));
        if (status != BLE_OK) return status;
        if (ble_event_len < 9) return BLE_BAD_RESPONSE;

        uint16_t handle = get_le16(ble_event + 7);
        if (!handle || handle > 0xFFFDu) return BLE_BAD_RESPONSE;

        // BlueNRG places the value and notification setting after the declaration.
        gatt_handles[i].declaration = handle;
        gatt_handles[i].value = (uint16_t)(handle + 1u);
        if (spec->properties & GATT_PROP_NOTIFY) {
            gatt_handles[i].cccd = (uint16_t)(handle + 2u);
        }

        // The BLE event handler also needs the RX and TX declaration handles.
        if (i == GATT_RX) ble_rx_char_handle = handle;
        if (i == GATT_TX) ble_tx_char_handle = handle;
    }

    return BLE_OK;
}

int16_t GATT_Table_Update(GATT_CharId id, const uint8_t *data,
                          uint8_t length)
{
    // Check the index and data before looking up the characteristic.
    if ((unsigned)id >= GATT_CHAR_COUNT ||
        !data || !length || length > BLE_MAX_DATA)
        return BLE_BAD_ARGUMENT;

    // Check the length allowed for this characteristic.
    const GATT_CharSpec *spec = &gatt_specs[id];
    if (length > spec->max_length ||
        (!spec->variable_length && length != spec->max_length))
        return BLE_BAD_ARGUMENT;

    // The module must have created the service and characteristic.
    uint16_t handle = gatt_handles[id].declaration;
    if (!ble_service_handle || !handle) return BLE_NOT_READY;

    // 0x01 marks an HCI command. The opcode 0xFD06 is low byte first.
    uint8_t cmd[10 + BLE_MAX_DATA] = { 0x01, 0x06, 0xFD };

    // Two handles, offset and value length take 6 bytes.
    cmd[3] = (uint8_t)(6u + length);
    put_le16(cmd + 4, ble_service_handle);
    put_le16(cmd + 6, handle);

    cmd[8] = 0;      // Start at the first byte of the characteristic.
    cmd[9] = length; // Number of bytes in the new value.
    memcpy(cmd + 10, data, length);

    // Send the command and return the result.
    return BLE_command(cmd, (uint16_t)(10u + length));
}

int16_t GATT_Table_UpdateUptime(void)
{
    uint8_t data[4];
    put_u32_le(data, tick);
    return GATT_Table_Update(GATT_UPTIME, data, sizeof(data));
}

int16_t GATT_Table_UpdateAccelSens(int32_t x, int32_t y, int32_t z)
{
    uint8_t data[12];
    put_u32_le(data, (uint32_t)x);
    put_u32_le(data + 4, (uint32_t)y);
    put_u32_le(data + 8, (uint32_t)z);
    return GATT_Table_Update(GATT_SENS_ACCEL, data, sizeof(data));
}

int16_t GATT_Table_UpdateDistanceRaw(uint16_t distance_raw)
{
    uint8_t data[2];
    put_le16(data, distance_raw);
    return GATT_Table_Update(GATT_SENS_DISTANCE_RAW, data, sizeof(data));
}

int16_t GATT_Table_UpdateDistanceMM(int32_t distance_mm, int32_t reference_mm,
                                   uint32_t applied_token)
{
    uint8_t data[12];
    put_u32_le(data, (uint32_t)distance_mm);
    put_u32_le(data + 4, (uint32_t)reference_mm);
    put_u32_le(data + 8, applied_token);
    return GATT_Table_Update(GATT_SENS_DISTANCE_MM, data, sizeof(data));
}

int16_t GATT_Table_UpdateMode(uint16_t mode)
{
    uint8_t data[2];
    put_le16(data, mode);
    return GATT_Table_Update(GATT_ACTIVE, data, sizeof(data));
}

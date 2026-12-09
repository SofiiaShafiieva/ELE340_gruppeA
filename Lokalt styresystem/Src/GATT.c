/*
 * GATT.c
 *
 *  Created on: Oct 4, 2026
 *      Author: sofiiashafiieva
 */


#include <stdint.h>
#include <string.h>
#include "BLE.h"
#include "GATT.h"
extern volatile uint32_t tick;


#define UUID_LE(id) { \
    0x9E,0xCA,0xDC,0x24,0x0E,0xE5,0xA9,0xE0, \
    0x93,0xF3,0xA3,0xB5,(id),0x00,0x40,0x6E \
}

const GATT_CharSpec gatt_specs[GATT_CHAR_COUNT] = {
    /* id         UUID         max bytes  properties                         sec evt key variable */
    [GATT_RX]     = { UUID_LE(2), 20, GATT_PROP_WRITE | GATT_PROP_WRITE_CMD,     0,  1, 16, 1 },
    [GATT_TX]     = { UUID_LE(3), 20, GATT_PROP_READ | GATT_PROP_NOTIFY,         0,  1, 16, 1 },
    [GATT_UPTIME] = { UUID_LE(4),  4, GATT_PROP_READ,                            0,  0, 16, 0 },
    [GATT_MODE]   = { UUID_LE(5),  2, GATT_PROP_READ | GATT_PROP_WRITE,          0,  1, 16, 0 },
    [GATT_SENS_ACCEL]  = { UUID_LE(6), 12, GATT_PROP_READ | GATT_PROP_NOTIFY,         0,  1, 16, 0 },
	[GATT_SENS_DISTANCE_RAW]  = { UUID_LE(7), 2, GATT_PROP_READ | GATT_PROP_NOTIFY,         0,  1, 16, 0 },
    [GATT_SENS_DISTANCE_MM] = { UUID_LE(8), 12, GATT_PROP_READ | GATT_PROP_NOTIFY, 0, 0, 16, 0 },
    [GATT_REFERENCE_WRITE]   = { UUID_LE(9),  8, GATT_PROP_WRITE,                   0, 1, 16, 0 },
};

GATT_CharHandles gatt_handles[GATT_CHAR_COUNT];

static uint16_t get_le16(const uint8_t *p){
	return(uint16_t)p[0]|(uint16_t)p[1]<<8;
}

static void put_le16(uint8_t *p, uint16_t value){
	p[0]=(uint8_t)value;
	p[1]=(uint8_t)(value>>8);
}

uint8_t GATT_Table_RecordCount(void){
	uint8_t records=1;/* Primary Service declaration (UUID 0x2800)*/
	for(uint8_t i = 0;i<GATT_CHAR_COUNT;i++){
		records+=2; /* Characteristic declaration 0x2803 + its value. */
		if(gatt_specs[i].properties & GATT_PROP_NOTIFY){
			records++;
		}
	}
	return records;

}

int16_t GATT_Table_Create(void)
{
    unsigned i;
    if (!ble_service_handle) return BLE_NOT_READY;
    memset(gatt_handles, 0, sizeof(gatt_handles));
    ble_rx_char_handle = 0;
    ble_tx_char_handle = 0;

    for (i = 0; i < GATT_CHAR_COUNT; i++)
    {
        const GATT_CharSpec *spec = &gatt_specs[i];
        uint8_t cmd[30];
        uint16_t handle;
        int status;

        /* ACI GATT Add Char: opcode FD04, 26 parameter bytes.
           Serialize fields explicitly: do not send the C struct itself. */
        cmd[0] = 0x01;
        cmd[1] = 0x04;
        cmd[2] = 0xFD;
        cmd[3] = 26;
        put_le16(cmd + 4, ble_service_handle);
        cmd[6] = 0x02; /* UUID type 128-bit. */
        memcpy(cmd + 7, spec->uuid_le, 16);
        put_le16(cmd + 23, spec->max_length);
        cmd[25] = spec->properties;
        cmd[26] = spec->security;
        cmd[27] = spec->event_mask;
        cmd[28] = spec->min_key_size;
        cmd[29] = spec->variable_length;

        status = BLE_command(cmd, sizeof(cmd));
        if (status != BLE_OK) return status;
        if (ble_event_len < 9) return BLE_BAD_RESPONSE;
        handle = get_le16(ble_event + 7);
        if (!handle || handle > 0xFFFDu) return BLE_BAD_RESPONSE;

        /* This layout is the BlueNRG Add Char layout, not a promise that every
           possible GATT server always assigns adjacent handles this way. */
        gatt_handles[i].declaration = handle;
        gatt_handles[i].value = (uint16_t)(handle + 1u);
        if (spec->properties & GATT_PROP_NOTIFY)
            gatt_handles[i].cccd = (uint16_t)(handle + 2u);

        /* Preserve the handle variables used by the current RX/TX parser. */
        if (i == GATT_RX) ble_rx_char_handle = handle;
        if (i == GATT_TX) ble_tx_char_handle = handle;
    }
    return BLE_OK;
}

int16_t GATT_Table_Update(GATT_CharId id, const uint8_t *data, uint8_t length)
{
    uint8_t cmd[10 + BLE_MAX_DATA];
    const GATT_CharSpec *spec;
    if ((unsigned)id >= GATT_CHAR_COUNT || !data || !length || length > BLE_MAX_DATA)
        return BLE_BAD_ARGUMENT;
    spec = &gatt_specs[id];
    if (length > spec->max_length || (!spec->variable_length && length != spec->max_length))
        return BLE_BAD_ARGUMENT;
    if (!ble_service_handle || !gatt_handles[id].declaration)
        return BLE_NOT_READY;

    /* Same ACI GATT Update Char Value command as BLE_send, with selectable char. */
    cmd[0] = 0x01;
    cmd[1] = 0x06;
    cmd[2] = 0xFD;
    cmd[3] = (uint8_t)(6u + length);
    put_le16(cmd + 4, ble_service_handle);
    put_le16(cmd + 6, gatt_handles[id].declaration);
    cmd[8] = 0; /* Value offset. */
    cmd[9] = length;
    memcpy(cmd + 10, data, length);
    return BLE_command(cmd, (uint16_t)(10u + length));
}

static void put_u32_le(uint8_t *data, uint32_t value)
{
    data[0] = (uint8_t)value;
    data[1] = (uint8_t)(value >> 8);
    data[2] = (uint8_t)(value >> 16);
    data[3] = (uint8_t)(value >> 24);
}


int16_t GATT_Table_UpdateUptime(void)
{
    uint32_t snapshot = tick;
    uint8_t data[4];
    data[0] = (uint8_t)snapshot;
    data[1] = (uint8_t)(snapshot >> 8);
    data[2] = (uint8_t)(snapshot >> 16);
    data[3] = (uint8_t)(snapshot >> 24);
    return GATT_Table_Update(GATT_UPTIME, data, sizeof(data));
}


int16_t GATT_Table_UpdateAccelSens(int32_t x, int32_t y, int32_t z){
	  uint8_t data[12];
	    put_u32_le(data + 0, (uint32_t)x);
	    put_u32_le(data + 4, (uint32_t)y);
	    put_u32_le(data + 8, (uint32_t)z);
	  return GATT_Table_Update(GATT_SENS_ACCEL, data, sizeof(data));
}

int16_t GATT_Table_UpdateDistanceRaw(uint16_t distance_raw){
	    uint8_t data[2];
	    data[0] = (uint8_t)distance_raw;
	    data[1] = (uint8_t)(distance_raw >> 8);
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

int16_t GATT_Table_UpdateMode(uint16_t mode){
	 uint8_t data[2];
     data[0] = (uint8_t)mode;
     data[1] = (uint8_t)(mode >> 8);
     return GATT_Table_Update(GATT_MODE, data, sizeof(data));
}

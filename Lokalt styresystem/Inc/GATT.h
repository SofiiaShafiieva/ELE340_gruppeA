/*
 * GATT.h
 *
 * Created on: Oct 4, 2026
 * Author: sofiiashafiieva
 */

#ifndef GATT_H_
#define GATT_H_

#include <stdint.h>

#define GATT_PROP_READ      0x02U
#define GATT_PROP_WRITE_CMD 0x04U
#define GATT_PROP_WRITE     0x08U
#define GATT_PROP_NOTIFY    0x10U

typedef enum {
    GATT_RX,
    GATT_TX,
    GATT_UPTIME,
    GATT_ACTIVE,
    GATT_SENS_ACCEL,
    GATT_SENS_DISTANCE_RAW,
    GATT_SENS_DISTANCE_MM,
    GATT_REFERENCE_WRITE,
    GATT_CHAR_COUNT,
} GATT_CharId;

typedef struct {
    uint8_t uuid_le[16];
    uint16_t max_length;
    uint8_t properties;
    uint8_t security;
    uint8_t event_mask;
    uint8_t min_key_size;
    uint8_t variable_length;
} GATT_CharSpec;

typedef struct {
    uint16_t declaration;
    uint16_t value;
    uint16_t cccd;
} GATT_CharHandles;

extern const GATT_CharSpec gatt_specs[GATT_CHAR_COUNT];
extern GATT_CharHandles gatt_handles[GATT_CHAR_COUNT];
/* Keep older code using the original spelling compatible. */
#define gat_handlers gatt_handles
extern volatile uint32_t tick;

uint8_t GATT_Table_RecordCount(void);
int16_t GATT_Table_Create(void);
int16_t GATT_Table_Update(GATT_CharId id, const uint8_t *data, uint8_t length);
int16_t GATT_Table_UpdateUptime(void);
int16_t GATT_Table_UpdateAccelSens(int32_t x, int32_t y, int32_t z);
int16_t GATT_Table_UpdateDistanceRaw(uint16_t distance_raw);
int16_t GATT_Table_UpdateMode(uint16_t mode);
int16_t GATT_Table_UpdateDistanceMM(int32_t distance_mm, int32_t reference_mm,
                                   uint32_t applied_token);

#endif /* GATT_H_ */

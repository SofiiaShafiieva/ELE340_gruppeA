/*
 * CAT24.h
 *
 *  Created on: Oct 15, 2026
 *      Author: sofiiashafiieva
 */

#ifndef CAT24_H_
#define CAT24_H_

#include"stdint.h"

#define MEMORY_START_ADDRESS 0x0U
#define CAT24_ADDRESS 0x50U
#define CAT24_MAGIC_LEGACY 0x1234
#define CAT24_MAGIC 0x1235

#define CAT24_OK            0
#define CAT24_ERR_ARGUMENT -1
#define CAT24_ERR_TIMEOUT  -2
#define CAT24_ERR_NACK     -3
#define CAT24_ERR_BUS      -4
#define CAT24_ERR_LINES    -5




typedef struct{

	uint16_t magic;
	uint16_t mode;
	float Kp;
	float Ki;
	float Kd;
	int32_t referanse;

}EEPROM_Data_t;

extern EEPROM_Data_t settings;
extern EEPROM_Data_t readback;

extern volatile uint32_t cat24_error_isr;
extern volatile uint32_t cat24_error_cr2;

int CAT24_Write(EEPROM_Data_t *data, uint16_t addr, uint8_t data_len);
int CAT24_Read(EEPROM_Data_t *data, uint16_t addr, uint8_t data_len);
int CAT24_Init(void);
void CAT24_SetDefaults(void);

#endif /* CAT24_H_ */

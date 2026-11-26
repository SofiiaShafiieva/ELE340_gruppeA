#include "CAT24.h"
#include <stddef.h>
#include <cmsis_lib/stm32f30x_i2c.h>
#include <cmsis_lib/stm32f30x_gpio.h>
#include <cmsis_lib/stm32f30x_rcc.h>
#include "ModbusRTU.h"

#define CAT24_TIMING     0x00902025U
#define CAT24_WAIT_LIMIT 100000U

#define CAT24_CLEAR_FLAGS (I2C_ICR_STOPCF | I2C_ICR_NACKCF | \
                           I2C_ICR_BERRCF | I2C_ICR_ARLOCF | \
                           I2C_ICR_OVRCF)

_Static_assert(sizeof(EEPROM_Data_t) == 20, "EEPROM settings must fit the existing record");
_Static_assert(offsetof(EEPROM_Data_t, referanse) == 16, "EEPROM legacy prefix must remain stable");

EEPROM_Data_t settings;
EEPROM_Data_t readback;

volatile uint32_t cat24_error_isr = 0;
volatile uint32_t cat24_error_cr2 = 0;

static uint32_t lsm_timing;

static void CAT24_Pause(void)
{
    for (volatile uint32_t i = 0; i < 1024U; i++) {
        __NOP();
    }
}

static int CAT24_Error(int error)
{
    cat24_error_isr = I2C1->ISR;
    cat24_error_cr2 = I2C1->CR2;
    return error;
}

//waiting for flag and check for errors
static int CAT24_Wait(uint32_t flag)
{
    for (uint32_t n = 0; n < CAT24_WAIT_LIMIT; n++) {
        uint32_t status = I2C1->ISR;

        if (status & I2C_ISR_NACKF)
            return CAT24_Error(CAT24_ERR_NACK);

        if (status & (I2C_ISR_BERR |
                      I2C_ISR_ARLO |
                      I2C_ISR_OVR))
            return CAT24_Error(CAT24_ERR_BUS);

        if (status & flag)
            return CAT24_OK;

     //got stop to early
        if (status & I2C_ISR_STOPF)
            return CAT24_Error(CAT24_ERR_BUS);
    }

    return CAT24_Error(CAT24_ERR_TIMEOUT);
}

//Need to swith pins for I2C1 since sensor is using same i2c as eeprom
static void CAT24_SetPins(uint8_t eeprom)
{
    GPIO_InitTypeDef gpio;

    gpio.GPIO_Pin = GPIO_Pin_6 | GPIO_Pin_7 |
                    GPIO_Pin_8 | GPIO_Pin_9;
    gpio.GPIO_Mode  = GPIO_Mode_IN;
    gpio.GPIO_OType = GPIO_OType_OD;
    gpio.GPIO_PuPd  = GPIO_PuPd_NOPULL;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &gpio);

    if (eeprom) {
        GPIO_PinAFConfig(GPIOB, GPIO_PinSource8, GPIO_AF_4);
        GPIO_PinAFConfig(GPIOB, GPIO_PinSource9, GPIO_AF_4);
        gpio.GPIO_Pin = GPIO_Pin_8 | GPIO_Pin_9;
    } else {
        GPIO_PinAFConfig(GPIOB, GPIO_PinSource6, GPIO_AF_4);
        GPIO_PinAFConfig(GPIOB, GPIO_PinSource7, GPIO_AF_4);
        gpio.GPIO_Pin = GPIO_Pin_6 | GPIO_Pin_7;
    }

    gpio.GPIO_Mode = GPIO_Mode_AF;
    GPIO_Init(GPIOB, &gpio);
}

//Chosing eeprom (selected say if it need to change back to sensor)
static int CAT24_SelectBus(uint8_t *selected)
{
    uint32_t n;

    *selected = 0;

    for (n = 0; n < CAT24_WAIT_LIMIT; n++) {
        if (!(I2C1->ISR & I2C_ISR_BUSY))
            break;
    }

    if (n == CAT24_WAIT_LIMIT)
        return CAT24_Error(CAT24_ERR_TIMEOUT);

    if (!(I2C1->CR1 & I2C_CR1_PE))
        return CAT24_Error(CAT24_ERR_BUS);

    lsm_timing = I2C1->TIMINGR;

    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_GPIOB, ENABLE);

    I2C_Cmd(I2C1, DISABLE);
    CAT24_Pause();

    CAT24_SetPins(1);
    I2C1->CR2 = 0;
    I2C1->TIMINGR = CAT24_TIMING;
    I2C1->ICR = CAT24_CLEAR_FLAGS;

    *selected = 1;

   //giving time to return bus to high with help of pull up resistors
    CAT24_Pause();

    if ((GPIOB->IDR & (GPIO_Pin_8 | GPIO_Pin_9)) !=
                     (GPIO_Pin_8 | GPIO_Pin_9)) {
        return CAT24_Error(CAT24_ERR_LINES);
    }

    I2C_Cmd(I2C1, ENABLE);
    CAT24_Pause();

    for (n = 0; n < CAT24_WAIT_LIMIT; n++) {
        if (!(I2C1->ISR & I2C_ISR_BUSY))
            return CAT24_OK;
    }

    return CAT24_Error(CAT24_ERR_TIMEOUT);
}

//finishing operation
static int CAT24_Finish(int result)
{
    uint32_t n;

    if ((I2C1->CR1 & I2C_CR1_PE) &&
        (I2C1->ISR & I2C_ISR_BUSY)) {

        /* После потери арбитража STOP не формируем. */
        if (!(I2C1->ISR & I2C_ISR_ARLO))
            I2C1->CR2 |= I2C_CR2_STOP;

        for (n = 0; n < CAT24_WAIT_LIMIT; n++) {
            if (!(I2C1->ISR & I2C_ISR_BUSY))
                break;
        }

        if (n == CAT24_WAIT_LIMIT && result == CAT24_OK)
            result = CAT24_Error(CAT24_ERR_TIMEOUT);
    }

    I2C_Cmd(I2C1, DISABLE);
    CAT24_Pause();

    I2C1->CR2 = 0;
    I2C1->ICR = CAT24_CLEAR_FLAGS;

    CAT24_SetPins(0);
    I2C1->TIMINGR = lsm_timing;

    CAT24_Pause();
    I2C_Cmd(I2C1, ENABLE);
    CAT24_Pause();

    return result;
}

int CAT24_Write(EEPROM_Data_t *data,
                uint16_t addr,
                uint8_t data_len)
{
    const uint8_t *bytes = (const uint8_t *)data;
    uint8_t selected;
    int result;

    if (data == 0 || data_len == 0 ||
        data_len > sizeof(*data) ||
        (uint32_t)addr + data_len > 4096U ||
        (addr & 31U) + data_len > 32U) {
        return CAT24_ERR_ARGUMENT;
    }

    result = CAT24_SelectBus(&selected);
    if (result != CAT24_OK)
        return selected ? CAT24_Finish(result) : result;

    I2C1->CR2 = ((uint32_t)CAT24_ADDRESS << 1)| ((uint32_t)(data_len + 2U) << 16)| I2C_CR2_AUTOEND| I2C_CR2_START;


    for (uint32_t i = 0; i < (uint32_t)data_len + 2U; i++) {
        result = CAT24_Wait(I2C_ISR_TXIS);
        if (result != CAT24_OK)
            return CAT24_Finish(result);

        if (i == 0)
            I2C1->TXDR = (uint8_t)(addr >> 8);
        else if (i == 1)
            I2C1->TXDR = (uint8_t)addr;
        else
            I2C1->TXDR = bytes[i - 2U];
    }

    result = CAT24_Wait(I2C_ISR_STOPF);
    return CAT24_Finish(result);
}

int CAT24_Read(EEPROM_Data_t *data,
               uint16_t addr,
               uint8_t data_len)
{
    uint8_t buffer[sizeof(EEPROM_Data_t)];
    uint8_t *bytes = (uint8_t *)data;
    uint8_t selected;
    int result;

    if (data == 0 || data_len == 0 ||
        data_len > sizeof(*data) ||
        (uint32_t)addr + data_len > 4096U) {
        return CAT24_ERR_ARGUMENT;
    }

    result = CAT24_SelectBus(&selected);
    if (result != CAT24_OK)
        return selected ? CAT24_Finish(result) : result;

//setting addres for memory
    I2C1->CR2 = ((uint32_t)CAT24_ADDRESS << 1)
              | (2U << 16)
              | I2C_CR2_START;

    result = CAT24_Wait(I2C_ISR_TXIS);
    if (result != CAT24_OK)
        return CAT24_Finish(result);

    I2C1->TXDR = (uint8_t)(addr >> 8);

    result = CAT24_Wait(I2C_ISR_TXIS);
    if (result != CAT24_OK)
        return CAT24_Finish(result);

    I2C1->TXDR = (uint8_t)addr;

    result = CAT24_Wait(I2C_ISR_TC);
    if (result != CAT24_OK)
        return CAT24_Finish(result);

    /* Repeated START и чтение. */
    I2C1->CR2 = ((uint32_t)CAT24_ADDRESS << 1)
              | ((uint32_t)data_len << 16)
              | I2C_CR2_RD_WRN
              | I2C_CR2_AUTOEND
              | I2C_CR2_START;

    for (uint8_t i = 0; i < data_len; i++) {
        result = CAT24_Wait(I2C_ISR_RXNE);
        if (result != CAT24_OK)
            return CAT24_Finish(result);

        buffer[i] = (uint8_t)I2C1->RXDR;
    }

    result = CAT24_Wait(I2C_ISR_STOPF);
    result = CAT24_Finish(result);

    if (result == CAT24_OK) {
        for (uint8_t i = 0; i < data_len; i++)
            bytes[i] = buffer[i];
    }

    return result;
}

void CAT24_SetDefaults(void)
{
    settings.magic = CAT24_MAGIC;
    settings.mode = sensor_node;

    settings.Kp = 1.5f;
    settings.Ki = 0.25f;
    settings.Kd = 0.125f;

    settings.referanse=200;
}

int CAT24_Init(void)
{
    EEPROM_Data_t stored;
    int result;

    /* Failed reads must leave usable RAM settings for startup. */
    CAT24_SetDefaults();
    result = CAT24_Read(&stored, MEMORY_START_ADDRESS, sizeof(stored.magic));
    if (result != CAT24_OK)
        return result;

    if (stored.magic == CAT24_MAGIC) {
        result = CAT24_Read(&stored, MEMORY_START_ADDRESS, sizeof(stored));
        if (result == CAT24_OK)
            settings = stored;
        return result;
    }

    if (stored.magic == CAT24_MAGIC_LEGACY) {
        /* The old tail held two calibration words, not a reference value. */
        result = CAT24_Read(&stored, MEMORY_START_ADDRESS,
                            (uint8_t)offsetof(EEPROM_Data_t, referanse));
        if (result != CAT24_OK)
            return result;
        settings.mode = stored.mode;
        settings.Kp = stored.Kp;
        settings.Ki = stored.Ki;
        settings.Kd = stored.Kd;
        /* Keep the new format's default reference and magic. */
    }

    return CAT24_Write(&settings, MEMORY_START_ADDRESS, sizeof(settings));
}

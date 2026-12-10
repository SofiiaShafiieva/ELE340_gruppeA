#include "CAT24.h"
#include "ModbusRTU.h"
#include <stddef.h>
#include <string.h>
#include <cmsis_lib/stm32f30x_i2c.h>
#include <cmsis_lib/stm32f30x_gpio.h>
#include <cmsis_lib/stm32f30x_rcc.h>

#define CAT24_TIMING     0x00902025U
#define CAT24_WAIT_LIMIT 100000U
#define CAT24_SIZE       4096U
#define CAT24_PAGE_SIZE  32U
#define CAT24_PINS       (GPIO_Pin_8 | GPIO_Pin_9)
#define SENSOR_PINS     (GPIO_Pin_6 | GPIO_Pin_7)

#define CAT24_CLEAR_FLAGS (I2C_ICR_STOPCF | I2C_ICR_NACKCF | \
                          I2C_ICR_BERRCF | I2C_ICR_ARLOCF | I2C_ICR_OVRCF)

EEPROM_Data_t settings;

static uint32_t sensor_timing;

static void CAT24_Pause(void)
{
    for (volatile uint32_t i = 0; i < 1024U; i++) {
        __NOP();
    }
}

static int CAT24_WaitIdle(void)
{
    for (uint32_t i = 0; i < CAT24_WAIT_LIMIT; i++) {
        if (!(I2C1->ISR & I2C_ISR_BUSY)) return CAT24_OK;
    }

    return CAT24_ERR_TIMEOUT;
}

// Wait for the next step of the transfer.
static int CAT24_Wait(uint32_t flag)
{
    for (uint32_t i = 0; i < CAT24_WAIT_LIMIT; i++) {
        uint32_t status = I2C1->ISR;

        if (status & I2C_ISR_NACKF) return CAT24_ERR_NACK;
        if (status & (I2C_ISR_BERR | I2C_ISR_ARLO | I2C_ISR_OVR))
            return CAT24_ERR_BUS;

        if (status & flag) return CAT24_OK;
        if (status & I2C_ISR_STOPF) return CAT24_ERR_BUS;
    }

    return CAT24_ERR_TIMEOUT;
}

// I2C1 uses PB8/PB9 for EEPROM and PB6/PB7 for the accelerometer.
static void CAT24_SetPins(uint8_t eeprom)
{
    GPIO_InitTypeDef gpio;

    gpio.GPIO_Pin = CAT24_PINS | SENSOR_PINS;
    gpio.GPIO_Mode = GPIO_Mode_IN;
    gpio.GPIO_OType = GPIO_OType_OD;
    gpio.GPIO_PuPd = GPIO_PuPd_NOPULL;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &gpio);

    if (eeprom) {
        GPIO_PinAFConfig(GPIOB, GPIO_PinSource8, GPIO_AF_4);
        GPIO_PinAFConfig(GPIOB, GPIO_PinSource9, GPIO_AF_4);
        gpio.GPIO_Pin = CAT24_PINS;
    } else {
        GPIO_PinAFConfig(GPIOB, GPIO_PinSource6, GPIO_AF_4);
        GPIO_PinAFConfig(GPIOB, GPIO_PinSource7, GPIO_AF_4);
        gpio.GPIO_Pin = SENSOR_PINS;
    }

    gpio.GPIO_Mode = GPIO_Mode_AF;
    GPIO_Init(GPIOB, &gpio);
}

// Give I2C1 back to the accelerometer, even if the transfer failed.
static int CAT24_Finish(int result)
{
    if ((I2C1->CR1 & I2C_CR1_PE) && (I2C1->ISR & I2C_ISR_BUSY)) {
        // Send STOP only if we still own the bus.
        if (!(I2C1->ISR & I2C_ISR_ARLO))
            I2C1->CR2 |= I2C_CR2_STOP;

        int idle = CAT24_WaitIdle();
        if (result == CAT24_OK) result = idle;
    }

    I2C_Cmd(I2C1, DISABLE);
    CAT24_Pause();

    I2C1->CR2 = 0;
    I2C1->ICR = CAT24_CLEAR_FLAGS;
    CAT24_SetPins(0);
    I2C1->TIMINGR = sensor_timing;

    CAT24_Pause();
    I2C_Cmd(I2C1, ENABLE);
    CAT24_Pause();

    return result;
}

static int CAT24_SelectBus(void)
{
    int result = CAT24_WaitIdle();
    if (result != CAT24_OK) return result;
    if (!(I2C1->CR1 & I2C_CR1_PE)) return CAT24_ERR_BUS;

    sensor_timing = I2C1->TIMINGR;
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_GPIOB, ENABLE);
    I2C_Cmd(I2C1, DISABLE);
    CAT24_Pause();

    CAT24_SetPins(1);
    I2C1->CR2 = 0;
    I2C1->TIMINGR = CAT24_TIMING;
    I2C1->ICR = CAT24_CLEAR_FLAGS;

    // Give the pull-ups time to bring SDA and SCL high.
    CAT24_Pause();
    if ((GPIOB->IDR & CAT24_PINS) != CAT24_PINS)
        return CAT24_Finish(CAT24_ERR_LINES);

    I2C_Cmd(I2C1, ENABLE);
    CAT24_Pause();

    result = CAT24_WaitIdle();
    if (result != CAT24_OK) return CAT24_Finish(result);

    return CAT24_OK;
}

static void CAT24_Start(uint8_t count, uint32_t flags)
{
    I2C1->CR2 = ((uint32_t)CAT24_ADDRESS << 1)
              | ((uint32_t)count << 16)
              | I2C_CR2_START | flags;
}

static int CAT24_SendByte(uint8_t byte)
{
    int result = CAT24_Wait(I2C_ISR_TXIS);
    if (result == CAT24_OK) I2C1->TXDR = byte;

    return result;
}

// Send the high byte of the memory address first.
static int CAT24_SendAddress(uint16_t addr)
{
    int result = CAT24_SendByte((uint8_t)(addr >> 8));
    if (result != CAT24_OK) return result;

    return CAT24_SendByte((uint8_t)addr);
}

int CAT24_Write(EEPROM_Data_t *data, uint16_t addr, uint8_t data_len)
{
    const uint8_t *bytes = (const uint8_t *)data;

    // A write must fit within one EEPROM page.
    if (data == NULL || data_len == 0 || data_len > sizeof(*data) ||
        (uint32_t)addr + data_len > CAT24_SIZE ||
        (addr % CAT24_PAGE_SIZE) + data_len > CAT24_PAGE_SIZE)
        return CAT24_ERR_ARGUMENT;

    int result = CAT24_SelectBus();
    if (result != CAT24_OK) return result;

    CAT24_Start(data_len + 2U, I2C_CR2_AUTOEND);
    result = CAT24_SendAddress(addr);

    for (uint8_t i = 0; result == CAT24_OK && i < data_len; i++) {
        result = CAT24_SendByte(bytes[i]);
    }

    if (result == CAT24_OK) result = CAT24_Wait(I2C_ISR_STOPF);
    return CAT24_Finish(result);
}

int CAT24_Read(EEPROM_Data_t *data, uint16_t addr, uint8_t data_len)
{
    uint8_t buffer[sizeof(EEPROM_Data_t)];

    if (data == NULL || data_len == 0 || data_len > sizeof(*data) ||
        (uint32_t)addr + data_len > CAT24_SIZE)
        return CAT24_ERR_ARGUMENT;

    int result = CAT24_SelectBus();
    if (result != CAT24_OK) return result;

    // Send the address without STOP, then use a repeated START to read.
    CAT24_Start(2U, 0);
    result = CAT24_SendAddress(addr);
    if (result == CAT24_OK) result = CAT24_Wait(I2C_ISR_TC);
    if (result != CAT24_OK) return CAT24_Finish(result);

    CAT24_Start(data_len, I2C_CR2_RD_WRN | I2C_CR2_AUTOEND);
    for (uint8_t i = 0; i < data_len; i++) {
        result = CAT24_Wait(I2C_ISR_RXNE);
        if (result != CAT24_OK) return CAT24_Finish(result);

        buffer[i] = (uint8_t)I2C1->RXDR;
    }

    result = CAT24_Finish(CAT24_Wait(I2C_ISR_STOPF));

    // Copy the data only after a complete read.
    if (result == CAT24_OK) memcpy(data, buffer, data_len);

    return result;
}

void CAT24_SetDefaults(void)
{
    settings.magic = CAT24_MAGIC;
    settings.mode = sensor_node;
    settings.Kp = 1.5f;
    settings.Ki = 0.25f;
    settings.Kd = 0.125f;
    settings.referanse = 200;
}

int CAT24_Init(void)
{
    EEPROM_Data_t stored;

    // Keep usable defaults if the EEPROM read fails.
    CAT24_SetDefaults();
    int result = CAT24_Read(&stored, MEMORY_START_ADDRESS, sizeof(stored.magic));
    if (result != CAT24_OK) return result;

    if (stored.magic == CAT24_MAGIC) {
        result = CAT24_Read(&stored, MEMORY_START_ADDRESS, sizeof(stored));
        if (result == CAT24_OK) settings = stored;
        return result;
    }

    if (stored.magic == CAT24_MAGIC_LEGACY) {
        // Keep the old mode and gains, and use the default reference.
        result = CAT24_Read(&stored, MEMORY_START_ADDRESS,
                           offsetof(EEPROM_Data_t, referanse));
        if (result != CAT24_OK) return result;

        settings.mode = stored.mode;
        settings.Kp = stored.Kp;
        settings.Ki = stored.Ki;
        settings.Kd = stored.Kd;
    }

    return CAT24_Write(&settings, MEMORY_START_ADDRESS, sizeof(settings));
}

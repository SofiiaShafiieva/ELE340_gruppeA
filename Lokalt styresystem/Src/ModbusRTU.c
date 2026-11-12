/*
 * ModbusRTU.c
 *
 *  Created on: Sep 17, 2026
 *      Author: sofiiashafiieva
 */


#include"ModbusRTU.h"
#include"CAT24.h"

// Some functions and external variables that we need
extern void USART2_skriv(uint8_t ch);
extern void USART3_skriv(uint8_t ch);
uint16_t ADC3_les_reg(void);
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
volatile uint16_t distance_reg=0;

extern volatile uint32_t tick;
uint32_t start_time=0;
extern volatile ModbusRTU_t modbus;
volatile ModbusMode_t modbus_mode=sensor_node;
float Kp_new;
float Ki_new;
float Kd_new;
extern volatile uint16_t active;



// Set flags to zero to allow the next interrupt handler
static void ModbusRTU_ReleaseRxPC(void){
    rx_len_pc = 0;
    expected_len_pc = 0;
    modbus_packet_ready_pc = 0;
}

static void ModbusRTU_ReleaseRxSensor(void){
    rx_len_sensor = 0;
    expected_len_sensor = 0;
    modbus_packet_ready_sensor = 0;
}


void Modbus_init(ModbusRTU_t *modbus,uint16_t slave_id,uint8_t PC_slave_id){
	modbus->slave_id=slave_id;
	modbus->PC_slave_id=PC_slave_id;
	modbus->holding_registers[MB_REG_ACTIVE]=0;
	// Just writing values to an array/list
	modbus->holding_registers[MB_REG_SLAVE_ID]=10;
	modbus->holding_registers[MB_REG_CRC_VERSION]=16;

	modbus->holding_registers[MB_REG_MODE]=settings.mode;
	modbus->holding_registers[MB_REG_KP]=settings.Kp;
	modbus->holding_registers[MB_REG_KI]=settings.Ki;
	modbus->holding_registers[MB_REG_KD]=settings.Kd;

}

// If need to write int32 or uint32 to registers, reminder: 1 register is 16 bits, so need
// to write the value into 2 registers
void WriteUint32ToRegisters(ModbusRTU_t *modbus,uint32_t value,uint16_t mb_register){
	modbus->holding_registers[mb_register]=(uint16_t)(value>>16);
	modbus->holding_registers[mb_register+1]=(uint16_t)(value&0xFFFF);
}

// TODO: alternative functions: WriteFloatToRegister, ReadInt32FromRegisters, ReadFloatFromRegisters
// Float is 32 bits



// CRC computation needs to check bitwise failures during transmission
// Standard part of ModbusRTU protocol (CRC16)
// Standard algorithm, comes first if you google CRC check Modbus
// TODO: can be interesting to use the CRC module from STM32F3, this MCU has a special dedicated CRC module
uint16_t GetCRC16(uint8_t *buffer,uint8_t len){
	uint16_t crc = 0xFFFF;
	unsigned int i = 0;
	uint8_t bit = 0;

	for(i = 0; i < len; i++){
		crc ^= buffer[i];
		for(bit = 0; bit < 8; bit++){
			if(crc & 0x0001){
				crc >>= 1;
				crc ^= 0xA001;
			}
			else{
				crc >>= 1;
			}
		}
	}
	return crc;
}
// Idea just take part of the message without CRC, compute CRC by yourself, and check if it’s the same
uint8_t ModbusRTU_CheckCRC(uint8_t *buffer,uint16_t len){
	if(len<4) return 0;

	uint16_t crc_received;
	uint16_t crc_calculated;

	crc_received=buffer[len-2]|(buffer[len-1]<<8);
	crc_calculated=GetCRC16(buffer,len-2);

	if(crc_received==crc_calculated){
		return 1;
	}

	return 0;
}

void ModbusRTU_MasterSend(uint8_t *tx_buf,uint8_t len){
	for(uint8_t i=0;i<len;i++){
		USART3_skriv(tx_buf[i]);
	}
}

void ModbusRTU_SlavePCSend(uint8_t *tx_buf,uint8_t len){
	for(uint8_t i=0;i<len;i++){
		USART2_skriv(tx_buf[i]);
	}
}

void ModbusRTU_SlaveSendMotor(uint8_t *tx_buf,uint8_t len){
	for(uint8_t i=0;i<len;i++){
		USART3_skriv(tx_buf[i]);
	}
}


// To log sensor data or other data to another node,
// OBS: registers have to be placed in order without any skips,
// or should call the function a few times with different base addresses

void ModbusRTU_WriteMultipleRegisters(ModbusRTU_t *modbus,uint16_t *registers,uint16_t start_address,uint8_t quantity){
	uint8_t tx_buf[256];
	// Filling tx_buffer which is going to be sent

	tx_buf[0]=modbus->slave_id;//slave_id
	tx_buf[1]=write_multiple_holding_registers;//function

	// Address of registers is uint16
	// 1 cell in tx_buf is 8 bits, need to use 2 cells then
	tx_buf[2]=start_address>>8;
	tx_buf[3]=start_address&0xFF;

	// How many registers are going to be written
	tx_buf[4]=quantity>>8;
	tx_buf[5]=quantity&0xFF;
	tx_buf[6]=quantity*2;

	// Filling buffer with registers which we want to send
	for(uint16_t i=0;i<quantity;i++){
		tx_buf[7+i*2]=registers[i]>>8;
		tx_buf[8+i*2]=registers[i]&0xFF;
	}
	// Computing length for CRC check
	uint8_t tx_len=7+quantity*2;
	uint16_t crc=GetCRC16(tx_buf,tx_len);

	// Adding CRC to the end of the frame
	tx_buf[tx_len]=crc&0xFF;
	tx_buf[tx_len+1]=crc>>8;

	ModbusRTU_MasterSend(tx_buf,tx_len+2);
}


// Logger for sensor node
void ModbusRTU_MasterTask(ModbusRTU_t *modbus){
	if(modbus->holding_registers[MB_REG_MODE]!=sensor_node) return;

	if(tick-start_time<10) return; // Non-blocking 10 ms delay
	start_time=tick;

	uint16_t registers[6];
	// Just an example of data to be sent, now it’s data from gyrosensor,
	// just copying registers from sensor node to motor node
	registers[0]=modbus->holding_registers[MB_REG_X_SENSOR_DATA];
	registers[1]=modbus->holding_registers[MB_REG_X_SENSOR_DATA+1];

	registers[2]=modbus->holding_registers[MB_REG_Y_SENSOR_DATA];
	registers[3]=modbus->holding_registers[MB_REG_Y_SENSOR_DATA+1];

	registers[4]=modbus->holding_registers[MB_REG_Z_SENSOR_DATA];
	registers[5]=modbus->holding_registers[MB_REG_Z_SENSOR_DATA+1];
	distance_reg, modbus->holding_registers[MB_REG_DISTANCE_RAW]=ADC3_les_reg();
	uint16_t start_address=20;
	uint8_t quantity=6;
	ModbusRTU_WriteMultipleRegisters(modbus,registers,start_address,quantity);
	ModbusRTU_WriteMultipleRegisters(modbus,registers,start_address,1);
	ModbusRTU_ReleaseRxSensor();
}


// Task checker for slave PC UART2
void ModbusRTU_Slave_PCTask(ModbusRTU_t *modbus){
	uint8_t tx_buf[256];
	uint16_t registers[6];
	uint16_t start_address;
	uint16_t quantity;
	uint16_t crc;
	uint16_t mode_last=modbus_mode;

	// TODO: make a function to update all regs
	// Updating data only if set to sensor node, if motor node is expecting data from sensor node
	if(modbus->holding_registers[MB_REG_MODE]==sensor_node){
	registers[0]=(uint16_t)(a_xf_k>>16);
	registers[1]=(uint16_t)(a_xf_k&0xFFFF);

	registers[2]=(uint16_t)(a_yf_k>>16);
	registers[3]=(uint16_t)(a_yf_k&0xFFFFb);

	registers[4]=(uint16_t)(a_zf_k>>16);
	registers[5]=(uint16_t)(a_zf_k&0xFFFF);

	modbus->holding_registers[MB_REG_X_SENSOR_DATA]=registers[0];
	modbus->holding_registers[MB_REG_X_SENSOR_DATA+1]=registers[1];

	modbus->holding_registers[MB_REG_Y_SENSOR_DATA]=registers[2];
	modbus->holding_registers[MB_REG_Y_SENSOR_DATA+1]=registers[3];

	modbus->holding_registers[MB_REG_Z_SENSOR_DATA]=registers[4];
	modbus->holding_registers[MB_REG_Z_SENSOR_DATA+1]=registers[5];
	modbus->holding_registers[MB_REG_ACTIVE]=active;

	}

	WriteUint32ToRegisters(modbus,tick,MB_REG_UPTIME);

	//uint16_t len=ModbusRTU_SlaveReceive(rx_buf_pc);
	if(!modbus_packet_ready_pc) return;
	if(rx_buf_pc[0]!=modbus->PC_slave_id) {
		ModbusRTU_ReleaseRxPC();
		return;
	}
	if(!ModbusRTU_CheckCRC(rx_buf_pc,rx_len_pc)){
		// TODO: slave_pack_lost counter
		ModbusRTU_ReleaseRxPC();// TODO: instead can check if data was sent correctly,
							    // according to ModbusRTU protocol, slave should respond with
		                        // the same start of the buffer
		return;
	}


	uint8_t function=rx_buf_pc[1];
	switch(function){ // Checking function, making standard responses for different functions
	case read_holding_registers:
			start_address=(rx_buf_pc[2]<<8)|rx_buf_pc[3];
			quantity=(rx_buf_pc[4]<<8)|rx_buf_pc[5];
			tx_buf[0]=modbus->PC_slave_id;
			tx_buf[1]=function;
			tx_buf[2]=quantity*2;
			// Filling registers which were requested to be read into tx buffer
			for(uint16_t i=0;i<quantity;i++){
				tx_buf[3+i*2]=modbus->holding_registers[start_address+i]>>8;
				tx_buf[4+i*2]=modbus->holding_registers[start_address+i]&0xFF;
			}
			uint8_t tx_len=3+quantity*2;
			crc=GetCRC16(tx_buf,tx_len);
			tx_buf[tx_len]=crc&0xFF;
			tx_buf[tx_len+1]=crc>>8;
			ModbusRTU_SlavePCSend(tx_buf,tx_len+2);
			break;

	case write_single_holding_register:
		// Modbus expects that the response will repeat the first 6 bytes of the request
			start_address=(rx_buf_pc[2]<<8)|rx_buf_pc[3];
			uint16_t value=(rx_buf_pc[4]<<8)|rx_buf_pc[5];
			// Writing value to the requested register
			modbus->holding_registers[start_address]=value;
			tx_buf[0]=modbus->PC_slave_id;
			tx_buf[1]=function;
			tx_buf[2]=rx_buf_pc[2];
			tx_buf[3]=rx_buf_pc[3];
			tx_buf[4]=rx_buf_pc[4];
			tx_buf[5]=rx_buf_pc[5];
			crc=GetCRC16(tx_buf,6);
			tx_buf[6]=crc&0xFF;
			tx_buf[7]=crc>>8;
			ModbusRTU_SlavePCSend(tx_buf,8);
		break;

	case write_multiple_holding_registers:
			start_address=(rx_buf_pc[2]<<8)|rx_buf_pc[3]; //getting 16bits value
			quantity=(rx_buf_pc[4]<<8)|rx_buf_pc[5]; //same
			tx_buf[0]=modbus->PC_slave_id;
			tx_buf[1]=function;
			tx_buf[2]=rx_buf_pc[2];
			tx_buf[3]=rx_buf_pc[3];
			tx_buf[4]=rx_buf_pc[4];
			tx_buf[5]=rx_buf_pc[5];
			crc=GetCRC16(tx_buf,6);
			tx_buf[6]=crc&0xFF;
			tx_buf[7]=crc>>8;
			ModbusRTU_SlavePCSend(tx_buf,8);
			// Writing values to the requested registers
			for(uint16_t i = 0; i < quantity; i++){
				modbus->holding_registers[start_address + i] =((uint16_t)rx_buf_pc[7 + i * 2] << 8)|rx_buf_pc[8 + i * 2];
			 }
		break;
	}
	modbus_mode=modbus->holding_registers[MB_REG_MODE];
	Ki_new=modbus->holding_registers[MB_REG_KI];
	Kp_new=modbus->holding_registers[MB_REG_KP];
	Kd_new=modbus->holding_registers[MB_REG_KD];
	if(modbus->holding_registers[MB_REG_ACTIVE]!=active){
		active=modbus->holding_registers[MB_REG_ACTIVE];
	}

	if((mode_last!=modbus_mode)||
					(Ki_new!=settings.Ki)||
					(Kp_new!=settings.Kp)||
					(Kd_new!=settings.Kd)){

				settings.mode=modbus_mode;
				settings.Kp=Kp_new;
				settings.Kd=Kd_new;
				settings.Ki=Ki_new;

			CAT24_Write(
				       &settings,
				       MEMORY_START_ADDRESS,
				       sizeof(settings));
			}


	ModbusRTU_ReleaseRxPC();
}


void ModbusRTUSlaveMotorTask(ModbusRTU_t *modbus){
	if(!modbus->holding_registers[MB_REG_MODE]== motor_node) return;
	WriteUint32ToRegisters(modbus,tick,MB_REG_UPTIME);

	uint8_t tx_buf[256];
	uint16_t registers[6];
	uint16_t start_address;
	uint16_t quantity;
	uint16_t crc;
	//uint16_t len=ModbusRTU_SlaveReceive(rx_buf_pc);
	if(!modbus_packet_ready_sensor) return;
	if(rx_buf_sensor[0]!=modbus->slave_id) {
		ModbusRTU_ReleaseRxSensor();
		return;
	}
	if(!ModbusRTU_CheckCRC(rx_buf_sensor,rx_len_sensor)){
		//slave_pack_lost counter todo
		ModbusRTU_ReleaseRxSensor();
		return;
	}

	uint8_t function=rx_buf_sensor[1];
	switch(function){
	case read_holding_registers:
			start_address=(rx_buf_sensor[2]<<8)|rx_buf_sensor[3];
			quantity=(rx_buf_sensor[4]<<8)|rx_buf_sensor[5];
			tx_buf[0]=modbus->slave_id;
			tx_buf[1]=function;
			tx_buf[2]=quantity*2;
			for(uint16_t i=0;i<quantity;i++){
				tx_buf[3+i*2]=modbus->holding_registers[start_address+i]>>8;
				tx_buf[4+i*2]=modbus->holding_registers[start_address+i]&0xFF;
			}
			uint8_t tx_len=3+quantity*2;
			crc=GetCRC16(tx_buf,tx_len);
			tx_buf[tx_len]=crc&0xFF;
			tx_buf[tx_len+1]=crc>>8;
			ModbusRTU_SlaveSendMotor(tx_buf,tx_len+2);
			break;

	case write_single_holding_register:
			start_address=(rx_buf_sensor[2]<<8)|rx_buf_sensor[3];
			uint16_t value=(rx_buf_sensor[4]<<8)|rx_buf_sensor[5];
			modbus->holding_registers[start_address]=value;
			tx_buf[0]=modbus->PC_slave_id;
			tx_buf[1]=function;
			tx_buf[2]=rx_buf_pc[2];
			tx_buf[3]=rx_buf_pc[3];
			tx_buf[4]=rx_buf_pc[4];
			tx_buf[5]=rx_buf_pc[5];
			crc=GetCRC16(tx_buf,6);
			tx_buf[6]=crc&0xFF;
			tx_buf[7]=crc>>8;
			ModbusRTU_SlaveSendMotor(tx_buf,8);
		break;

	case write_multiple_holding_registers:
			start_address=(rx_buf_sensor[2]<<8)|rx_buf_sensor[3];
			quantity=(rx_buf_sensor[4]<<8)|rx_buf_sensor[5];
			tx_buf[0]=modbus->PC_slave_id;
			tx_buf[1]=function;
			tx_buf[2]=rx_buf_pc[2];
			tx_buf[3]=rx_buf_pc[3];
			tx_buf[4]=rx_buf_pc[4];
			tx_buf[5]=rx_buf_pc[5];
			crc=GetCRC16(tx_buf,6);
			tx_buf[6]=crc&0xFF;
			tx_buf[7]=crc>>8;
			ModbusRTU_SlaveSendMotor(tx_buf,8);
			for(uint16_t i = 0; i < quantity; i++){
				modbus->holding_registers[start_address + i] =((uint16_t)rx_buf_sensor[7 + i * 2] << 8)|rx_buf_sensor[8 + i * 2];
			 }
		break;
	}
	ModbusRTU_ReleaseRxSensor();
}



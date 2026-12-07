/*
 * regulerings_metodar.c
 *
 *  Created on: 24. nov. 2026
 *      Author: tobiasgysland
 */


#include <stdint.h>
#include <stddef.h>
#include"ModbusRTU.h"

#include <extern_dekl_globale_variablar.h>

#define IMAX  200
#define IMIN  -200
#define SAMPLINGS_FREKVENS 100
#define U_MAX  250000   //Begrensing på rs-422 500kbps -> 250kHz -> 250000*1*10^(-4) = 25 cm/s
int32_t RyddetPIDRegulator(int32_t avvik_mm);

typedef struct{
	uint16_t adc;
	float mm;
} KalibreringsPunkt;


static const KalibreringsPunkt KalibreringsPunktar[] = {
		  {  200, 1200.0f },
		  {  214, 1150.0f },
		  {  235, 1100.0f },
		  {  290, 1050.0f },
		  {  311, 1000.0f },
		  {  360,  950.0f },
		  {  390,  900.0f },
		  {  460,  850.0f },
		  {  510,  800.0f },
		  {  570,  750.0f },
		  {  650,  700.0f },
		  {  710,  650.0f },
		  {  813,  600.0f },
		  {  870,  580.0f },
		  {  918,  560.0f },
		  {  975,  540.0f },
		  { 1025,  520.0f },
		  { 1107,  500.0f },
		  { 1165,  480.0f },
		  { 1240,  460.0f },
		  { 1320,  440.0f },
		  { 1400,  420.0f },
		  { 1500,  400.0f },
		  { 1590,  380.0f },
		  { 1713,  360.0f },
		  { 1815,  340.0f },
		  { 1950,  320.0f },
		  { 2100,  300.0f },
		  { 2270,  280.0f },
		  { 2440,  260.0f },
		  { 2630,  240.0f },
		  { 2800,  220.0f },
		  { 2917,  200.0f }
};

#define TABLE_SIZE (sizeof(KalibreringsPunktar) / sizeof(KalibreringsPunktar[0]))


void Oppdater_Regulerings_Parametre(ModbusRTU_t *modbus){
	KP_1=ReadFloatFromRegisters(modbus, MB_REG_KP);
	KI_1=ReadFloatFromRegisters(modbus, MB_REG_KI);
	KD_1=ReadFloatFromRegisters(modbus, MB_REG_KD);

}

void Oppdater_Paadrag_modbus(ModbusRTU_t *modbus,int32_t Paadrag){
	modbus->holding_registers[MB_REG_MOTOR_CONTROL_SIGNAL]=Paadrag;
}

float adc_to_mm(uint16_t adc_verdi){
	if(adc_verdi <= KalibreringsPunktar[0].adc){
		return KalibreringsPunktar[0].mm;
	}

	if(adc_verdi >= KalibreringsPunktar[TABLE_SIZE-1].adc){
		return KalibreringsPunktar[TABLE_SIZE-1].mm;
	}

	for(size_t i = 0; i < TABLE_SIZE-1; i++){
		if(adc_verdi <= KalibreringsPunktar[i+1].adc){
			float x1 = (float)KalibreringsPunktar[i].adc;
			float y1 = KalibreringsPunktar[i].mm;
			float x2 = (float)KalibreringsPunktar[i+1].adc;
			float y2 = KalibreringsPunktar[i+1].mm;

			return y1 + ((float)adc_verdi - x1) * (y2-y1)/(x2-x1);
		}
	}

	return KalibreringsPunktar[TABLE_SIZE-1].mm;
}



int32_t PID_regulator(int32_t avvikMM){
	static int32_t avvik_foeregaaande = 0;
	static int32_t sensorMaaling_filtrert = 0;
	static int32_t sensorMaaling_filtrert_foeregaaande = 0;
	static float alfa1 = 0.941f; // denne bør kanskje endres for å få en annen knekkfrekvens?
	static int32_t sensorMaaling_foeregaaande = 0;

	// P ledd
	// KP er i HZ/mm fordi avviket i mm skal gi Hz derfor må enheten være det
	U_P = KP_1 * avvikMM;

	// I ledd
	U_I_IntegralProsent = U_I_foeregaaande + (avvikMM+avvik_foeregaaande)/2;
	U_I_Integral = U_I_IntegralProsent;
	if (U_I_Integral > IMAX){
		U_I_Integral = IMAX;
	} else if (U_I_Integral < IMIN){
		U_I_Integral = IMIN;
	}else if(avvikMM == 0){
		U_I_Integral = 0;
	}

	U_I_foeregaaande = U_I_Integral;
	U_I = (KI_1 * U_I_Integral)/SAMPLINGS_FREKVENS;

	// D ledd
	sensorMaaling_filtrert = alfa1 * sensorMaaling_filtrert_foeregaaande + (1-alfa1)*sensorMaaling;
	U_D = -KD_1*(sensorMaaling - sensorMaaling_foeregaaande) /SAMPLINGS_FREKVENS;
	// - pga bruker målesignalet direkte
	sensorMaaling_filtrert_foeregaaande = sensorMaaling_filtrert;



	// Samlet paadrag
	int32_t Paadrag = U_P + U_I + U_D;
	/*if(Paadrag<5000){
		Paadrag = 5000;
	}
	else if(Paadrag>250000){
		Paadrag = 250000;
	}*/

	return ((int32_t)Paadrag);


}
int32_t RyddetPIDRegulator(int32_t avvik_mm){
	static int32_t	avvik_forrige	=	0;
	static float 	y_filt_forrige 	= 	0.0f;
	static float	integral		= 	0.0f;

	const float 	alfa			= 0.941f;
	const float		Ts				= 1.0f/SAMPLINGS_FREKVENS;


	// P Hz/mm * mm = Hz
	U_P = KP_1 * avvik_mm;

	// Integralutregning
	if (integral*avvik_mm < 0){ //avviket har motsatt fortegn relativt til avviket
		integral = 0;
	}
	integral += 0.5f*(avvik_mm + avvik_forrige);
	// Anti windup
	if (integral > IMAX) integral = IMAX;
	else if (integral < IMIN) integral = IMIN;

	avvik_forrige = avvik_mm;

	// I
	U_I = (int32_t)(KI_1 * integral * Ts); // Ki = Kp/Ti

	// Filtrert maaling
	float y_filt = alfa * y_filt_forrige + (1.0f - alfa) * (float)sensorMaaling;


	// D
	U_D = (int32_t)(-KD_1 * (y_filt - y_filt_forrige) / Ts);

	y_filt_forrige = y_filt;

	int32_t paadrag = U_P + U_I + U_D;

	// paadragsbegrensing
	if (paadrag >  U_MAX) paadrag =  U_MAX;
	else if (paadrag < -U_MAX) paadrag = -U_MAX;

	return (int32_t)paadrag;
}









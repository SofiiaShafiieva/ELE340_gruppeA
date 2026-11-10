/*
 * ADC_metodar.c
 *
 *  Created on: 5. nov. 2026
 *      Author: tobiasgysland
 */


//---------------------------------------
// Inklusjonar og definisjonar
//---------------------------------------

#include <cmsis_boot/stm32f30x.h>
#include <cmsis_lib/stm32f30x_gpio.h>
#include <cmsis_lib/stm32f30x_rcc.h>
#include <cmsis_lib/stm32f30x_tim.h>

#include <extern_dekl_globale_variablar.h>

//---------------------------------------
// Funksjonsprototypar
//---------------------------------------
void ADC3_oppstart_reg(void); // registerbasert
void ADC3_aktiver_reg(void);
void ADC3_deaktiver_reg(void);

uint16_t ADC3_les_reg(void);
//---------------------------------------
// Funksjonsdeklarasjonar
//---------------------------------------


void ADC3_oppstart_reg(void){
	// PB1 (In1)
	// 12 bit

    // Slepp til klokka paa ADC3 og GPIOB
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_ADC34, ENABLE); //
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_GPIOB, ENABLE);


    // Sett opp GPIO PB1 som analog inngang
	GPIO_InitTypeDef GPIO_InitStructure_ADC3;

	GPIO_InitStructure_ADC3.GPIO_Pin = GPIO_Pin_1; // GPIO pinne 1
	GPIO_InitStructure_ADC3.GPIO_Mode = GPIO_Mode_AN; // Analog in/out mode
	//GPIO_InitStructure_ADC3.GPIO_Speed = GPIO_Speed_Level_1; // "Fast speed", ikke relevant
															 // i analog mode
	GPIO_InitStructure_ADC3.GPIO_PuPd = GPIO_PuPd_NOPULL;

	GPIO_Init(GPIOB, &GPIO_InitStructure_ADC3);

	//ADC 3 og 4 deler CCR
	//Bit 17:16 = 01 - klokke = HCLK/1 =72MHz
	//Bit 4:0 = 0000 - independent mode
	ADC3_4->CCR = 0x00010000;
	//ADC3_4->CCR

	//Singe ended inngang for kanal 1, ADC3_DIFSEL bit 1 = 0
	ADC3->DIFSEL &= ~(0x02);


	// Starter ADC3 sin interne spennings reg.
	// ADVREGEN 1:0 er bit 29:28
	// Skal først settes til 00 som mellomsteg før
	//endring til 01 (enable) eller 10 (disable)
	ADC3->CR &= ~(0x30000000); // ADVREGEN = 00
	ADC3->CR |= 0x10000000; // ADVREGEN = 01


	// Må vente minst 10 us før kalibrering
	for(volatile uint32_t i = 0; i<10000;i++){ //volatile for å ikke
		//optimalisere bort løkka
		;
	}

	// ADCALDIF (bit 30) = 0 : kalibrerer i single-ended input mode
	// ADCAL (bit 31) = 1 : starter kalibreringen

	ADC3->CR &= ~(0x40000000);
	ADC3->CR |= (0x80000000);

	// ADCAL blir 0 når kalibrering er ferdig
	while(ADC3->CR & (0x80000000)){
		;
	}

	// Kort pause etter kalibrering
	for(volatile uint32_t i = 0; i < 100; i++){
	    ;
	}


	//Aktiverer ADC-en. Skriver først 1 til ADRDY (ISR bit 0) for å
	// resetter flagget som indikerer at ADC-en er klar.
	ADC3->ISR = 0x01;

	//Setter ADEN (bit 0 = 1 : enable)
	ADC3->CR |= 0x01;

	// Vent til ARDY "klar flagget" er 1
	while(!(ADC3->ISR & 0x01)){
		;
	}


	// SMP1 er samplingstid, bit 5:3 av SMPR1
	// 101 tilsvarer 61.5 ADC-klokkesykluser
	// (+ 12.5 standard)
	ADC3->SMPR1 = 0x0028;

	// Velger kanal og antall konverteringer , SQR1 registeret
	// L[3:0] = 0000 tilsvarer en konvertering
	// SQ1[4:0] er bit 10:6, og verdien 00001: kanal 1 (PB1).
	ADC3->SQR1 = 0x0040;

	// Ellers standardverdier

	// ADC3->CFGR = 0x00000000;
	// Gir 12 bit, single conversion og software trigger

	//ADC3_IER = 0x00000000;
	// Ettersom vi heller bruker systick/flagg.

}





uint16_t ADC3_les_reg(void){
	// starter "Regular Conversion"
	// setter ADSTART (bit 2 i ADC3_CR
	ADC3->CR |= 0x04;

	// Venter til "end of conversion", EOC (bit 2 i ISR)
	while(!(ADC3->ISR & 0x04)){
		;
	}
	// Etter konversjonen er dataen i DATA REGISTER, DR, bit 15:0
	// egentlig bare 12 bit for oss
	// lesing av ADC_DR resetter EOC
	//adc3_verdiTEST = ADC3->DR & 0xFFFF;

	return ((uint16_t)(ADC3->DR & 0xFFFF));

}




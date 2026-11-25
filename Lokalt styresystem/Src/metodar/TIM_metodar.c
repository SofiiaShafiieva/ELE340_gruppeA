//
// Fil: TIM_metodar.c
// m.t.311013
//---------------------------------------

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
void TIM_oppstart(void);
void PWM_sett_vidde_TIM2_CH2(uint32_t vidde);


void TIM4_oppstart_reg(void);
void TIM4_aktiver_reg(void);
void TIM4_deaktiver_reg(void);
void TIM3_Oppstart_reg(void);
void TIM3_EndreFrekvens_reg(uint32_t reguleringsparameter);
//---------------------------------------
// Funksjonsdeklarasjonar
//---------------------------------------

void TIM_oppstart(void) {
//
// TIM2 CH2 er satt opp som en PWM utgang på pinne PA1.

 //Deklarasjon av initialiseringsstrukturane.
   TIM_TimeBaseInitTypeDef  TIM_TimeBaseStructure;
   TIM_OCInitTypeDef        TIM_OCInitStructure;

// Oppsett av TIM2 CH2 som PWM-utgang

 //Slepp f�rst til klokka paa TIM2.
   RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);


   /* Time base configuration */
   TIM_TimeBaseStructure.TIM_Period = PWM_periode; //
   TIM_TimeBaseStructure.TIM_Prescaler = PWM_preskalering; // 0
   TIM_TimeBaseStructure.TIM_ClockDivision = 0;
   TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;

   TIM_TimeBaseInit(TIM2, &TIM_TimeBaseStructure);

   /* PWM1 Mode configuration: Channel2 */
   TIM_OCInitStructure.TIM_OCMode = TIM_OCMode_PWM1;
   TIM_OCInitStructure.TIM_OutputState = TIM_OutputState_Enable;
   TIM_OCInitStructure.TIM_Pulse = PWM_vidde;
   TIM_OCInitStructure.TIM_OCPolarity = TIM_OCPolarity_High;

   TIM_OC2Init(TIM2, &TIM_OCInitStructure);

//   TIM_OC2PreloadConfig(TIM2, TIM_OCPreload_Enable);



//Så oppsett av GPIO-pinnen PA1 som blir brukt av TIM2-modulen
//------------------------------------------
//Deklarasjon av initialiseringsstrukturen.
	GPIO_InitTypeDef GPIO_InitStructure_TIM2;

  //Slepp til klokka paa GPIO-portA.
	RCC_AHBPeriphClockCmd(RCC_AHBPeriph_GPIOA, ENABLE); // | RCC_AHBPeriph_AFIO

  //Konfigurer PA1.
	GPIO_InitStructure_TIM2.GPIO_Pin = GPIO_Pin_1;
	GPIO_InitStructure_TIM2.GPIO_Mode = GPIO_Mode_AF;
	GPIO_InitStructure_TIM2.GPIO_Speed = GPIO_Speed_Level_1;
	GPIO_InitStructure_TIM2.GPIO_PuPd  = GPIO_PuPd_NOPULL;

  //Initialiser, dvs. last ned konfigurasjonen i modulen
	GPIO_Init(GPIOA, &GPIO_InitStructure_TIM2);

  //Knytt TIM2-pinnane til AF */
	GPIO_PinAFConfig(GPIOA, GPIO_PinSource1, GPIO_AF_1);



// Aktiver til slutt TIM2

    TIM_Cmd(TIM2, ENABLE);

// Aktiverer TIM4
    TIM4_oppstart_reg();

//Aktiverer TIM3
    TIM3_Oppstart_reg();

}


//
void PWM_sett_vidde_TIM2_CH2(uint32_t vidde)  {

    TIM_OCInitTypeDef        TIM_OCInitStructure;

    /* PWM1 Mode configuration: Channel2 */
    TIM_OCInitStructure.TIM_OCMode = TIM_OCMode_PWM1;
    TIM_OCInitStructure.TIM_OutputState = TIM_OutputState_Enable;
    TIM_OCInitStructure.TIM_Pulse = vidde;
    TIM_OCInitStructure.TIM_OCPolarity = TIM_OCPolarity_High;

    TIM_OC2Init(TIM2, &TIM_OCInitStructure);

    TIM_OC2PreloadConfig(TIM2, TIM_OCPreload_Enable);

    /* TIM2 enable counter */
    TIM_Cmd(TIM2, ENABLE);
}


void TIM4_oppstart_reg(void) {

    //Slepp først til klokka paa TIM4.
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM4, ENABLE);


    // Setter hvilken modus TIM4 skal være i ved å bruke capture compare mode register 1 (CCMR1)
    // Bit 6:4 skal være 110 (for PWM mode 1, up-count).
    // Bit 3 settes til 1 (for at Capture compare verdi 1 bare oppdateres ved start av ny periode)
    TIM4->CCMR1 = 0x68;				// = 0b01101000

    // Setter hvilken capture compare kanal som skal være aktiv.
    // Vi vil sammenligne telleren med capture compare verdi nr. 1 og at kanal 1 skal være output
    TIM4->CCER = 0x01;

    // Setter prescaler for klokke, grunnklokken på 72 MHz deles på dette tallet. Timerens
    // klokkefrekvens blir da resultatet av denne delingen. f_TIM4 = f / (PSC + 1)
    TIM4->PSC = 0x47; 				// = 71, 71+1 = 72. Dette gir f_TIM4 = 1MHz og T_TIM4 = 1us.

    // Setter auto-reload, aka. hvor langt skal vi telle
    TIM4->ARR = 0xF9;				// = 249. Teller til 249+1=250. 250 us, f = 4kHz)

    // Setter capture compare verdi nr. 1 for TIM4. Dette er hvor langt timeren skal telle mens
    // utgangen er høy. (Setter Duty Cycle)
    TIM4->CCR1 = 0x7D;              // = 125            (altså til 125, halvparten D = 50%)

    // Vi kunne på de tre registerne over like gjerne satt inn tallet på 10-talls form.


    // Så oppsett av GPIO-pinnen PD12 som blir brukt av TIM4-modulen
    // Her bruker vi driverfunksjonene (enkelt å bare kopiere og tilpasse koden ovenfra)
    // ------------------------------------------

    // Deklarasjon av initialiseringsstrukturen.
    GPIO_InitTypeDef GPIO_InitStructure_TIM4;

    // Slepp til klokka paa GPIO-portD.
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_GPIOD, ENABLE); // | RCC_AHBPeriph_AFIO

    // Konfigurer PD12.
    GPIO_InitStructure_TIM4.GPIO_Pin = GPIO_Pin_12;
    GPIO_InitStructure_TIM4.GPIO_Mode = GPIO_Mode_AF;
    GPIO_InitStructure_TIM4.GPIO_Speed = GPIO_Speed_Level_1;
    GPIO_InitStructure_TIM4.GPIO_PuPd  = GPIO_PuPd_NOPULL;

    // Initialiser, dvs. last ned konfigurasjonen i modulen
    GPIO_Init(GPIOD, &GPIO_InitStructure_TIM4);

    // Knytt TIM4-pinnane til AF */
    GPIO_PinAFConfig(GPIOD, GPIO_PinSource12, GPIO_AF_2); //.

    // Aktiverer så timeren ved å skrive til Enable bit i CR1 registeret
    TIM4->CR1 |= 0x01;

}

void TIM4_aktiver_reg(void){
        TIM4->CR1 |= 0x01;          // Aktiverer ved å skrive 1 til Enable bit i CR1 registeret.
}

void TIM4_deaktiver_reg(void){
        TIM4->CR1 &= 0xFFFE;          // Detaktiverer ved å slette Enable bittet i CR1 registeret
}

void TIM3_Oppstart_reg(void) {
	//Slepp først til klokka paa TIM3
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);


	//Setter opp TIM4 Time Base Init Datastruktur
	TIM_TimeBaseInitTypeDef TIM3Oppsett; //Dette er en typedeklarasjon tilsvarende uint16_t b

	TIM3Oppsett.TIM_Prescaler = 0; //Preskalering for klokke, grunnklokke 72MHz, gir 1µs

	TIM3Oppsett.TIM_CounterMode = TIM_CounterMode_Up; // telleren teller oppover

	TIM3Oppsett.TIM_Period = 72000000; //Placeholder, denne skal endres av PID-regulator

	TIM3Oppsett.TIM_ClockDivision = 0; // Ikke relevant

	//Overførrer instillingene til TIM4
	TIM_TimeBaseInit(TIM3, &TIM3Oppsett);

	//Setter opp TIM3 Output Compare Init Datastruktur
	TIM_OCInitTypeDef TIM3OCOppsett;

	TIM3OCOppsett.TIM_OCMode = TIM_OCMode_PWM1; //Bit 6-4 skal være 110 PWM mode 1

	TIM3OCOppsett.TIM_OutputState = TIM_OutputState_Enable; //Skal være utgang

	TIM3OCOppsett.TIM_Pulse = 62; //Placeholder, skal være 1/2 av TIM3Oppsett.TIM_Period, gir duty cycle

	TIM3OCOppsett.TIM_OCPolarity = TIM_OCPolarity_High; //Polaritet

	//OVerfører disse innstillingene til TIM3 Output Compare kanal 1
	TIM_OC1Init(TIM3, &TIM3OCOppsett);

	// Aktiverer timeren
	TIM_Cmd(TIM3, ENABLE);





}

void TIM3_EndreFrekvens_reg(uint32_t reguleringsparameter){

	uint32_t T; // periode
	// Periodetid = PSC * ARR / 72MHz
	// Periodetid = 1/reguleringsparameter
	// reguleringsparameter * (PSC * ARR) = 72MHz
	// PSC = 72MHz / (reguleringsparameter * ARR)
	// ARR = 72MHz / (reguleringsparameter * PSC)


    // Setter prescaler for klokke, grunnklokken på 72 MHz deles på dette tallet. Timerens
    // klokkefrekvens blir da resultatet av denne delingen. f_TIM4 = f / (PSC + 1)

    TIM3->PSC = 0x0;
	//TIM3->PSC = 71;

    // Setter auto-reload, aka. hvor langt skal vi telle
    if(reguleringsparameter == 0){

    	T = 72000000;
    }
    else{
    T = 72000000 / reguleringsparameter;
    }
    if(T == 0){
    	T = 72;
    }
    TIM3->ARR = T - 1;
    //TIM3->ARR = 249;

    // Setter capture compare verdi nr. 1 for TIM4. Dette er hvor langt timeren skal telle mens
    // utgangen er høy. (Setter Duty Cycle)
    TIM3->CCR1 = T/2; // (D = 50%)
if (reguleringsparameter ==0){
	TIM3->CCR1 = T-1;
}

    TIM3->EGR = TIM_EGR_UG;
    //TIM_Cmd(TIM3, ENABLE);


}















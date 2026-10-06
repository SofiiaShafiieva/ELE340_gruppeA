//
// Fil: UART_metodar.c
// m.t.170913
//---------------------------------------

//---------------------------------------
// Inklusjonar og definisjonar
//---------------------------------------

#include <cmsis_boot/stm32f30x.h>
#include <cmsis_lib/stm32f30x_gpio.h>
#include <cmsis_lib/stm32f30x_rcc.h>
#include <cmsis_lib/stm32f30x_usart.h>

#include <extern_dekl_globale_variablar.h>

//---------------------------------------
// Funksjonsprototypar
//---------------------------------------

//void USART1_oppstart(void);
//void USART1_Put(uint8_t ch);
//uint8_t USART1_Get(void);
//void USART1_skriv(uint8_t ch);
//uint8_t USART1_les(void);
//void USART1_skriv_streng(uint8_t *streng);

void USART2_oppstart(void);
void USART2_Put(uint8_t ch);
uint8_t USART2_Get(void);
void USART2_skriv(uint8_t ch);
uint8_t USART2_les(void);
void USART2_skriv_streng(uint8_t *streng);
void USART2_send_tid8_og_data16(uint8_t tid, int16_t loggeverdi);
void USART2_send_tid8_og_data16x3(uint8_t tid, int16_t loggeverdi1, int16_t loggeverdi2, int16_t loggeverdi3);


// Funksjonsdeklarasjonar for USART1

// USART 1 kan brukes til kommunikasjon med et eventuelt "Bluetooth Click Board"
// som kan settes i MikroBUS4-porten på skjoldkortet. Denne koden er ikke komplett
// og må eventuelt fikses hvis den skal tas i bruk.
//----------------------------------------------------------------------------
//void USART1_oppstart(void)
//{
//
//    USART_InitTypeDef USART1_InitStructure;
//    USART_ClockInitTypeDef  USART1_ClockInitStructure;
//
//
//    //enable bus clocks
//    RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1, ENABLE);
//
//
//    USART_ClockStructInit(&USART1_ClockInitStructure);
//    USART_ClockInit(USART1, &USART1_ClockInitStructure);
//
//    USART1_InitStructure.USART_BaudRate = 9600; //115200; //19200;//57600;//19200; //9600;
//    USART1_InitStructure.USART_WordLength = USART_WordLength_8b;
//    USART1_InitStructure.USART_StopBits = USART_StopBits_1;
//    USART1_InitStructure.USART_Parity =  USART_Parity_No ; //USART_Parity_Odd;
//    USART1_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
//    USART1_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
//
//    //Write USART1 parameters
//    USART_Init(USART1, &USART1_InitStructure);
//

// GPIO-delen må så konfigurerast
////------------------------------------------
//  //Deklarasjon av initialiseringsstrukturen.
//    GPIO_InitTypeDef GPIO_InitStructure_UART1;
//
//  //Slepp foerst til klokka paa GPIOA-modulen
////    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE); // Er alt gjort!
//
//  //Sett USART1 Tx (Pxx) som AlternativFunksjon og "push-pull" (vanleg totempaale)
//    GPIO_InitStructure_UART1.GPIO_Pin = GPIO_Pin_9;
//    GPIO_InitStructure_UART1.GPIO_Mode = GPIO_Mode_AF_PP;
//    GPIO_InitStructure_UART1.GPIO_Speed = GPIO_Speed_50MHz;
//
//  //Initialiser, dvs. last ned konfigurasjonen i modulen
//    GPIO_Init(GPIOA, &GPIO_InitStructure_UART1);
//
//  //Sett USART1 Rx (Pxx) som flytande inngang ("input floating")
//    GPIO_InitStructure_UART1.GPIO_Pin = GPIO_Pin_10;
//    GPIO_InitStructure_UART1.GPIO_Mode = GPIO_Mode_IN_FLOATING;
//
//  //Initialiser, dvs. last ned konfigurasjonen i modulen
//    GPIO_Init(GPIOA, &GPIO_InitStructure_UART1);
//
    //Aktiver s� USART1
//    USART_Cmd(USART1, ENABLE);

    //Send til slutt her velkomst via UART/USB-modul
//	USART1_skriv_streng((uint8_t *)"--\nVelkommen!\n\r");  // Ny linje og retur til linjestart etterp�.
//}
//
//void USART1_Put(uint8_t ch)
//{
//    USART_SendData(USART1, (uint8_t) ch); //Loop until the end of transmission
//    while(USART_GetFlagStatus(USART1, USART_FLAG_TC) == RESET)
//        {
//        ;
//        }
//
//}
//
//uint8_t USART1_Get(void)
//{
//    while ( USART_GetFlagStatus(USART1, USART_FLAG_RXNE) == RESET)
//        {
//        ;
//        }
//    return (uint8_t)USART_ReceiveData(USART1);
//}
//
//
//uint8_t USART1_les(void)
//{
//   if ( USART_GetFlagStatus(USART1, USART_FLAG_RXNE) != RESET)
//        {
//	   return (uint8_t)USART_ReceiveData(USART1);
//   }
//   else {
//       return (uint8_t)0x00;
//   }
//}
//
//void USART1_skriv(uint8_t data)
//{
//    USART_SendData(USART1, (uint8_t) data); //Loop until the end of transmission
//    while(USART_GetFlagStatus(USART1, USART_FLAG_TC) == RESET)
//        {
//        ;
//        }
//
//}
//void USART1_skriv_streng(uint8_t *streng)
//{
//    while( *streng != 0) {   // Skriv ut ein 0-terminert tekststreng
//    	USART1_skriv(*streng);
//    	streng++;
//    }
//}

// Funksjonsdeklarasjonar for USART2
// USART 2 brukes for kommunikasjon til PCen gjennom UART/USB FTDI-kretsen
// på skjoldkortet.
//----------------------------------------------------------------------------


void USART3_oppstart(void)
{
  //Deklarasjon av initialiseringsstrukturane.
    USART_InitTypeDef USART3_InitStructure;
    USART_ClockInitTypeDef  USART3_ClockInitStructure;
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART3, ENABLE);

    USART_ClockStructInit(&USART3_ClockInitStructure);
    USART_ClockInit(USART3, &USART3_ClockInitStructure);

    USART3_InitStructure.USART_BaudRate = 115200; //19200;//57600;//19200; //9600;
    USART3_InitStructure.USART_WordLength = USART_WordLength_8b;
    USART3_InitStructure.USART_StopBits = USART_StopBits_1;
    USART3_InitStructure.USART_Parity =  USART_Parity_No ; //USART_Parity_Odd;
    USART3_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART3_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;

    //Legg inn konfigurasjonen i modulen
    USART_Init(USART3, &USART3_InitStructure);

    GPIO_InitTypeDef GPIO_InitStructure_UART3;

 RCC_AHBPeriphClockCmd(RCC_AHBPeriph_GPIOD, ENABLE);

  //Sett USART2 Tx (PD8) , Rx (PD9) som AlternativFunksjon og "push-pull" (vanleg totempaale)
    GPIO_InitStructure_UART3.GPIO_Pin = GPIO_Pin_8;
    GPIO_InitStructure_UART3.GPIO_Mode  = GPIO_Mode_AF;
    GPIO_InitStructure_UART3.GPIO_Speed = GPIO_Speed_Level_1;
    GPIO_InitStructure_UART3.GPIO_OType = GPIO_OType_PP;

    GPIO_Init(GPIOD, &GPIO_InitStructure_UART3);

    GPIO_PinAFConfig(GPIOD, GPIO_PinSource8, GPIO_AF_7);// Sj? stm32f30x_gpio.h

    GPIO_InitStructure_UART3.GPIO_Pin = GPIO_Pin_9;
    GPIO_InitStructure_UART3.GPIO_Mode = GPIO_Mode_AF;
    GPIO_InitStructure_UART3.GPIO_PuPd  = GPIO_PuPd_NOPULL;

    GPIO_Init(GPIOD, &GPIO_InitStructure_UART3);

   GPIO_PinAFConfig(GPIOD, GPIO_PinSource9, GPIO_AF_7);

    USART_Cmd(USART3, ENABLE);

}


void USART3_skriv(uint8_t data)
{
    USART_SendData(USART3, (uint8_t) data); //Loop until the end of transmission
    while(USART_GetFlagStatus(USART3, USART_FLAG_TC) == RESET)
        {
        ;
        }

}


void USART2_oppstart(void)
{
  //Deklarasjon av initialiseringsstrukturane.
    USART_InitTypeDef USART2_InitStructure;
    USART_ClockInitTypeDef  USART2_ClockInitStructure;

    // USART-delen m� fiksast slik at den virkar her dvs. p� STM32F3-kortet
    // der en bruker USART2 i staden for USART1 og med nye GPIO-pinnar, sj� manualen
    // p� stm32f3 disc. shield samt brukarmanualen p� f3-kortet.
    // Det kan ogs� vera at strukturdefinisjonane er noko endra, sj� stm32f30x_usart.h

    //Slepp til klokka
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2, ENABLE);

    USART_ClockStructInit(&USART2_ClockInitStructure);
    USART_ClockInit(USART2, &USART2_ClockInitStructure);

    USART2_InitStructure.USART_BaudRate = 115200; //19200;//57600;//19200; //9600;
    USART2_InitStructure.USART_WordLength = USART_WordLength_8b;
    USART2_InitStructure.USART_StopBits = USART_StopBits_1;
    USART2_InitStructure.USART_Parity =  USART_Parity_No ; //USART_Parity_Odd;
    USART2_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART2_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;

    //Legg inn konfigurasjonen i modulen
    USART_Init(USART2, &USART2_InitStructure);


   //GPIO-delen m� fiksast slik at den virkar her dvs. p� STM32F3-kortet
   //P� STM32F3: GPIO-pinnane PA2 og 3 brukt mot intern USART2-modul
   //------------------------------------------
  //Deklarasjon av initialiseringsstrukturen.
    GPIO_InitTypeDef GPIO_InitStructure_UART2;

  //Slepp foerst til klokka paa GPIOA-modulen
	RCC_AHBPeriphClockCmd(RCC_AHBPeriph_GPIOA, ENABLE);

  //Sett USART2 Tx (PA2) som AlternativFunksjon og "push-pull" (vanleg totempaale)
    GPIO_InitStructure_UART2.GPIO_Pin = GPIO_Pin_2;
    GPIO_InitStructure_UART2.GPIO_Mode  = GPIO_Mode_AF;
    GPIO_InitStructure_UART2.GPIO_Speed = GPIO_Speed_Level_1;
    GPIO_InitStructure_UART2.GPIO_OType = GPIO_OType_PP;

  //Initialiser, dvs. last ned konfigurasjonen i modulen
    GPIO_Init(GPIOA, &GPIO_InitStructure_UART2);

  //Knytt pinnen til AF */
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource2, GPIO_AF_7);// Sj� stm32f30x_gpio.h

  //Sett USART2 Rx (PA3) som flytande inngang ("input floating")
    GPIO_InitStructure_UART2.GPIO_Pin = GPIO_Pin_3;
    GPIO_InitStructure_UART2.GPIO_Mode = GPIO_Mode_AF;
    GPIO_InitStructure_UART2.GPIO_PuPd  = GPIO_PuPd_NOPULL;

  //Initialiser, dvs. last ned konfigurasjonen i modulen
    GPIO_Init(GPIOA, &GPIO_InitStructure_UART2);

  //Knytt pinnen til AF */
  	GPIO_PinAFConfig(GPIOA, GPIO_PinSource3, GPIO_AF_7);

  //Aktiver s� USART1
    USART_Cmd(USART2, ENABLE);

  //Send til slutt her velkomst via UART/USB-modul
	USART2_skriv_streng((uint8_t *)"--\nSTM32F3 er klar!\n\r");  // Ny linje og retur til linjestart etterp�.
}

void USART2_Put(uint8_t ch)
{
    USART_SendData(USART2, (uint8_t) ch); //Loop until the end of transmission
    while(USART_GetFlagStatus(USART2, USART_FLAG_TC) == RESET)
        {
        ;
        }

}

uint8_t USART2_Get(void)
{
    while ( USART_GetFlagStatus(USART2, USART_FLAG_RXNE) == RESET)
        {
        ;
        }
    return (uint8_t)USART_ReceiveData(USART2);
}


uint8_t USART2_les(void)
{
   if ( USART_GetFlagStatus(USART2, USART_FLAG_RXNE) != RESET)
        {
	   return (uint8_t)USART_ReceiveData(USART2);
   }
   else {
       return (uint8_t)0x00;
   }
}

void USART2_skriv(uint8_t data)
{
    USART_SendData(USART2, (uint8_t) data); //Loop until the end of transmission
    while(USART_GetFlagStatus(USART2, USART_FLAG_TC) == RESET)
        {
        ;
        }

}
void USART2_skriv_streng(uint8_t *streng)
{
    while( *streng != 0) {   // Skriv ut ein 0-terminert tekststreng
    	USART2_skriv(*streng);
    	streng++;
    }
}

void USART2_send_tid8_og_data16(uint8_t tid, int16_t loggeverdi)  {
	uint8_t tid0, tid1;
    int16_t data0, data1, data2, data3;

    tid0 = tid;
    tid1 = tid0 >> 4;

	USART2_skriv('T');
	USART2_skriv((uint8_t)(hex2ascii_tabell[(tid1 & 0x0F)]));   // Send MS Hex-siffer av ein tidsbyten
	USART2_skriv((uint8_t)(hex2ascii_tabell[(tid0 & 0x0F)])); // Send LS Hex-siffer av ein tidsbyten

	data0 = loggeverdi; //
	data1 = data0 >> 4; // Under skifting er det viktig at forteiknet blir med, difor int.
	data2 = data1 >> 4;
	data3 = data2 >> 4;

	USART2_skriv('L');            // L for loggedata
	USART2_skriv((uint8_t)(hex2ascii_tabell[(data3 & 0x000F)])); // Send MS Hex-siffer av 16-bitsdata
	USART2_skriv((uint8_t)(hex2ascii_tabell[(data2 & 0x000F)]));
	USART2_skriv((uint8_t)(hex2ascii_tabell[(data1 & 0x000F)]));
	USART2_skriv((uint8_t)(hex2ascii_tabell[(data0 & 0x000F)])); // Send LS Hex-siffer av dei 16 bitane
}

void USART2_send_tid8_og_data16x3(uint8_t tid, int16_t loggeverdi1, int16_t loggeverdi2, int16_t loggeverdi3)  {
	uint8_t tid0, tid1;
    int16_t data0, data1, data2, data3;

    tid0 = tid;
    tid1 = tid0 >> 4;

	USART2_skriv('T');
	USART2_skriv((uint8_t)(hex2ascii_tabell[(tid1 & 0x0F)]));   // Send MS Hex-siffer av ein tidsbyten
	USART2_skriv((uint8_t)(hex2ascii_tabell[(tid0 & 0x0F)])); // Send LS Hex-siffer av ein tidsbyten

	data0 = loggeverdi1; //
	data1 = data0 >> 4; // Under skifting er det viktig at forteiknet blir med, difor int.
	data2 = data1 >> 4;
	data3 = data2 >> 4;

	USART2_skriv('X');            // L for loggedata
	USART2_skriv((uint8_t)(hex2ascii_tabell[(data3 & 0x000F)])); // Send MS Hex-siffer av 16-bitsdata
	USART2_skriv((uint8_t)(hex2ascii_tabell[(data2 & 0x000F)]));
	USART2_skriv((uint8_t)(hex2ascii_tabell[(data1 & 0x000F)]));
	USART2_skriv((uint8_t)(hex2ascii_tabell[(data0 & 0x000F)])); // Send LS Hex-siffer av dei 16 bitane

	data0 = loggeverdi2; //
	data1 = data0 >> 4; // Under skifting er det viktig at forteiknet blir med, difor int.
	data2 = data1 >> 4;
	data3 = data2 >> 4;

	USART2_skriv('Y');            // L for loggedata
	USART2_skriv((uint8_t)(hex2ascii_tabell[(data3 & 0x000F)])); // Send MS Hex-siffer av 16-bitsdata
	USART2_skriv((uint8_t)(hex2ascii_tabell[(data2 & 0x000F)]));
	USART2_skriv((uint8_t)(hex2ascii_tabell[(data1 & 0x000F)]));
	USART2_skriv((uint8_t)(hex2ascii_tabell[(data0 & 0x000F)])); // Send LS Hex-siffer av dei 16 bitane

	data0 = loggeverdi3; //
	data1 = data0 >> 4; // Under skifting er det viktig at forteiknet blir med, difor int.
	data2 = data1 >> 4;
	data3 = data2 >> 4;

	USART2_skriv('Z');            // L for loggedata
	USART2_skriv((uint8_t)(hex2ascii_tabell[(data3 & 0x000F)])); // Send MS Hex-siffer av 16-bitsdata
	USART2_skriv((uint8_t)(hex2ascii_tabell[(data2 & 0x000F)]));
	USART2_skriv((uint8_t)(hex2ascii_tabell[(data1 & 0x000F)]));
	USART2_skriv((uint8_t)(hex2ascii_tabell[(data0 & 0x000F)])); // Send LS Hex-siffer av dei 16 bitane
}

//void USART1_oppstart(void)
//{
//    GPIO_InitTypeDef GPIO_InitStructure;
//    USART_InitTypeDef USART_InitStructure;
//
//    RCC_AHBPeriphClockCmd(
//        RCC_AHBPeriph_GPIOA | RCC_AHBPeriph_GPIOF,
//        ENABLE
//    );
//
//    RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1, ENABLE);
//
//    /* PA9 = TX, PA10 = RX */
//    GPIO_StructInit(&GPIO_InitStructure);
//
//    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9 | GPIO_Pin_10;
//    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
//    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_Level_1;
//    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
//    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;
//
//    GPIO_Init(GPIOA, &GPIO_InitStructure);
//
//    GPIO_PinAFConfig(GPIOA, GPIO_PinSource9, GPIO_AF_7);
//    GPIO_PinAFConfig(GPIOA, GPIO_PinSource10, GPIO_AF_7);
//
//    GPIO_ResetBits(GPIOF, GPIO_Pin_6);
//
//    GPIO_StructInit(&GPIO_InitStructure);
//
//    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_6;
//    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_OUT;
//    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_Level_1;
//    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
//    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
//
//    GPIO_Init(GPIOF, &GPIO_InitStructure);
//
//    /* USART1: 115200, 8N1 */
//    USART_StructInit(&USART_InitStructure);
//
//    USART_InitStructure.USART_BaudRate = 115200;
//    USART_InitStructure.USART_WordLength = USART_WordLength_8b;
//    USART_InitStructure.USART_StopBits = USART_StopBits_1;
//    USART_InitStructure.USART_Parity = USART_Parity_No;
//    USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
//    USART_InitStructure.USART_HardwareFlowControl =
//        USART_HardwareFlowControl_None;
//
//    USART_Init(USART1, &USART_InitStructure);
//    USART_Cmd(USART1, ENABLE);
//}
//
//
//
//void USART1_skriv(uint8_t data)
//{
//    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET)
//    {
//    }
//
//    USART_SendData(USART1, data);
//}
//
//void USART1_skriv_buffer(const uint8_t *data, uint16_t length)
//{
//    uint16_t i;
//
//    for (i = 0; i < length; i++)
//    {
//        USART1_skriv(data[i]);
//    }
//
//    while (USART_GetFlagStatus(USART1, USART_FLAG_TC) == RESET)
//    {
//    }
//}
//
//uint8_t USART1_les(void)
//{
//    while (USART_GetFlagStatus(USART1, USART_FLAG_RXNE) == RESET)
//    {
//    }
//
//    return (uint8_t)USART_ReceiveData(USART1);
//}
//
//
//uint8_t USART1_prov_les(uint8_t *data){
//    if (USART_GetFlagStatus(USART1, USART_FLAG_RXNE) != RESET)
//    {
//        *data = (uint8_t)USART_ReceiveData(USART1);
//        return 1;
//    }
//
//    return 0;
//}



//
// Fil: avbrots_metodar.c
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
#include"ModbusRTU.h"

//---------------------------------------
// Funksjonsprototypar
//---------------------------------------

void avbrot_oppstart(void);
void SysTick_oppstart(void);
void SysTick_Handler(void);
void GPIO_sjekk_brytar(void);
void GPIOD_turn(void);
int8_t USART2_les(void);
void PWM_sett_vidde_TIM4_k4(uint16_t vidde);
void GPIO_brytaravprelling(void);
void USART1_IRQHandler(void);

volatile uint32_t tick=0;

volatile uint8_t rx_buf_pc[256];
volatile uint16_t rx_len_pc=0;
volatile uint16_t expected_len_pc=0;
volatile uint8_t modbus_packet_ready_pc=0;


volatile uint8_t rx_buf_sensor[256];
volatile uint16_t rx_len_sensor=0;
volatile uint16_t expected_len_sensor=0;
volatile uint8_t modbus_packet_ready_sensor=0;
extern volatile ModbusMode_t modbus_mode;
//---------------------------------------
// Funksjonsdeklarasjonar
//---------------------------------------

// Oppsett av avbrotssystemet
//-------------------------------------
void avbrot_oppstart(void) {
//     __enable_irq(); // Ikkje nødvendig. Avbrota er ope etter Reset.(PRIMASK=0)
	                   // Funksjon for stenging: __disable_irq();
//     __set_BASEPRI(0x20); // Alle avbrot med prioritetsverdi 2 el. høgare blir maskert vekk (dei 4 MSb gir pri-verdien).
                          // SysTick har fått avbrotsprioritet lik 1, sjå SysTick-fila.
	__set_BASEPRI(0U);
//     __disable_irq();
}


// Oppsett av SysTick-taimeren som realiserer fast tikk-intervall
//----------------------------------------------------------------
void SysTick_oppstart(void) {

 // Oppsett av SysTick
  NVIC_SetPriority(SysTick_IRQn, 1); // 0-31 der 0 er h�gast
  SysTick->CTRL = 0;  // Stopp teljaren
  SysTick->LOAD = 72000;  // Startverdi gir 1 msek avbrotsintervall.
  SysTick->VAL = 0;  // Nullstill teljaren
  SysTick->CTRL = (SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk | SysTick_CTRL_CLKSOURCE_Msk) ;
                                               // (0x7), Start teljaren, avbrot og intern klokke.
}

// Avbrotsmetode ("Interrupt Service Routine", ISR)
// for avbrot fraa SysTick-taimeren
//----------------------------------------------------------------
void SysTick_Handler(void) {
	uint8_t kommando = 0;
	tick++;

	tikkteljar_adc3++;
	if(tikkteljar_adc3 >= 10){
		adc3_sample_flag = 1;
		tikkteljar_adc3 = 0;
	}

	tikkteljar_avprelling++;
	if(tikkteljar_avprelling >= 10) { //Har det gått 10 x 1 millisek sidan siste
		                              // brytaravlesing, så les brytarnivå og sjekk om
		GPIO_sjekk_brytar();          // det er eit nytt gyldig trykk.
		tikkteljar_avprelling = 0;
	}

	tikkteljar_sampling++;
	if(tikkteljar_sampling >= 10) { //Har det gått 10 millisek sidan sist, skal det utførast ny måling.

		ny_maaling = 1;
		tikkteljar_sampling = 0;
		  //Når brukaren gir "køyr"-signal frå PC-sida, skal målingane sendast
												 //med tidsreferanse til UART/USB-grensesnittet.

		tikkteljar_uartkomm++;
		if(tikkteljar_uartkomm >= 10) { //Kvar tiande måling skal
					                    // sendast med tidsreferanse til UART/USB, så gi melding til
			send_maaling = 1;          //hovudprogrammet om å køyra ny sending.
			tikkteljar_uartkomm = 0;
		}

	}

	tikkteljar_diodar++;
	if(tikkteljar_diodar >= 200) { //Har det gått 200 x 1 millisek sidan siste
			                              // oppdatering av diodebitane), så gi melding til
		oppdater_diodar = 1;          //tilstandsmaskinsmetoden.
		tikkteljar_diodar = 0;
		GPIOD->ODR = GPIOD->ODR ^ GPIO_Pin_1;
		GPIOC->ODR = GPIOC->ODR ^ GPIO_Pin_6;

	}
	tikkteljar_can++;
	if(tikkteljar_can >= 1000){
		send_demo_data_canbus = 1;
		tikkteljar_can = 0;
	}


	 // Blinkesignal ut paa testpinne (PC6).


//  //Sjekk om det er ny kommando fr� tastatur
//	kommando = USART2_les();
//	if( kommando == 'k')  {  //Køyr i gong sending av målingane til loggaren
//		send_maalingar_til_loggar = 1;
//		legg_til_meldingshovud = 1; //Aller først skal hovudprogrammet leggja til STX
//
//	}
//	if( kommando == 's')  {  //Stopp sending av målingane til loggaren
//		send_maalingar_til_loggar = 0;
//		legg_til_meldingshale = 1;
//
//	}


}

void USART2_Interrupt_Init(void)
{

    NVIC_SetPriority(USART2_IRQn, 3U);
    USART2->CR1 |= USART_CR1_RXNEIE;
    NVIC_EnableIRQ(USART2_IRQn);
}


void USART2_EXTI26_IRQHandler(void)
{
	uint8_t data;

	if(!(USART2->ISR & USART_ISR_RXNE)){
		return;
	}
	data=(uint8_t)USART2->RDR;
	if(modbus_packet_ready_pc){
		return;
	}
	if(rx_len_pc>=sizeof(rx_buf_pc)){
		rx_len_pc=0;
		expected_len_pc=0;
		return;
	}

	rx_buf_pc[rx_len_pc]=data;
	rx_len_pc++;
	//Function Code
	if(rx_len_pc==2)
	{
		switch(rx_buf_pc[1])
		{
			case read_holding_registers:
			case write_single_holding_register:
				expected_len_pc=8;
				break;

			case write_multiple_holding_registers:
				expected_len_pc=0;
				break;

			default:
				rx_len_pc=0;
				expected_len_pc=0;
				return;
		}
	}

	// 0x10:
	// [0] Slave ID
	// [1] Function
	// [2] Start Hi
	// [3] Start Lo
	// [4] Quantity Hi
	// [5] Quantity Lo
	// [6] Byte Count
	if(rx_len_pc==7 && rx_buf_pc[1]==write_multiple_holding_registers){
		expected_len_pc=9U+(uint16_t)rx_buf_pc[6];
		if(expected_len_pc>sizeof(rx_buf_pc)){
			rx_len_pc=0;
			expected_len_pc=0;
			return;
		}
	}

	if(expected_len_pc!=0 && rx_len_pc==expected_len_pc)
	{
		modbus_packet_ready_pc=1;
	}
}


void USART3_Interrupt_Init(void)
{

    NVIC_SetPriority(USART3_IRQn, 2U);
    USART3->CR1 |= USART_CR1_RXNEIE;
    NVIC_EnableIRQ(USART3_IRQn);
}


extern volatile ModbusRTU_t modbus;
volatile uint32_t mb_uart3_last_rx_tick = 0;
volatile uint32_t mb_uart3_dropped_bytes = 0;
volatile uint32_t mb_uart3_frames = 0;

void USART3_EXTI28_IRQHandler(void)
{
    uint8_t data;
    uint8_t is_master;
    uint32_t now;

    if (!(USART3->ISR & USART_ISR_RXNE)) return;
    data = (uint8_t)USART3->RDR;
    now = tick;

    if (modbus_packet_ready_sensor) {
        mb_uart3_dropped_bytes++;
        mb_uart3_last_rx_tick = now;
        return;
    }

    /* Discard an incomplete frame after a gap, then accept this byte. */
    if ((uint32_t)(now - mb_uart3_last_rx_tick) >= 5u) {
        rx_len_sensor = 0;
        expected_len_sensor = 0;
    }
    mb_uart3_last_rx_tick = now;

    if (rx_len_sensor >= sizeof(rx_buf_sensor)) {
        rx_len_sensor = 0;
        expected_len_sensor = 0;
    }

    rx_buf_sensor[rx_len_sensor++] = data;
    is_master = (modbus.holding_registers[MB_REG_MODE] == sensor_node);

    if (rx_len_sensor == 2) {
        if (is_master) {
            /* Replies to 0x06 and 0x10 both have 8 bytes. */
            switch (rx_buf_sensor[1]) {
            case write_single_holding_register:
            case write_multiple_holding_registers:
                expected_len_sensor = 8;
                break;
            case read_holding_registers:
                expected_len_sensor = 0;
                break;
            case 0x83:
            case 0x86:
            case 0x90:
                expected_len_sensor = 5;
                break;
            default:
                rx_len_sensor = 0;
                expected_len_sensor = 0;
                return;
            }
        } else {
            switch (rx_buf_sensor[1]) {
            case read_holding_registers:
            case write_single_holding_register:
                expected_len_sensor = 8;
                break;
            case write_multiple_holding_registers:
                expected_len_sensor = 0;
                break;
            default:
                rx_len_sensor = 0; /* Not rx_len_pc. */
                expected_len_sensor = 0;
                return;
            }
        }
    }

    if (is_master && rx_len_sensor == 3 &&
        rx_buf_sensor[1] == read_holding_registers) {
        /* Active snapshot or the three versioned PID records. */
        if (rx_buf_sensor[2] != 4 && rx_buf_sensor[2] != MB_PID_REPLY_BYTES) {
            rx_len_sensor = 0;
            expected_len_sensor = 0;
            return;
        }
        expected_len_sensor = 5u + (uint16_t)rx_buf_sensor[2];
    }

    if (!is_master && rx_len_sensor == 7 &&
        rx_buf_sensor[1] == write_multiple_holding_registers) {
        expected_len_sensor = 9u + (uint16_t)rx_buf_sensor[6];
        if (expected_len_sensor > sizeof(rx_buf_sensor)) {
            rx_len_sensor = 0;
            expected_len_sensor = 0;
            return;
        }
    }

    if (expected_len_sensor != 0 && rx_len_sensor == expected_len_sensor) {
        mb_uart3_frames++;
        modbus_packet_ready_sensor = 1;
    }
}

void USART1_Interrupt_Init(void)
{

    NVIC_SetPriority(USART1_IRQn, 2U);
    USART1->CR1 |= USART_CR1_RXNEIE;
    NVIC_EnableIRQ(USART1_IRQn);
}
void USART1_EXTI25_IRQHandler(void){
	USART1_IRQHandler();
}


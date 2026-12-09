/*
 * Programkode for Prosjektoppgaver i ELE340
 * Kristian Thorsen 2016--2026
 *
 * Dette er rammeverket som deles ut til studentene.
 * Mesteparten av rammeverket er utviklet av M. Tengesdal i forbindelse
 * med at instituttet gikk over til STM32 baserte mikrokontrollere for
 * undervisningsbruk på elektrostudiene rundt år 2013.
 * Diverse små (og bare delvis dokumenterte) endringer er gjort fra
 * 2013 til i dag.
 * Rammeverket inneholder en god del funksjoner og kode som ikke er
 * i bruk, i disse delene av koden kan det også være feil og/eller mangler.
 */

//
// Hovudprogram
// Fil: main.c
// m.t.150715

// Prosjektet saman med eit passande python-skript, gir ein dataloggar for tre 16-bits
// akselerasjonsdata med tidsreferanse
//---------------------------------------

//---------------------------------------
// Inklusjonar og definisjonar
//---------------------------------------
#include <cmsis_boot/stm32f30x.h>
#include <cmsis_lib/stm32f30x_gpio.h>
#include <dekl_globale_variablar.h>
#include"ModbusRTU.h"
#include <cmsis_lib/stm32f30x_can.h>
#include "BLE.h"
#include"CAT24.h"
#include <cmsis_lib/stm32f30x_rcc.h>

#include "stm32f3_discovery/stm32f3_discovery_lsm303dlhc.h"

#include "GATT.h"
volatile int gatt_uptime_status = BLE_NOT_READY;

//---------------------------------------
// Globale variablar
//---------------------------------------
ModbusRTU_t modbus;
extern volatile uint32_t tick;

extern volatile uint8_t ble_rx[256];
extern volatile uint16_t ble_rx_count;

extern EEPROM_Data_t settings;
EEPROM_Data_t cat24_readback;
volatile uint16_t active = 0;

//---------------------------------------
// Funksjonsprototypar
//---------------------------------------
uint16_t ADC3_les_reg(void);
void maskinvare_init(void);
void GPIO_sjekk_brytar(void);
void GPIO_sett_kompassmoenster(int8_t verdi);
void GPIO_blink(void);
void GPIO_lys_av(void);
void GPIO_lys_paa(void);
void USART2_skriv(uint8_t ch);
void USART2_send_tid8_og_data16(uint8_t tid, int16_t loggeverdi);
void USART2_send_tid8_og_data16x3(uint8_t tid, int16_t loggeverdi1, int16_t loggeverdi2, int16_t loggeverdi3);
int8_t SPI2_SendByte_Sokkel1(int8_t data);
int8_t SPI1_SendByte_gyro(int8_t data);
int8_t les_gyrotemp(void);
void vent_400nsek(void);
void USART2_Interrupt_Init(void);
void USART3_Interrupt_Init(void);
void USART1_Interrupt_Init(void);
void USART1_skriv_buffer(const uint8_t *data, uint16_t length);
void TIM3_EndreFrekvens_reg(uint32_t reguleringsparameter);
void TIM3_Sett_Fart(uint32_t frekvens);
void Oppdater_Regulerings_Parametre(ModbusRTU_t *modbus);

uint16_t ADC3_les_reg(void);
float adc_to_mm(uint16_t adc_verdi);
int32_t PID_regulator(int32_t avvikMM);
int32_t RyddetPIDRegulator(int32_t avvikMM);


//---------------------------------------
// Funksjonsdeklarasjonar
//---------------------------------------

int main(void)  {
    uint16_t a;
    active=0;
    maskinvare_init();
    CAT24_Init();
    Modbus_init(&modbus,0x1,10);
    if (modbus.holding_registers[MB_REG_MODE] == sensor_node) {
        /* Queue Stop for the first Modbus exchange after a sensor reboot. */
        ModbusRTU_SetActive(&modbus, 0);
    }
    USART2_Interrupt_Init();
    USART3_Interrupt_Init();
    NVIC_SetPendingIRQ(USART2_IRQn);
    uint32_t now=tick;
    // while(tick-now<30);
    now=tick;
    BLE_Init();
    //settings.Ki = 0.75f; for testing
    uint32_t last_uptime_update = tick;
    const uint8_t ble_ready =(uint8_t)(ble_step == 12 && ble_status == BLE_OK);

    int32_t distance_mm = -1; /* No calibrated measurement yet. */
    uint32_t applied_reference_token = 0;




	while(1) {




		if(oppdater_diodar) {  // Blir gjort kvart 200. msek, sjå fila avbrotsmetodar
			if (modbus.holding_registers[MB_REG_MODE]==sensor_node){ diode_moenster =  diode_moenster^0x55;}
			else { diode_moenster =  diode_moenster^0xE3;}
			GPIO_sett_kompassmoenster(diode_moenster);

			oppdater_diodar  = 0;

//			CAT24_Write( for testing
//			    &settings,
//			    MEMORY_START_ADDRESS,
//			    sizeof(settings)
//			);
		}


		if(gyldig_trykk_av_USERbrytar) { //Er brytaren trykt ned sidan sist?
                                         // Skal då laga ei ekstramelding.
		    uint8_t data0, data1;

            data0 = diode_moenster;
            data1 = data0 >> 4;

//        	USART2_skriv('S');    //Viser at det er ei brytarmelding (S for svitsj)
//        	USART2_skriv((uint8_t)(hex2ascii_tabell[(data1 & 0x0F)]));   // Send MS Hex-siffer av ein tidsbyte
//        	USART2_skriv((uint8_t)(hex2ascii_tabell[(data0 & 0x0F)])); // Send LS Hex-siffer av ein tidsbyte

        	gyldig_trykk_av_USERbrytar = 0;

        	diode_moenster = 0; 		  // Nullstill diodem�nsteret etter eit brytartrykk
        }

	 // Her er hovudoppg�va til dette prosjektet, nemleg avlesing av 3D akselerasjonsdata og sending av dette
	 // til PC.
  // Viss brukaren har sett i gong logging ved � trykkja 'k' p�
//			                               // tastaturet.
//        	if(legg_til_meldingshovud)  {
//        		USART2_skriv((uint8_t) STX); // Meldingsstart aller f�rst
//        		legg_til_meldingshovud = 0;
//        	}

        	if(ny_maaling) { // Det skal utf�rast ny m�ling med 100Hz samplefrekvens (ordna i fila avbrotsmetodar)

		        LSM303DLHC_Read(ACC_I2C_ADDRESS, LSM303DLHC_OUT_X_L_A, buffer, 6); // OUT_X_L_A ligg på lågaste adresse
		        																   // i XYZ-registerblokka i kretsen
			 // Sett saman akselerometerdata
                a   = (buffer[1] << 8) | buffer[0]; //Buffer 1 er MSByte i flg. databladet.
		        a_x = ((int16_t)(a)) >> 4;          //Gjer om til int der bare dei 12 teljande bitane er med
				a   = (buffer[3] << 8) | buffer[2];	//Dette gir omr�det -2048 til 2047. Oppl�ysinga er
				a_y = ((int16_t)(a)) >> 4;			// 1mg pr. LSb ved +/-2g omr�de i flg. databladet.
				a   = (buffer[5] << 8) | buffer[4];	// Verdien 1000 gir d� 1 g.
				a_z = ((int16_t)(a)) >> 4;

			 // Filtrer m�lingane
				a_xf_k = (a1*a_xf_k_1 + b1*a_x)/100; //Nedsamplingsfilter, sj� deklarasjonsfila
				a_xf_k_1 = a_xf_k;

				a_yf_k = (a1*a_yf_k_1 + b1*a_y)/100; //Nedsamplingsfilter, sj� deklarasjonsfila
				a_yf_k_1 = a_yf_k;

				a_zf_k = (a1*a_zf_k_1 + b1*a_z)/100; //Nedsamplingsfilter, sj� deklarasjonsfila
				a_zf_k_1 = a_zf_k;

			//	ModbusRTU_Slave_PCTask(&modbus);
			 // Send kvar tiande m�ling
//				if(send_maaling) {
//
//                	samplenr++;                      // Oppdatering av tidsreferanse
//
//    		        USART2_send_tid8_og_data16x3(samplenr, (int16_t) a_xf_k, (int16_t) a_yf_k, (int16_t) a_zf_k);
//
//    		        send_maaling = 0; // Sendinga er n� utf�rt.
//                }

    		    ny_maaling = 0; // M�linga er n� utf�rt
        	}
        	Oppdater_Regulerings_Parametre(&modbus);
        	ModbusRTU_SyncActive(&modbus);
        	ModbusRTU_Slave_PCTask(&modbus);

            if (modbus.holding_registers[MB_REG_MODE] == motor_node) {
                ModbusRTUSlaveMotorTask(&modbus);
                // Hent reguleringspaadraget
                reguleringspaadrag = (int32_t)(
                    ((uint32_t)modbus.holding_registers[MB_REG_MOTOR_CONTROL_SIGNAL] << 16U) |
                    modbus.holding_registers[MB_REG_MOTOR_CONTROL_SIGNAL + 1]);

                // Av og paa med motor
                reguleringspaadrag = reguleringspaadrag*modbus.holding_registers[MB_REG_ACTIVE];

                static int16_t retning_forrige = 0;   // husker forrige retning mellom rundene

                int16_t ny_retning = (reguleringspaadrag >= 0) - (reguleringspaadrag < 0);

                // Fjerner -fortegn på frekvensen
                uint32_t frekvens  = (reguleringspaadrag < 0) ? (uint32_t)(-(int64_t)reguleringspaadrag)
                                                              : (uint32_t)reguleringspaadrag;
                // Finn retning
                if (ny_retning != retning_forrige) {
                    TIM3_Sett_Fart(0);
                	//TIM3_EndreFrekvens_reg(0);// stopp pulser først
                    if (ny_retning > 0) GPIOB->ODR |=  GPIO_Pin_5;   // høy = ut
                    else                GPIOB->ODR &= ~GPIO_Pin_5;   // lav = inn
                    retning_forrige = ny_retning;
                }
                TIM3_Sett_Fart(frekvens);



                referanseMM = ReadInt32FromRegisters(&modbus, MB_REG_REFERANCE_DIST);
                avvikMM = ReadInt32FromRegisters(&modbus, MB_REG_AVVIK);
            }

        	BLE_poll();
        	uint8_t command[BLE_MAX_DATA];
        	uint8_t command_length;
        	if (BLE_read_data(command, sizeof(command), &command_length) == 1 &&
        	    command_length == 4 && command[0] == 0xA5 && command[1] == 1) {
        	    if (command[3] == 2) ModbusRTU_SetActive(&modbus, 1);
        	    if (command[3] == 3) ModbusRTU_SetActive(&modbus, 0);
        	}
        	ModbusRTU_SyncActive(&modbus);

            if (modbus.holding_registers[MB_REG_MODE] == sensor_node) {
                int32_t requested_reference_mm;
                uint32_t reference_token;
                if (BLE_read_reference(&requested_reference_mm, &reference_token) == 1) {
                    ModbusRTU_SetReference(&modbus, requested_reference_mm);
                    if (referanseMM == requested_reference_mm) {
                        applied_reference_token = reference_token;
                    }
                }

                Oppdater_Regulerings_Parametre(&modbus);
                if (adc3_sample_flag) {
                    adc3_sample_flag = 0;
                    adc3_verdi = ADC3_les_reg();
                    distance_mm = (int32_t)adc_to_mm(adc3_verdi);
                    sensorMaaling = distance_mm;
                    avvikMM = (int32_t)((referanseMM - sensorMaaling)*active);
                    WriteUint32ToRegisters(&modbus, (uint32_t)avvikMM, MB_REG_AVVIK);

                    // 10mm dødsone
                    int32_t e = avvikMM;
                    if (e > 10)       e -= 10;
                    else if (e < -10) e += 10;
                    else			  e	 = 0;

                    reguleringspaadrag = (e == 0) ? 0 : RyddetPIDRegulator(e);

                    // reguleringspaadrag = PID_regulator(regulator_error); // KI kaller denne unødvendig??

                    /* Publish one complete signed command per new measurement. */
                    WriteUint32ToRegisters(&modbus, (uint32_t)reguleringspaadrag,
                                           MB_REG_MOTOR_CONTROL_SIGNAL);
                }
                /* Dispatch after publishing, so the latest measurement can be sent now. */
                ModbusRTU_MasterTask(&modbus);
                Oppdater_Regulerings_Parametre(&modbus);


        		if ((uint32_t)(tick - now) > 100u) {
        	        	    now = tick;
        	        	    GATT_Table_UpdateUptime();
        	        	    GATT_Table_UpdateAccelSens((int32_t)a_xf_k,
        	        	                              (int32_t)a_yf_k,
        	        	                              (int32_t)a_zf_k);
                            /* Both characteristics describe the last completed ADC sample. */
                            if (distance_mm >= 0) {
                                GATT_Table_UpdateDistanceRaw(adc3_verdi);
                            }
        	        	    GATT_Table_UpdateMode(active);
                            if (ble_connected) {
                                GATT_Table_UpdateDistanceMM(distance_mm, referanseMM,
                                                           applied_reference_token);
                            }
        	        	}




 //       }
//		else if(!send_maalingar_til_loggar) { // Her har brukaren trykt ein 's' på tastaturet, eller
											  // logginga har aldri blitt starta.
//			if(legg_til_meldingshale)  {
//			     USART2_skriv((uint8_t) ETX); // Meldingshale for å avslutta loggemeldingane etter stopping.
//			     legg_til_meldingshale = 0;
//			}
            }
	}
}








#include <cmsis_boot/stm32f30x.h>
#include <cmsis_lib/stm32f30x_gpio.h>
#include <cmsis_lib/stm32f30x_rcc.h>
#include <cmsis_lib/stm32f30x_can.h>

// Prototypar
void CAN_oppstart(void);
void CAN_sett_filter(void);





void CAN_oppstart(void){
 // Slepp til klokka
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_CAN1, ENABLE);

	GPIO_PinAFConfig(GPIOD, GPIO_PinSource0, GPIO_AF_7);
	GPIO_PinAFConfig(GPIOD, GPIO_PinSource1, GPIO_AF_7);


	CAN_InitTypeDef CAN_InitStructure;
	CAN_DeInit(CAN1);
	CAN_StructInit(&CAN_InitStructure);

	// 1. Set the Prescaler to 4 (36 MHz / 4 = 9 MHz CAN clock)
	CAN_InitStructure.CAN_Prescaler = 16;

	CAN_InitStructure.CAN_Mode = CAN_Mode_Normal;
	CAN_InitStructure.CAN_TTCM = DISABLE;
	CAN_InitStructure.CAN_ABOM = ENABLE;
	CAN_InitStructure.CAN_AWUM = DISABLE;
	CAN_InitStructure.CAN_NART = DISABLE;
	CAN_InitStructure.CAN_RFLM = DISABLE;
	CAN_InitStructure.CAN_TXFP = DISABLE;


	// 4. Distribute the 18 TQ (1 SYNC + 14 BS1 + 3 BS2 = 18 TQ)
	CAN_InitStructure.CAN_SJW = CAN_SJW_1tq;
	CAN_InitStructure.CAN_BS1 = CAN_BS1_13tq;
	CAN_InitStructure.CAN_BS2 = CAN_BS2_4tq;


	CAN_Init(CAN1, &CAN_InitStructure);
	CAN_sett_filter();


}

void CAN_sett_filter(void){
	CAN_FilterInitTypeDef CAN_FilterInitStructure;

	// 1. Select the filter bank (0 to 13 are dedicated to CAN1)
	CAN_FilterInitStructure.CAN_FilterNumber = 0;

	// 2. Set to Mask Mode (we will use the mask to ignore all bits)
	CAN_FilterInitStructure.CAN_FilterMode = CAN_FilterMode_IdMask;

	// 3. Set the scale to single 32-bit width
	CAN_FilterInitStructure.CAN_FilterScale = CAN_FilterScale_32bit;

	// 4. The IDs to look for (set to 0 because we don't care)
	CAN_FilterInitStructure.CAN_FilterIdHigh = 0x0000;
	CAN_FilterInitStructure.CAN_FilterIdLow = 0x0000;

	// 5. The Mask: Setting all bits to 0 means "Don't match or check any bits"
	// This forces the filter to accept every single message!
	CAN_FilterInitStructure.CAN_FilterMaskIdHigh = 0x0000;
	CAN_FilterInitStructure.CAN_FilterMaskIdLow = 0x0000;

	// 6. Assign this filter to storage buffer FIFO 0
	CAN_FilterInitStructure.CAN_FilterFIFOAssignment = CAN_Filter_FIFO0;

	// 7. Enable the filter bank
	CAN_FilterInitStructure.CAN_FilterActivation = ENABLE;
	CAN_FilterInit(&CAN_FilterInitStructure);

}

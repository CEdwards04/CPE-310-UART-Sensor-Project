#include <stdint.h>
#include <stdbool.h>
#include "inc/hw_memmap.h"
#include "inc/hw_types.h"
#include "inc/hw_ints.h"
#include "driverlib/debug.h"
#include "driverlib/sysctl.h"
#include "driverlib/adc.h"
#include "driverlib/interrupt.h"
#include "driverlib/gpio.h"
#include "driverlib/timer.h"
#include "driverlib/uart.h"
#include "driverlib/pin_map.h"
#include <stdio.h>

//uint32_t ui32ADC0Value[4]; 
volatile uint32_t ui32TempAvg;
volatile float tempC;
volatile uint32_t ui32TempValueF;
volatile uint32_t ui32TempValueC;
volatile uint32_t currentState = 0;    // 0=heating, 1=cooling, 2=idle
volatile bool motionDetected = false;
volatile uint32_t motionTimer = 0;

// Temperature thresholds for state changes
#define TEMP_LOW_THRESHOLD  90
#define TEMP_HIGH_THRESHOLD 100

// LED masks
#define RED_LED   GPIO_PIN_1
#define BLUE_LED  GPIO_PIN_2
#define GREEN_LED GPIO_PIN_3

// Timer 0: Clock settings from previous labs (Dont know for sure if this is 1 second intervals/need to check)
void Timer0_Init(void) {
    SysCtlPeripheralEnable(SYSCTL_PERIPH_TIMER0);
    TimerConfigure(TIMER0_BASE, TIMER_CFG_PERIODIC);
    TimerLoadSet(TIMER0_BASE, TIMER_A, SysCtlClockGet() - 1);
    IntEnable(INT_TIMER0A);
    TimerIntEnable(TIMER0_BASE, TIMER_TIMA_TIMEOUT);
    TimerEnable(TIMER0_BASE, TIMER_A);
}

// ADC0_init to read temperature from sensor from previous lab (This should be good)
void ADC0_Init(void) {
	SysCtlClockSet(SYSCTL_SYSDIV_5|SYSCTL_USE_PLL|SYSCTL_OSC_MAIN|SYSCTL_XTAL_16MHZ); // configure the system clock to be 40MHz
	SysCtlPeripheralEnable(SYSCTL_PERIPH_ADC0);	//activate the clock of ADC0
	SysCtlDelay(2);	//insert a few cycles after enabling the peripheral to allow the clock to be fully activated.

	ADCSequenceDisable(ADC0_BASE, 3); //disable ADC0 before the configuration is complete // changed to 3 from 1
	ADCSequenceConfigure(ADC0_BASE, 3, ADC_TRIGGER_PROCESSOR, 0); // will use ADC0, SS1, processor-trigger, priority 0 // changed to 3 from 1
	ADCSequenceStepConfigure(ADC0_BASE, 3, 0, ADC_CTL_CH0 | ADC_CTL_IE | ADC_CTL_END); // sample from internal temp with step 0 // changed to CH0 from TS
	//ADCSequenceStepConfigure(ADC0_BASE, 3, 0, ADC_CTL_IE); // enables interrupt for the ss3 
	//ADCSequenceStepConfigure(ADC0_BASE, 3, 0, ADC_CTL_END); // end of the ADC sequence

	//originals
	//ADCSequenceStepConfigure(ADC0_BASE, 1, 0, ADC_CTL_TS); //ADC0 SS1 Step 0, sample from internal temperature sensor
	//ADCSequenceStepConfigure(ADC0_BASE, 1, 1, ADC_CTL_TS); //ADC0 SS1 Step 1, sample from internal temperature sensor
	//ADCSequenceStepConfigure(ADC0_BASE, 1, 2, ADC_CTL_TS); //ADC0 SS1 Step 2, sample from internal temperature sensor
		
	//ADC0 SS1 Step 3, sample from internal temperature sensor, completion of this step will set RIS, last sample of the sequence
	//ADCSequenceStepConfigure(ADC0_BASE,1,3,ADC_CTL_TS|ADC_CTL_IE|ADC_CTL_END); 

	IntPrioritySet(INT_ADC0SS3, 0x00);  	 	// configure ADC0 SS1 interrupt priority as 0 //changed to ss3 from ss1
	IntEnable(INT_ADC0SS3);    							// enable interrupt 31 in NVIC (ADC0 SS1) //changed to ss3 from ss1
	ADCIntEnableEx(ADC0_BASE, ADC_INT_SS3); // arm interrupt of ADC0 SS1 // changed to ss3

	ADCSequenceEnable(ADC0_BASE, 3); //enable ADC0 //changed to 3 instead of 1
}

void ADC0_Handler(void) {
	uint32_t ui32ADC0Value;	//made into a value instead of array up top
	volatile float voltage; //made float for voltage
	volatile float tempC; //made float for celcius temperature
	
	ADCIntClear(ADC0_BASE, 3); //clear interrupt flag of ss3
	ADCProcessorTrigger(ADC0_BASE, 3); //Software trigger the next ADC sampling	
	ADCSequenceDataGet(ADC0_BASE, 3, &ui32ADC0Value); //Load the captured data from FIFO
	
	voltage = (ui32ADC0Value * 3.3) / 4096; // voltage equation
	tempC = (voltage - 0.5) * 100; //celcius temperature equation from voltage
	ui32TempValueF = ((tempC * 9) + 160) / 5; //temperature fareheit
	ui32TempValueC = ((ui32TempValueF * 5) - 160) / 9;


	//ADCIntClear(ADC0_BASE, 1); //clear interrupt flag of ADC0 SS1
	//ADCProcessorTrigger(ADC0_BASE, 1); //Software trigger the next ADC sampling
	//ADCSequenceDataGet(ADC0_BASE, 1, ui32ADC0Value); //Load the captured data from FIFO
	//ui32TempAvg = (ui32ADC0Value[0] + ui32ADC0Value[1] + ui32ADC0Value[2] + ui32ADC0Value[3] + 2)/4;
	//ui32TempValueC = (1475 - ((2475 * ui32TempAvg)) / 4096)/10;
	//ui32TempValueF = ((ui32TempValueC * 9) + 160) / 5;
}

// UART1 to send to controller board from previous UART labs (Might need to modify if not working)
void UART_Init(void) {
    SysCtlPeripheralEnable(SYSCTL_PERIPH_UART1);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);
    GPIOPinConfigure(GPIO_PB0_U1RX);
    GPIOPinConfigure(GPIO_PB1_U1TX);
    GPIOPinTypeUART(GPIO_PORTB_BASE, GPIO_PIN_0 | GPIO_PIN_1);
    UARTConfigSetExpClk(UART1_BASE, SysCtlClockGet(), 115200,
 (UART_CONFIG_WLEN_8 | UART_CONFIG_STOP_ONE | UART_CONFIG_PAR_NONE));
}

// GPIO for LED enables and pins from previous labs (Check if all pins/LEDS are enabled correctly if not owrking)
void GPIO_Init(void) {
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOF);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOE);
    GPIOPinTypeGPIOOutput(GPIO_PORTF_BASE, RED_LED | BLUE_LED | GREEN_LED);
    GPIOPinTypeGPIOInput(GPIO_PORTB_BASE, GPIO_PIN_2);
    GPIOIntTypeSet(GPIO_PORTB_BASE, GPIO_PIN_2, GPIO_BOTH_EDGES);
    GPIOIntEnable(GPIO_PORTB_BASE, GPIO_PIN_2); 
    IntEnable(INT_GPIOB);
}

// FSM for temperature sensor
void UpdateState(void) {
    if (ui32TempValueF < TEMP_LOW_THRESHOLD) {
        currentState = 0;  // heating turns on (RED)
    }
    else if (ui32TempValueF > TEMP_HIGH_THRESHOLD) {
        currentState = 1;  // cooling turns on (BLUE)
    }
    else {
        currentState = 2;  // idle (GREEN)
    }
}

// Enable LED based on the current state of the sensor and motion detector
void UpdateLED(void) {
    if (motionDetected == false) {
        GPIOPinWrite(GPIO_PORTF_BASE, RED_LED | BLUE_LED | GREEN_LED, 0);
        return;
    }

    // If there is motion detected switch on the LED for the current state
    switch (currentState) {
    case 0:  // heating
        GPIOPinWrite(GPIO_PORTF_BASE, RED_LED | BLUE_LED | GREEN_LED, RED_LED); // Set RED_LED
        break;
    case 1:  // cooling
        GPIOPinWrite(GPIO_PORTF_BASE, RED_LED | BLUE_LED | GREEN_LED, BLUE_LED); // Set BLUE_LED 
        break;
    case 2:  // idle 
        GPIOPinWrite(GPIO_PORTF_BASE, RED_LED | BLUE_LED | GREEN_LED, GREEN_LED); // Set GREEN_LED
        break;
    }
}

// Timer0 handler to read and convert temperature then send it to controller
void Timer0IntHandler(void) {
    TimerIntClear(TIMER0_BASE, TIMER_TIMA_TIMEOUT); // Reset Timer Interrupt

		ADC0_Handler();
    /**ADCProcessorTrigger(ADC0_BASE, 1); // Read ss1
    ADCSequenceDataGet(ADC0_BASE, 1, ui32ADC0Value); //Store ss1 values into ui32ADC0Value from temp sensor
    ui32TempAvg = (ui32ADC0Value[0] + ui32ADC0Value[1] + ui32ADC0Value[2] + ui32ADC0Value[3] + 2) / 4; // Average temp and conversions from previous labs
    uint32_t tempC = (1475 - ((2475 * ui32TempAvg)) / 4096) / 10;
    ui32TempValueF = ((tempC * 9) + 160) / 5;
*/
	// Call update state after temp is calculated
    UpdateState();

    // Send characters to controller
    UARTCharPut(UART1_BASE, 'T');
    UARTCharPut(UART1_BASE, 'e');
    UARTCharPut(UART1_BASE, 'm');
    UARTCharPut(UART1_BASE, 'p');
    UARTCharPut(UART1_BASE, ' ');
    UARTCharPut(UART1_BASE, '=');
    UARTCharPut(UART1_BASE, ' ');

    // Convert temperature to characters and send to controller
    char temp[4];
		// convert temp to ASCII characters
    sprintf(temp, "%03u", ui32TempValueF);

    UARTCharPut(UART1_BASE, temp[0]);
    UARTCharPut(UART1_BASE, temp[1]);
    UARTCharPut(UART1_BASE, temp[2]);
    UARTCharPut(UART1_BASE, 'F');
    UARTCharPut(UART1_BASE, '\n');
 
    // Reset motion controller if there was motion detected
    if (motionTimer > 0) {
        motionTimer--;
        if (motionTimer == 0) {
            motionDetected = false;
        }
    }
     
    // Call update led which will turn on the led for the correct state or stay off in no motion detected
    UpdateLED();
}

// Motion sensor GPIO handler
void GPIOBIntHandler(void) {
    uint32_t status = GPIOIntStatus(GPIO_PORTB_BASE, true); //Reads port B interrupt status stores in status variable
    GPIOIntClear(GPIO_PORTB_BASE, status); // Clears interrupt

    // Reset after 3 seconds if LED is on
    if (status & GPIO_PIN_2) { // Check if PB2 caused the interrupt
        motionDetected = true; // If true set motionDetected
        motionTimer = 3; // Start count
    }
}

int main(void) {
    SysCtlClockSet(SYSCTL_SYSDIV_5 | SYSCTL_USE_PLL | SYSCTL_OSC_MAIN | SYSCTL_XTAL_16MHZ);
    ADC0_Init();
		ADC0_Handler();
    UART_Init();
    GPIO_Init();
    Timer0_Init();
    IntMasterEnable();
    while (1) {
    }
}
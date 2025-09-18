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

volatile uint32_t ui32TempValueF;
volatile uint32_t ui32TempValueC;
volatile uint32_t currentState = 0;    // 0=heating, 1=cooling, 2=idle
volatile bool motionDetected = false;
volatile uint32_t motionTimer = 0;

// Temperature thresholds for state changes
#define TEMP_LOW_THRESHOLD  69
#define TEMP_HIGH_THRESHOLD 71

// LED masks
#define RED_LED   GPIO_PIN_1
#define BLUE_LED  GPIO_PIN_2
#define GREEN_LED GPIO_PIN_3

// Configure Timer
void Timer0_Init(void) {
    SysCtlPeripheralEnable(SYSCTL_PERIPH_TIMER0);
    TimerConfigure(TIMER0_BASE, TIMER_CFG_PERIODIC);
    TimerLoadSet(TIMER0_BASE, TIMER_A, SysCtlClockGet() - 1);
    IntEnable(INT_TIMER0A);
    TimerIntEnable(TIMER0_BASE, TIMER_TIMA_TIMEOUT);
    TimerEnable(TIMER0_BASE, TIMER_A);
}

// Configure ADC0
void ADC0_Init(void) {
    // Enable ADC0 peripheral
    SysCtlPeripheralEnable(SYSCTL_PERIPH_ADC0);
    SysCtlDelay(2);  
    
    // Configure ADC0 SS3 
    ADCSequenceDisable(ADC0_BASE, 3);
    ADCSequenceConfigure(ADC0_BASE, 3, ADC_TRIGGER_PROCESSOR, 0);
    ADCSequenceStepConfigure(ADC0_BASE, 3, 0, ADC_CTL_CH0 | ADC_CTL_IE | ADC_CTL_END);
    ADCSequenceEnable(ADC0_BASE, 3);
}

// Configure UART
void UART_Init(void) {
    SysCtlPeripheralEnable(SYSCTL_PERIPH_UART1);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);
    GPIOPinConfigure(GPIO_PB0_U1RX);
    GPIOPinConfigure(GPIO_PB1_U1TX);
    GPIOPinTypeUART(GPIO_PORTB_BASE, GPIO_PIN_0 | GPIO_PIN_1);
    UARTConfigSetExpClk(UART1_BASE, SysCtlClockGet(), 115200,
        (UART_CONFIG_WLEN_8 | UART_CONFIG_STOP_ONE | UART_CONFIG_PAR_NONE));
}

// Configure GPIO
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

// Function to Update State via Current Temperature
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

// Function to update the LED color based on the current state and turn the LED on if motion is detected
void UpdateLED(void) {
    if (motionDetected == false) {
        GPIOPinWrite(GPIO_PORTF_BASE, RED_LED | BLUE_LED | GREEN_LED, 0);
        return;
    }

    switch (currentState) {
    case 0:  // heating
        GPIOPinWrite(GPIO_PORTF_BASE, RED_LED | BLUE_LED | GREEN_LED, RED_LED);
        break;
    case 1:  // cooling
        GPIOPinWrite(GPIO_PORTF_BASE, RED_LED | BLUE_LED | GREEN_LED, BLUE_LED);
        break;
    case 2:  // idle 
        GPIOPinWrite(GPIO_PORTF_BASE, RED_LED | BLUE_LED | GREEN_LED, GREEN_LED);
        break;
    }
}

// Timer0 handler to read and convert temperature then send it to controller
void Timer0IntHandler(void) {
    TimerIntClear(TIMER0_BASE, TIMER_TIMA_TIMEOUT);
    uint32_t ui32ADC0Value;
    volatile float voltage;
    volatile float tempC;
    
    // Clear ADC flag, trigger new sample, and get current ADC value
    ADCIntClear(ADC0_BASE, 3);
    ADCProcessorTrigger(ADC0_BASE, 3);
    ADCSequenceDataGet(ADC0_BASE, 3, &ui32ADC0Value);
    
    // Convert ADC value to voltage then to temperature
    voltage = (ui32ADC0Value * 3.3f) / 4096.0f;
    tempC = (voltage - 0.5f) * 100.0f;
    ui32TempValueF = ((tempC * 9.0f) + 160.0f) / 5.0f;
    ui32TempValueC = ((ui32TempValueF * 5) - 160) / 9;
    
    // Send temperature and chars through UART1
    UARTCharPut(UART1_BASE, 'T');
    UARTCharPut(UART1_BASE, 'e');
    UARTCharPut(UART1_BASE, 'm');
    UARTCharPut(UART1_BASE, 'p');
    UARTCharPut(UART1_BASE, ' ');
    UARTCharPut(UART1_BASE, '=');
    UARTCharPut(UART1_BASE, ' ');

    // Convert temperature number to characters and send to controller board
    char temp[4];
    sprintf(temp, "%03u", ui32TempValueF);

    UARTCharPut(UART1_BASE, temp[0]);
    UARTCharPut(UART1_BASE, temp[1]);
    UARTCharPut(UART1_BASE, temp[2]);
    UARTCharPut(UART1_BASE, 'F');
    UARTCharPut(UART1_BASE, ' ');
    
    // Call the Update State function to change the state based on the current temperature
    UpdateState();
    
    // Decrement motion timer if motion was detected and reset the motion detector and timer after 3 seconds
    if (motionTimer > 0) {
        motionTimer--;
        if (motionTimer == 0) {
            motionDetected = false;
        }
    }
     
    // Update LED based on current state and motion detection
    UpdateLED();
}

// GPIO PortB Handler For Motion Detector
void GPIOBIntHandler(void) {
    uint32_t status = GPIOIntStatus(GPIO_PORTB_BASE, true);
    GPIOIntClear(GPIO_PORTB_BASE, status);
		// If motion detector sends interrupt set the motion timer to 3 and motionDetected to true
    if (status & GPIO_PIN_2) {
        motionDetected = true;
        motionTimer = 3;
    }
}

int main(void) {
    SysCtlClockSet(SYSCTL_SYSDIV_5 | SYSCTL_USE_PLL | SYSCTL_OSC_MAIN | SYSCTL_XTAL_16MHZ);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOE);
    GPIOPinTypeADC(GPIO_PORTE_BASE, GPIO_PIN_3);
    ADC0_Init();
    UART_Init();
    GPIO_Init();
    Timer0_Init();
    IntMasterEnable();
    while (1) {
    }
}
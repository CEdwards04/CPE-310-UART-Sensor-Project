#include <stdint.h>
#include <stdbool.h>
#include "inc/hw_ints.h"
#include "inc/hw_memmap.h"
#include "inc/hw_types.h"
#include "driverlib/gpio.h"
#include "driverlib/interrupt.h"
#include "driverlib/pin_map.h"
#include "driverlib/sysctl.h"
#include "driverlib/uart.h"

// UART1 Interrupt Handler: receives characters from monitor and sends them to the terminal
void UART1IntHandler(void)
{
    uint32_t ui32Status; // Variable to store received chars from Monitor
    ui32Status = UARTIntStatus(UART1_BASE, true); // Get interrupt status and store in ui32Status
    UARTIntClear(UART1_BASE, ui32Status); // Clear interrupt

    // Loop while there are still characters coming from the Monitor
    while (UARTCharsAvail(UART1_BASE))
    {
        UARTCharPut(UART0_BASE, UARTCharGetNonBlocking(UART1_BASE)); // Read the UART1 characters and write it to the UART0 so it sends to terminal
    }
}

int main(void)
{
    // Configure system clock
    SysCtlClockSet(SYSCTL_SYSDIV_5 | SYSCTL_USE_PLL | SYSCTL_OSC_MAIN | SYSCTL_XTAL_16MHZ);

    // Enable UART0 and UART1
    SysCtlPeripheralEnable(SYSCTL_PERIPH_UART0);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_UART1);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOA);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);

    // Configure UART0 pins
    GPIOPinConfigure(GPIO_PA0_U0RX); //RX
    GPIOPinConfigure(GPIO_PA1_U0TX); //TX
    GPIOPinTypeUART(GPIO_PORTA_BASE, GPIO_PIN_0 | GPIO_PIN_1);

    // Configure UART1 pins (PB0 = RX, PB1 = TX) and CLK 
    GPIOPinConfigure(GPIO_PB0_U1RX);
    GPIOPinConfigure(GPIO_PB1_U1TX);
    GPIOPinTypeUART(GPIO_PORTB_BASE, GPIO_PIN_0 | GPIO_PIN_1);
    UARTConfigSetExpClk(UART0_BASE, SysCtlClockGet(), 115200,
        (UART_CONFIG_WLEN_8 | UART_CONFIG_STOP_ONE | UART_CONFIG_PAR_NONE));
    UARTConfigSetExpClk(UART1_BASE, SysCtlClockGet(), 115200,
        (UART_CONFIG_WLEN_8 | UART_CONFIG_STOP_ONE | UART_CONFIG_PAR_NONE));

    // Enable interrupts
    IntMasterEnable();
    IntEnable(INT_UART1);
    UARTIntEnable(UART1_BASE, UART_INT_RX | UART_INT_RT);
    
    // Loop
    while (1)
    {
    }
}
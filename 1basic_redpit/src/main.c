#if defined (__AVR_ATmega32U4__)
#include "FreeRTOSVariant.h"
#endif
#include "FreeRTOS.h"
#include "task.h"
#include "common.h"
#include <stdio.h>
#include <stdint.h>
#include <limits.h> // UINT_MAX

#include "platform.h"
#include "xparameters.h"
#include "xscutimer.h"
#include "xscugic.h"
#include "xil_exception.h"
#include "xuartps_hw.h"

void _init() {};
void _fini() {};
void _exit() {};
void vLedsFloat(void* dummy);
void vLedsFlash(void* dummy);
void vPrintUart(void* dummy);

/*
 * The Xilinx projects use a BSP that do not allow the start up code to be
 * altered easily.  Therefore the vector table used by FreeRTOS is defined in
 * FreeRTOS_asm_vectors.S, which is part of this project.  Switch to use the
 * FreeRTOS vector table.
 */
extern void vPortInstallFreeRTOSVectorTable( void );

/* Prototypes for the standard FreeRTOS callback/hook functions implemented
within this file. */
void vApplicationMallocFailedHook( void );
void vApplicationIdleHook( void );
void vApplicationStackOverflowHook( TaskHandle_t pxTask, char *pcTaskName );
void vApplicationTickHook( void );

/* The private watchdog is used as the timer that generates run time
stats.  This frequency means it will overflow quite quickly. */
XScuWdt xWatchDogInstance;
extern XScuGic xInterruptController;

/*-----------------------------------------------------------*/

static void prvSetupHardware( void )
{
BaseType_t xStatus;
XScuGic_Config *pxGICConfig;

        /* Ensure no interrupts execute while the scheduler is in an inconsistent
        state.  Interrupts are automatically enabled when the scheduler is
        started. */
        portDISABLE_INTERRUPTS();

        /* Obtain the configuration of the GIC. */
        pxGICConfig = XScuGic_LookupConfig( XPAR_SCUGIC_SINGLE_DEVICE_ID );

        /* Sanity check the FreeRTOSConfig.h settings are correct for the
        hardware. */
        configASSERT( pxGICConfig );
        configASSERT( pxGICConfig->CpuBaseAddress == ( configINTERRUPT_CONTROLLER_BASE_ADDRESS + configINTERRUPT_CONTROLLER_CPU_INTERFACE_OFFSET ) );
        configASSERT( pxGICConfig->DistBaseAddress == configINTERRUPT_CONTROLLER_BASE_ADDRESS );

        /* Install a default handler for each GIC interrupt. */
        xStatus = XScuGic_CfgInitialize( &xInterruptController, pxGICConfig, pxGICConfig->CpuBaseAddress );
        configASSERT( xStatus == XST_SUCCESS );
        ( void ) xStatus; /* Remove compiler warning if configASSERT() is not defined. */

        /* The Xilinx projects use a BSP that do not allow the start up code to be
        altered easily.  Therefore the vector table used by FreeRTOS is defined in
        FreeRTOS_asm_vectors.S, which is part of this project.  Switch to use the
        FreeRTOS vector table. */
        vPortInstallFreeRTOSVectorTable();

        /* Initialise UART for use with QEMU. */
        XUartPs_ResetHw( 0xE0000000 );
        XUartPs_WriteReg(0xE0000000, XUARTPS_CR_OFFSET,
                                ((u32)XUARTPS_CR_RX_DIS | (u32)XUARTPS_CR_TX_EN |
                                                (u32)XUARTPS_CR_STOPBRK));
}

void vInitialiseTimerForRunTimeStats( void )
{
XScuWdt_Config *pxWatchDogInstance;
uint32_t ulValue;
const uint32_t ulMaxDivisor = 0xff, ulDivisorShift = 0x08;

         pxWatchDogInstance = XScuWdt_LookupConfig( XPAR_SCUWDT_0_DEVICE_ID );
         XScuWdt_CfgInitialize( &xWatchDogInstance, pxWatchDogInstance, pxWatchDogInstance->BaseAddr );

         ulValue = XScuWdt_GetControlReg( &xWatchDogInstance );
         ulValue |= ulMaxDivisor << ulDivisorShift;
         XScuWdt_SetControlReg( &xWatchDogInstance, ulValue );

         XScuWdt_LoadWdt( &xWatchDogInstance, UINT_MAX );
         XScuWdt_SetTimerMode( &xWatchDogInstance );
         XScuWdt_Start( &xWatchDogInstance );
}

void vApplicationGetIdleTaskMemory( StaticTask_t **ppxIdleTaskTCBBuffer, StackType_t **ppxIdleTaskStackBuffer, uint32_t *pulIdleTaskStackSize )
{
/* If the buffers to be provided to the Idle task are declared inside this
function then they must be declared static - otherwise they will be allocated on
the stack and so not exists after this function exits. */
static StaticTask_t xIdleTaskTCB;
static StackType_t uxIdleTaskStack[ configMINIMAL_STACK_SIZE ];

        /* Pass out a pointer to the StaticTask_t structure in which the Idle task's
        state will be stored. */
        *ppxIdleTaskTCBBuffer = &xIdleTaskTCB;

        /* Pass out the array that will be used as the Idle task's stack. */
        *ppxIdleTaskStackBuffer = uxIdleTaskStack;

        /* Pass out the size of the array pointed to by *ppxIdleTaskStackBuffer.
        Note that, as the array is necessarily of type StackType_t,
        configMINIMAL_STACK_SIZE is specified in words, not bytes. */
        *pulIdleTaskStackSize = configMINIMAL_STACK_SIZE;
}

void vApplicationTickHook( void )
{
}
/*-----------------------------------------------------------*/

void vApplicationMallocFailedHook( void )
{
        /* Called if a call to pvPortMalloc() fails because there is insufficient
        free memory available in the FreeRTOS heap.  pvPortMalloc() is called
        internally by FreeRTOS API functions that create tasks, queues, software
        timers, and semaphores.  The size of the FreeRTOS heap is set by the
        configTOTAL_HEAP_SIZE configuration constant in FreeRTOSConfig.h. */
        taskDISABLE_INTERRUPTS();
        for( ;; );
}
/*-----------------------------------------------------------*/

void vApplicationStackOverflowHook( TaskHandle_t pxTask, char *pcTaskName )
{
        ( void ) pcTaskName;
        ( void ) pxTask;

        /* Run time stack overflow checking is performed if
        configCHECK_FOR_STACK_OVERFLOW is defined to 1 or 2.  This hook
        function is called if a stack overflow is detected. */
        taskDISABLE_INTERRUPTS();
        for( ;; );
}
/*-----------------------------------------------------------*/

void vApplicationIdleHook( void )
{
volatile size_t xFreeHeapSpace, xMinimumEverFreeHeapSpace;

        /* This is just a trivial example of an idle hook.  It is called on each
        cycle of the idle task.  It must *NOT* attempt to block.  In this case the
        idle task just queries the amount of FreeRTOS heap that remains.  See the
        memory management section on the http://www.FreeRTOS.org web site for memory
        management options.  If there is a lot of heap memory free then the
        configTOTAL_HEAP_SIZE value in FreeRTOSConfig.h can be reduced to free up
        RAM. */
        xFreeHeapSpace = xPortGetFreeHeapSize();
        xMinimumEverFreeHeapSpace = xPortGetMinimumEverFreeHeapSize();

        /* Remove compiler warning about xFreeHeapSpace being set but never used. */
        ( void ) xFreeHeapSpace;
        ( void ) xMinimumEverFreeHeapSpace;
}

/* configUSE_STATIC_ALLOCATION and configUSE_TIMERS are both set to 1, so the
application must provide an implementation of vApplicationGetTimerTaskMemory()
to provide the memory that is used by the Timer service task. */
void vApplicationGetTimerTaskMemory( StaticTask_t **ppxTimerTaskTCBBuffer, StackType_t **ppxTimerTaskStackBuffer, uint32_t *pulTimerTaskStackSize )
{
/* If the buffers to be provided to the Timer task are declared inside this
function then they must be declared static - otherwise they will be allocated on
the stack and so not exists after this function exits. */
static StaticTask_t xTimerTaskTCB;
static StackType_t uxTimerTaskStack[ configTIMER_TASK_STACK_DEPTH ];

        /* Pass out a pointer to the StaticTask_t structure in which the Timer
        task's state will be stored. */
        *ppxTimerTaskTCBBuffer = &xTimerTaskTCB;

        /* Pass out the array that will be used as the Timer task's stack. */
        *ppxTimerTaskStackBuffer = uxTimerTaskStack;

        /* Pass out the size of the array pointed to by *ppxTimerTaskStackBuffer.
        Note that, as the array is necessarily of type StackType_t,
        configMINIMAL_STACK_SIZE is specified in words, not bytes. */
        *pulTimerTaskStackSize = configTIMER_TASK_STACK_DEPTH;
}

void vAssertCalled( const char * pcFile, unsigned long ulLine )
{
volatile unsigned long ul = 0;

        /* Print to UART1 (our visible UART) instead of UART0 */
        uart_puts("\n*** ASSERTION FAILED ***\r\n");
        uart_puts(pcFile);
        uart_puts(":");
        uart_puts_int((int)ulLine);
        uart_puts("\r\n");

        taskENTER_CRITICAL();
        {
                /* Set ul to a non-zero value using the debugger to step out of this
                function. */
                while( ul == 0 )
                {
                        portNOP();
                }
        }
        taskEXIT_CRITICAL();
}

int main(void){
 char c[32];
 volatile int i;

// prvSetupHardware();

 // Skip init_platform() for now - just test UART directly
 Usart1_Init(); // inits clock as well
 Led_Init();
 Led_Hi1();
 uart_puts("\nUART test\r\n");
 // Test BSS zeroing right after UART init
 extern uint32_t __bss_start, __bss_end;
 uart_puts("BSS full check...");
 int bss_ok = 1;
 int first_bad_offset = -1;
 for (uint32_t* p = (uint32_t*)&__bss_start; p < (uint32_t*)&__bss_end; p++) {
   if (*p != 0) {
     bss_ok = 0;
     if (first_bad_offset == -1) first_bad_offset = (int)((p - (uint32_t*)&__bss_start) / 4);
     break;
   }
 }
 if (bss_ok) uart_puts(" BSS ALL ZERO\r\n");
 else { uart_puts(" BSS NOT ALL ZERO, first bad at word "); uart_puts_int(first_bad_offset); uart_puts("\r\n"); }
 // Test DDR access
 volatile uint32_t* ddr_test = (volatile uint32_t*)0x100000;
 *ddr_test = 0x12345678;
 if (*ddr_test == 0x12345678) uart_puts("DDR OK\r\n");
 else uart_puts("DDR FAIL\r\n");
 // Test malloc
 void* p = pvPortMalloc(100);
 if (p) uart_puts("malloc OK\r\n");
 else uart_puts("malloc FAIL\r\n");
 // Test GIC access
 volatile uint32_t* gic_cpu = (volatile uint32_t*)0xF8F00100;
 uint32_t gic_val = *gic_cpu;
 uart_puts("\nGIC OK\r\n");
 // Test prvInitialiseNewTask manually
 uart_puts("test1...\r\n");
 void* stack = pvPortMalloc(64*4);
 uart_puts("test2...\r\n");
 void* tcb = pvPortMalloc(92);
 uart_puts("test3...\r\n");
 uart_puts("before xTaskCreate\r\n");
 // Test multiple mallocs
 void* p1 = pvPortMalloc(256);
 uart_puts("p1 OK\r\n");
 void* p2 = pvPortMalloc(92);
 uart_puts("p2 OK\r\n");
 void* p3 = pvPortMalloc(256);
 uart_puts("p3 OK\r\n");
 void* p4 = pvPortMalloc(92);
 uart_puts("p4 OK\r\n");
 // Test memset
 memset(p4, 0, 92);
 uart_puts("memset OK\r\n");
 // Test GIC write
 volatile uint32_t* gic_iccpmr = (volatile uint32_t*)0xF8F00104;
 uint32_t old_val = *gic_iccpmr;
 *gic_iccpmr = 0x90;
 uint32_t new_val = *gic_iccpmr;
 *gic_iccpmr = old_val;
 uart_puts("GIC write OK\r\n");
 uart_puts("calling xTaskCreate...\r\n");
 BaseType_t r;
 r = xTaskCreate(vLedsFloat, "test", 128, NULL, 1, NULL);
 uart_puts("xTaskCreate returned: ");
 uart_puts_int((int)r);
 uart_puts("\r\n");
 // Blink LED based on result
 for(int i = 0; i < 20; i++) {
   if (r == pdPASS) { if (i%2) Led_Hi1(); else Led_Lo1(); }
   else { if (i%2) Led_Lo1(); else Led_Hi1(); }
   for(int j = 0; j < 200000; j++);
 }
 uart_puts("after xTaskCreate\r\n");

 uart_puts("A");
 if (!(pdPASS == xTaskCreate( vLedsFloat, (signed char*) "LedFloat", 128,NULL,1,NULL ))) goto hell;
 uart_puts("B");
 if (!(pdPASS == xTaskCreate( vLedsFlash, (signed char*) "LedFlash", 128,NULL,2,NULL ))) goto hell;
 uart_puts("C");
 if (!(pdPASS == xTaskCreate( vPrintUart, (signed char*) "Uart",     128,NULL,3,NULL ))) goto hell;
 uart_puts("D");

 sprintf(c,"\nstarting scheduler...\r\n");
 uart_puts(c);
 vTaskStartScheduler();
hell:              // should never be reached
	while(1);
    return 0;
}

void vLedsFloat(void* dummy)
{while(1){
  Led_Hi1();
  vTaskDelay(120/portTICK_RATE_MS);
  Led_Lo1();
  vTaskDelay(120/portTICK_RATE_MS);
 }
}

void vLedsFlash(void* dummy)
{while(1){
  Led_Hi2();
  vTaskDelay(301/portTICK_RATE_MS);
  Led_Lo2();
  vTaskDelay(301/portTICK_RATE_MS);
 }
}

/* Writes each 500 ms */
void vPrintUart(void* dummy)
{char c[32];
 portTickType last_wakeup_time;
 last_wakeup_time = xTaskGetTickCount();
 while(1){sprintf(c,"\nHello World\r\n");
          uart_puts(c);
          //uart_puts("\nHello World\r\n");
//#define configUSE_TRACE_FACILITY        1
//#define configUSE_STATS_FORMATTING_FUNCTIONS    1
          //vTaskList(c);
          //uart_puts(c);
          //uart_putc('0');
          //uart_putc('\r');
          //uart_putc('\n');
	  vTaskDelayUntil(&last_wakeup_time, 500/portTICK_RATE_MS);
	}
}

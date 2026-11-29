/**
 * \file Cpu2_Main.c
 * \brief Core 2 - UART + Ethernet telemetry (STM-driven monitor, UDP)
 */
#include "Ifx_Types.h"
#include "Ifx_Cfg.h"
#include "IfxCpu.h"
#include "IfxWtu.h"

#include "ASCLIN_UART.h"
#include "Eth_Core.h"
#include "Stm_Monitor.h"
#include "GPIO_LED_Button.h"

extern IfxCpu_syncEvent g_cpuSyncEvent;
extern volatile boolean g_cpu0InitDone;

void core2_main (void)
{
    IfxWtu_disableCpuWatchdog(IfxWtu_getCpuWatchdogPassword());
    IfxCpu_waitEvent(&g_cpuSyncEvent, 1);

    while (g_cpu0InitDone == FALSE)
    {
    }

    init_ASCLIN_UART();         // Baudrate: 576000 bps

    /*=== Initialize Ethernet ===*/
    Eth_Core2_Config ethCfg;
    Eth_Core2_getDefaultConfig(&ethCfg);    // MCU 192.168.178.10 -> PC 192.168.178.100, UDP 9870

    if (Eth_Core2_init(&ethCfg) == FALSE)
    {
        sendUART("ETH FAIL\r\n", 10);
    }

    initLED();

    IfxCpu_enableInterrupts();

    StmMonitor_init();

    /* Everything else runs in the STM monitor ISR */
    while (1)
    {
    }
}

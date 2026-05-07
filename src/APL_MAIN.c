/******************************************************************************
 * FILE    : APL_MAIN.c
 * PURPOSE : FreeRTOS application entry point - matches Xilinx Echo Server pattern.
 *           Uses sys_thread_new() and starts xemacif_input_thread.
 ******************************************************************************/

#include <stdio.h>
#include "xparameters.h"
#include "netif/xadapter.h"
#include "platform_config.h"
#include "xil_printf.h"
#include "lwip/init.h"
#include "lwip/sockets.h"

#include "FreeRTOS.h"
#include "task.h"

#include "API_PCFG.h"
#include "API_TYPS.h"
#include "APL_TCPS.h"
#include "APL_CMDH.h"
#include "APL_LOGT.h"

/* External reference to Xilinx input thread */
extern void xemacif_input_thread(struct netif *netif);

/* Thread priorities (Xilinx uses these defaults) */
#define D_MAIN_THREAD_PRIO      (tskIDLE_PRIORITY + 1)
#define D_NET_THREAD_PRIO       (tskIDLE_PRIORITY + 2)
#define D_APP_THREAD_PRIO       (tskIDLE_PRIORITY + 3)

/* Stack sizes (match Echo Server: 1024 words = 4KB) */
#define D_THREAD_STACKSIZE      4096u   /* 1024 words * 4 bytes */

/* Network interface */
static struct netif gsNetif;
struct netif *gspEchoNetif = &gsNetif;

/* Forward declarations */
static void APL_MAIN_NetworkThread(void *pvParam);
static void APL_MAIN_InitThread(void *pvParam);

/* ─────────────────────────────────────────────────────────────────────────── */
int main(void)
{
    /* Caches enabled by platform_init in BSP, or enable here if needed */
    Xil_ICacheEnable();
    Xil_DCacheEnable();

    /* Start main initialization thread using Xilinx wrapper */
    sys_thread_new("main_thrd", (void (*)(void *))APL_MAIN_InitThread, 0,
                   D_THREAD_STACKSIZE,
                   D_MAIN_THREAD_PRIO);

    vTaskStartScheduler();

    while (1)
    {
        /* Should never reach here */
    }

    return 0;
}

/* ── Main initialization thread ──────────────────────────────────────────── */
static void APL_MAIN_InitThread(void *pvParam)
{
    (void)pvParam;

    /* Initialize lwIP (required before any network operations) */
    lwip_init();

    /* Start network interface thread */
    sys_thread_new("NW_THRD", (void (*)(void *))APL_MAIN_NetworkThread, NULL,
                   D_THREAD_STACKSIZE,
                   D_NET_THREAD_PRIO);

    /* Delete this init thread - work continues in NetworkThread */
    vTaskDelete(NULL);
}

/* ── Network thread: sets up interface and starts input/processing threads ─ */
/* ── Network thread: sets up interface and starts input/processing threads ─ */
static void APL_MAIN_NetworkThread(void *pvParam)
{
    struct netif *netif = &gsNetif;
    ip_addr_t locIpAddr, locNetmask, locGw;
    U8 mac_ethernet_address[] = { D_MAC_BYTE0, D_MAC_BYTE1, D_MAC_BYTE2,
                                  D_MAC_BYTE3, D_MAC_BYTE4, D_MAC_BYTE5 };

    (void)pvParam;

    xil_printf("\r\n========================================\r\n");
    xil_printf("  Ayar Labs Validation Platform\r\n");
    xil_printf("  ZedBoard -- Milestone 1+2\r\n");
    xil_printf("========================================\r\n\r\n");

    /* Static IP configuration */
    IP4_ADDR(&locIpAddr,  D_IP_ADDR0, D_IP_ADDR1, D_IP_ADDR2, D_IP_ADDR3);
    IP4_ADDR(&locNetmask, D_NETMASK0, D_NETMASK1, D_NETMASK2, D_NETMASK3);
    IP4_ADDR(&locGw,      D_GW_ADDR0, D_GW_ADDR1, D_GW_ADDR2, D_GW_ADDR3);

    /* Add network interface */
    if (!xemac_add(netif, &locIpAddr, &locNetmask, &locGw,
                   mac_ethernet_address, D_EMAC_BASEADDR))
    {
        xil_printf("Error adding N/W interface\r\n");
        return;
    }

    netif_set_default(netif);
    netif_set_up(netif);

    xil_printf("Waiting for Ethernet link...\r\n");
    while (!netif_is_link_up(netif))
    {
        vTaskDelay(pdMS_TO_TICKS(200u));
    }

    xil_printf("Board IP: %d.%d.%d.%d\r\n",
               ip4_addr1(&netif->ip_addr),
               ip4_addr2(&netif->ip_addr),
               ip4_addr3(&netif->ip_addr),
               ip4_addr4(&netif->ip_addr));

    /* CRITICAL: Start packet receive thread */
    sys_thread_new("xemacif_input_thread",
                   (void (*)(void *))xemacif_input_thread,
                   netif,
                   D_THREAD_STACKSIZE,
                   D_NET_THREAD_PRIO);

    /* Initialize DAL layer FIRST (before tasks that use it) */
    (void)DAL_FWST_Init((U8 *)D_STAGING_BASE, D_STAGING_MAX_SIZE);

    /* Now create application tasks */
    APL_LOGT_Create();
    APL_CMDH_Create();

    /* Start TCP server */
    sys_thread_new("TcpS", (void (*)(void *))APL_TCPS_ThreadEntry, 0,
                   D_THREAD_STACKSIZE,
                   D_APP_THREAD_PRIO);

    xil_printf("All tasks started\r\n");
    vTaskDelete(NULL);
}

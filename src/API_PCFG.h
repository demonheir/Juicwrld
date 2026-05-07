/******************************************************************************
 * FILE    : API_PCFG.h
 * PURPOSE : Platform configuration constants.
 *           Change these when porting ZedBoard -> KR260.
 *           Coding Guidelines Sections 2.2 (D_ macros), 2.3 (typed const)
 ******************************************************************************/

#ifndef API_PCFG_H
#define API_PCFG_H

#include "API_TYPS.h"
#include "xparameters.h"


#define D_IP_ADDR0             192u
#define D_IP_ADDR1             168u
#define D_IP_ADDR2             1u
#define D_IP_ADDR3             10u

#define D_NETMASK0             255u
#define D_NETMASK1             255u
#define D_NETMASK2             255u
#define D_NETMASK3             0u

#define D_GW_ADDR0             192u
#define D_GW_ADDR1             168u
#define D_GW_ADDR2             1u
#define D_GW_ADDR3             1u

#define D_TCP_PORT             8080u

#define D_MAC_BYTE0            0x00u
#define D_MAC_BYTE1            0x0Au
#define D_MAC_BYTE2            0x35u
#define D_MAC_BYTE3            0x00u
#define D_MAC_BYTE4            0x01u
#define D_MAC_BYTE5            0x02u

/* ── EMAC base address ───────────────────────────────────────────────────── */
#ifdef XPAR_XEMACPS_0_BASEADDR
    #define D_EMAC_BASEADDR    XPAR_XEMACPS_0_BASEADDR
#else
    #define D_EMAC_BASEADDR    0xE000B000ul
#endif

/* ── DDR staging area for firmware upload ────────────────────────────────── *
 * ZedBoard DDR3: 0x00000000 - 0x1FFFFFFF (512 MB)
 * Upper 64 MB reserved for FW staging: 0x1C000000 - 0x1FFFFFFF
 * KR260 DDR4: adjust D_STAGING_BASE to 0x40000000 or similar
 * ──────────────────────────────────────────────────────────────────────────── */
#define D_STAGING_BASE         0x1C000000ul
#define D_STAGING_MAX_SIZE     (64ul * 1024ul * 1024ul)
#define D_FW_CHUNK_SIZE        4096u

/* ── FreeRTOS task priorities ────────────────────────────────────────────── */
#define D_TCP_SERVER_PRIO      (tskIDLE_PRIORITY + 3u)
#define D_CMD_HANDLER_PRIO     (tskIDLE_PRIORITY + 4u)
#define D_LOG_TASK_PRIO        (tskIDLE_PRIORITY + 1u)

/* ── FreeRTOS task stack sizes (words) ───────────────────────────────────── */
#define D_TCP_SERVER_STACK     2048u
#define D_CMD_HANDLER_STACK    2048u
#define D_LOG_TASK_STACK       1024u

/* ── RX buffer size ──────────────────────────────────────────────────────── */
#define D_RX_BUF_SIZE          8192u

/* ── Command queue depth ─────────────────────────────────────────────────── */
#define D_CMD_QUEUE_DEPTH      4u

/* ── Log queue depth ─────────────────────────────────────────────────────── */
#define D_LOG_QUEUE_DEPTH      32u

/* ── Max payload in a command message ────────────────────────────────────── */
#define D_CMD_MSG_SMALL_PAYLOAD  32u

/* ── Response buffer size ────────────────────────────────────────────────── */
#define D_RESP_BUF_SIZE        256u

#endif /* API_PCFG_H */

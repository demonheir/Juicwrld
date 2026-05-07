/******************************************************************************
 * FILE    : APL_CMDH.h
 * PURPOSE : Command handler task — dispatches parsed Ayar Protocol frames.
 *           Public API only (Section 5.2).
 ******************************************************************************/

#ifndef APL_CMDH_H
#define APL_CMDH_H

#include "API_TYPS.h"
#include "API_PROT.h"
#include "API_PCFG.h"
#include "FreeRTOS.h"
#include "queue.h"

/* ── Command message structure ───────────────────────────────────────────── */
typedef struct
{
    S32  s32SockFd;
    U8   u8Cmd;
    U8   u8Seq;
    API_PROT_Frame_t stFrame;
    U16  u16PayLen;                       /* Actual length of au8Payload used */
    U8   au8Payload[D_CMD_MSG_SMALL_PAYLOAD]; /* Small metadata buffer */
} APL_CMDH_Msg_t;

/**
 * @brief  Create the command handler task and its queue.
 */
void APL_CMDH_Create(void);

/**
 * @brief  Get the command queue handle (TCP task posts here).
 * @return Queue handle.
 */
QueueHandle_t APL_CMDH_GetQueue(void);

#endif /* APL_CMDH_H */

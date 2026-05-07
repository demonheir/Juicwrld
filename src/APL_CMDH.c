/******************************************************************************
 * FILE    : APL_CMDH.c
 * PURPOSE : Command handler task — processes Ayar Protocol commands.
 ******************************************************************************/

#include "APL_CMDH.h"
#include "API_PROT.h"
#include "API_ERRC.h"
#include "DAL_FWST.h"
#include "APL_LOGT.h"
#include "API_PCFG.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "lwip/sockets.h"
#include "xil_printf.h"
#include <string.h>

/* ── Module static state (Section 4.1) ───────────────────────────────────── */
static QueueHandle_t gsCmdQueue = (QueueHandle_t)0;

/* ── Send response via socket (private helper) ───────────────────────────── */
static void APL_CMDH_SendResponse(S32 paramSockFd, U8 paramCmd, U8 paramSeq,
                                  const U8 *paramPayload, U32 paramPayLen)
{
    U8      locBuf[D_RESP_BUF_SIZE + D_CMD_MSG_SMALL_PAYLOAD];
    U32     locLen = 0u;
    EStatus locRc  = E_STATUS_OK;
    S32     locSent = 0;

    locRc = API_PROT_BuildResponse(locBuf, (U32)sizeof(locBuf),
                                   paramCmd, paramSeq,
                                   paramPayload, paramPayLen,
                                   &locLen);

    if (locRc == E_STATUS_OK)
    {
        locSent = lwip_send(paramSockFd, locBuf, (size_t)locLen, 0);
        if (locSent <= 0)
        {
            APL_LOGT_Submit(E_LOG_ERROR, E_LOG_CAT_NETWORK,
                            D_MAKE_ERR_APP(E_STATUS_FUNC_ERROR),
                            "send failed");
        }
    }
}

/* ── Send simple ACK (private helper) ────────────────────────────────────── */
static void APL_CMDH_SendAck(S32 paramSockFd, U8 paramCmd, U8 paramSeq)
{
    APL_CMDH_SendResponse(paramSockFd, paramCmd, paramSeq,
                          (const U8 *)0, 0u);
}

/* ── Send ACK with 1-byte status (private helper) ────────────────────────── */
static void APL_CMDH_SendStatusResp(S32 paramSockFd, U8 paramCmd,
                                    U8 paramSeq, U8 paramStatus)
{
    APL_CMDH_SendResponse(paramSockFd, paramCmd, paramSeq,
                          &paramStatus, 1u);
}

/* ── Process FW_END command (private helper) ─────────────────────────────── */
static void APL_CMDH_HandleFwEnd(const APL_CMDH_Msg_t *paramMsg)
{
    U32     locRepChunks = 0u;
    U32     locRepBytes  = 0u;
    EStatus locRc        = E_STATUS_OK;
    const U8 *locPay     = paramMsg->au8Payload;

    if (paramMsg->u16PayLen < 8u)
    {
        APL_CMDH_SendStatusResp(paramMsg->s32SockFd,
                                paramMsg->u8Cmd,
                                paramMsg->u8Seq,
                                D_RESP_STATUS_ERR);
    }
    else
    {
        locRepChunks = ((U32)locPay[0] << 24u) | ((U32)locPay[1] << 16u)
                     | ((U32)locPay[2] <<  8u) | ((U32)locPay[3]);
        locRepBytes  = ((U32)locPay[4] << 24u) | ((U32)locPay[5] << 16u)
                     | ((U32)locPay[6] <<  8u) | ((U32)locPay[7]);

        locRc = DAL_FWST_End(locRepChunks, locRepBytes);

        if (locRc == E_STATUS_OK)
        {
            APL_CMDH_SendStatusResp(paramMsg->s32SockFd,
                                    paramMsg->u8Cmd,
                                    paramMsg->u8Seq,
                                    D_RESP_STATUS_OK);
        }
        else
        {
            APL_CMDH_SendStatusResp(paramMsg->s32SockFd,
                                    paramMsg->u8Cmd,
                                    paramMsg->u8Seq,
                                    D_RESP_STATUS_ERR);
        }
    }
}

/* ── Process one command (private) ───────────────────────────────────────── */
static void APL_CMDH_ProcessCommand(const APL_CMDH_Msg_t *paramMsg)
{
    S32 locFd  = paramMsg->s32SockFd;
    U8  locCmd = paramMsg->u8Cmd;
    U8  locSeq = paramMsg->u8Seq;

    switch (locCmd)
    {
        case D_CMD_PING:
        {
            APL_LOGT_Submit(E_LOG_INFO, E_LOG_CAT_SYSTEM, 0u, "PING");
            APL_CMDH_SendAck(locFd, locCmd, locSeq);
            break;
        }

        case D_CMD_STATUS:
        {
            U8 locStatusPay[8];
            U32 locWritten = 0u;
            U32 locTotalSz = 0u;

            locStatusPay[0] = (U8)DAL_FWST_GetState();
            locWritten = DAL_FWST_GetBytesWritten();
            locStatusPay[1] = (U8)((locWritten >> 24u) & 0xFFu);
            locStatusPay[2] = (U8)((locWritten >> 16u) & 0xFFu);
            locStatusPay[3] = (U8)((locWritten >>  8u) & 0xFFu);
            locStatusPay[4] = (U8)( locWritten         & 0xFFu);
            locTotalSz = DAL_FWST_GetTotalSize();
            locStatusPay[5] = (U8)((locTotalSz >> 16u) & 0xFFu);
            locStatusPay[6] = (U8)((locTotalSz >>  8u) & 0xFFu);
            locStatusPay[7] = (U8)( locTotalSz         & 0xFFu);

            APL_LOGT_Submit(E_LOG_INFO, E_LOG_CAT_SYSTEM, 0u, "STATUS");
            APL_CMDH_SendResponse(locFd, locCmd, locSeq,
                                  locStatusPay, 8u);
            break;
        }

        case D_CMD_ABORT:
        {
            APL_LOGT_Submit(E_LOG_INFO, E_LOG_CAT_SYSTEM, 0u, "ABORT");
            DAL_FWST_Abort();
            APL_CMDH_SendAck(locFd, locCmd, locSeq);
            break;
        }

        case D_CMD_FW_END:
        {
            APL_CMDH_HandleFwEnd(paramMsg);
            break;
        }

        case D_CMD_FW_PROGRAM:
        {
            APL_LOGT_Submit(E_LOG_INFO, E_LOG_CAT_FW_STAGE, 0u,
                            "FW_PROGRAM placeholder");
            APL_CMDH_SendStatusResp(locFd, locCmd, locSeq,
                                    D_RESP_STATUS_OK);
            break;
        }

        case D_CMD_FW_VERIFY:
        {
            APL_LOGT_Submit(E_LOG_INFO, E_LOG_CAT_FW_STAGE, 0u,
                            "FW_VERIFY placeholder");
            APL_CMDH_SendStatusResp(locFd, locCmd, locSeq,
                                    D_RESP_STATUS_OK);
            break;
        }

        case D_CMD_SPI_READ:    /* fall through — Milestone 3+ */
        case D_CMD_SPI_WRITE:
        case D_CMD_SPI_ERASE:
        {
            APL_LOGT_Submit(E_LOG_INFO, E_LOG_CAT_SPI, 0u,
                            "SPI placeholder");
            APL_CMDH_SendAck(locFd, locCmd, locSeq);
            break;
        }

        case D_CMD_I2C_READ:    /* fall through — Milestone 6 */
        case D_CMD_I2C_WRITE:
        case D_CMD_I2C_CFG_DIR:
        {
            APL_LOGT_Submit(E_LOG_INFO, E_LOG_CAT_I2C, 0u,
                            "I2C placeholder");
            APL_CMDH_SendAck(locFd, locCmd, locSeq);
            break;
        }

        case D_CMD_PMBUS_READ:  /* fall through — Milestone 7 */
        case D_CMD_PMBUS_WRITE:
        case D_CMD_PMBUS_DUMP:
        {
            APL_LOGT_Submit(E_LOG_INFO, E_LOG_CAT_PMBUS, 0u,
                            "PMBus placeholder");
            APL_CMDH_SendAck(locFd, locCmd, locSeq);
            break;
        }

        default:
        {
            /* Log which command was unknown for debugging */
            char locDbgBuf[32];
            (void)sprintf(locDbgBuf, "Unknown cmd=0x%02X", locCmd);
            APL_LOGT_Submit(E_LOG_WARN, E_LOG_CAT_PROTOCOL, 0u, locDbgBuf);
            APL_CMDH_SendAck(locFd, locCmd, locSeq);
            break;
        }
    }
}

/* ── Command handler task (private) ──────────────────────────────────────── */
static void APL_CMDH_TaskFunc(void *pvParameters)
{
    APL_CMDH_Msg_t locMsg;

    (void)pvParameters;

    APL_LOGT_Submit(E_LOG_INFO, E_LOG_CAT_SYSTEM, 0u,
                    "CMD handler started");

    for (;;)
    {
        if (xQueueReceive(gsCmdQueue, &locMsg, portMAX_DELAY) == pdTRUE)
        {
            APL_CMDH_ProcessCommand(&locMsg);
        }
    }
}

/* ─────────────────────────────────────────────────────────────────────────── */
void APL_CMDH_Create(void)
{
    gsCmdQueue = xQueueCreate(D_CMD_QUEUE_DEPTH, sizeof(APL_CMDH_Msg_t));
    configASSERT(gsCmdQueue != (QueueHandle_t)0);

    (void)xTaskCreate(APL_CMDH_TaskFunc, "CmdH",
                      D_CMD_HANDLER_STACK, (void *)0,
                      D_CMD_HANDLER_PRIO, (TaskHandle_t *)0);
}

/* ─────────────────────────────────────────────────────────────────────────── */
QueueHandle_t APL_CMDH_GetQueue(void)
{
    return gsCmdQueue;
}

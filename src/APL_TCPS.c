/******************************************************************************
 * FILE    : APL_TCPS.c
 * PURPOSE : lwIP SOCKET API TCP server — receives Ayar Protocol frames.
 *           CRITICAL: FW_DATA is handled directly (writes to DDR, ACKs immediately).
 *           Other commands are queued to APL_CMDH.
 ******************************************************************************/

#include "APL_TCPS.h"
#include "APL_CMDH.h"
#include "API_PROT.h"
#include "APL_LOGT.h"
#include "API_ERRC.h"
#include "API_PCFG.h"
#include "DAL_FWST.h"
#include "FreeRTOS.h"
#include "task.h"
#include "lwip/sockets.h"
#include "xil_printf.h"
#include <string.h>

/* ── Max frame sanity limit ──────────────────────────────────────────────── */
#define D_MAX_FRAME_SIZE  (D_FW_CHUNK_SIZE + D_MIN_FRAME_SIZE + 16u)

/* ── Static RX buffer ────────────────────────────────────────────────────── */
static U8 gsau8RxBuf[D_RX_BUF_SIZE];

/* ── Direct ACK sender (private) ─────────────────────────────────────────── */
static void APL_TCPS_SendDirectAck(S32 paramSockFd, U8 paramCmd, U8 paramSeq)
{
    U8      locBuf[D_RESP_BUF_SIZE];
    U32     locLen = 0u;
    EStatus locRc  = E_STATUS_OK;

    locRc = API_PROT_BuildResponse(locBuf, (U32)sizeof(locBuf),
                                   paramCmd, paramSeq,
                                   (const U8 *)0, 0u, &locLen);

    if (locRc == E_STATUS_OK)
    {
        (void)lwip_send(paramSockFd, locBuf, (size_t)locLen, 0);
    }
}

/* ── Handle FW_DATA directly (private) ─────────────────────────────────────
 * Writes directly to DDR staging, sends ACK immediately.
 * Does NOT use the command queue.
 * ─────────────────────────────────────────────────────────────────────────── */
static void APL_TCPS_HandleFwDataDirect(S32 paramSockFd,
                                        const API_PROT_Frame_t *paramFrame)
{
    U32     locChunkIdx = 0u;
    U32     locChunkLen = 0u;
    const U8 *locPay    = paramFrame->pu8Payload;
    EStatus locRc       = E_STATUS_OK;

    if (paramFrame->u32PayloadLen < 8u)
    {
        APL_LOGT_Submit(E_LOG_ERROR, E_LOG_CAT_FW_STAGE,
                        D_MAKE_ERR_APP(E_STATUS_OUT_OF_BOUNDS),
                        "FW_DATA direct: payload short");
        return; /* No ACK sent - let timeout trigger retry */
    }

    /* Parse chunk header (big-endian) */
    locChunkIdx = ((U32)locPay[0] << 24u) | ((U32)locPay[1] << 16u)
                | ((U32)locPay[2] <<  8u) | ((U32)locPay[3]);
    locChunkLen = ((U32)locPay[4] << 24u) | ((U32)locPay[5] << 16u)
                | ((U32)locPay[6] <<  8u) | ((U32)locPay[7]);

    /* Validate length consistency */
    if ((8u + locChunkLen) != paramFrame->u32PayloadLen)
    {
        APL_LOGT_Submit(E_LOG_ERROR, E_LOG_CAT_FW_STAGE,
                        D_MAKE_ERR_APP(E_STATUS_OUT_OF_BOUNDS),
                        "FW_DATA direct: length mismatch");
        return;
    }

    /* Write directly to DDR staging (DAL layer) */
    locRc = DAL_FWST_WriteChunk(locChunkIdx, &locPay[8], locChunkLen);

    if (locRc == E_STATUS_OK)
    {
        /* Send immediate ACK */
        APL_TCPS_SendDirectAck(paramSockFd, paramFrame->u8Command,
                               paramFrame->u8Sequence);
    }
    else
    {
        APL_LOGT_Submit(E_LOG_ERROR, E_LOG_CAT_FW_STAGE, (U32)locRc,
                        "FW_DATA direct: write failed");
    }
}
/* ── Handle FW_START directly (private) ────────────────────────────────────
 * Sets up staging state immediately, sends ACK.
 * Does NOT use the command queue.
 * ─────────────────────────────────────────────────────────────────────────── */
static void APL_TCPS_HandleFwStartDirect(S32 paramSockFd,
                                         const API_PROT_Frame_t *paramFrame)
{
    U32     locTotal   = 0u;
    U32     locChunk   = 0u;
    EStatus locRc      = E_STATUS_OK;
    const U8 *locPay   = paramFrame->pu8Payload;

    if (paramFrame->u32PayloadLen < 8u)
    {
        APL_LOGT_Submit(E_LOG_ERROR, E_LOG_CAT_FW_STAGE,
                        D_MAKE_ERR_APP(E_STATUS_OUT_OF_BOUNDS),
                        "FW_START direct: payload short");
        return; /* No ACK */
    }

    /* Parse payload (big-endian) */
    locTotal = ((U32)locPay[0] << 24u) | ((U32)locPay[1] << 16u)
             | ((U32)locPay[2] <<  8u) | ((U32)locPay[3]);
    locChunk = ((U32)locPay[4] << 24u) | ((U32)locPay[5] << 16u)
             | ((U32)locPay[6] <<  8u) | ((U32)locPay[7]);

    /* Call DAL directly */
    locRc = DAL_FWST_Start(locTotal, locChunk);

    if (locRc == E_STATUS_OK)
    {
        /* Send immediate ACK with status OK */
        U8 locStatus = D_RESP_STATUS_OK;
        APL_TCPS_SendDirectAck(paramSockFd, paramFrame->u8Command,
                               paramFrame->u8Sequence);
        /* Note: If you need to send payload with status, use SendResponse
           but for now simple ACK works */
    }
    else
    {
        APL_LOGT_Submit(E_LOG_ERROR, E_LOG_CAT_FW_STAGE, (U32)locRc,
                        "FW_START direct: start failed");
        /* Could send NACK here if needed */
    }
}
/* ── Handle one connected client (private) ───────────────────────────────── */
static void APL_TCPS_HandleClient(S32 paramClientFd)
{
    S32          locRxLen  = 0;
    S32          locN      = 0;
    QueueHandle_t locCmdQ  = APL_CMDH_GetQueue();
    U32          locFrameLen   = 0u;
    S32          locTotalNeed  = 0;
    EStatus      locParseRc    = E_STATUS_OK;

    APL_LOGT_Submit(E_LOG_INFO, E_LOG_CAT_NETWORK, 0u, "Client connected");

    for (;;)
    {
        /* Receive data */
        locN = lwip_recv(paramClientFd, &gsau8RxBuf[locRxLen],
                         (size_t)((S32)D_RX_BUF_SIZE - locRxLen), 0);

        if (locN <= 0)
        {
            APL_LOGT_Submit(E_LOG_INFO, E_LOG_CAT_NETWORK, 0u,
                            "Client disconnected");
            break;
        }

        locRxLen = locRxLen + locN;

        /* Extract complete frames */
        while (locRxLen >= (S32)D_TCP_PREFIX_SIZE)
        {
            locFrameLen = ((U32)gsau8RxBuf[0] << 24u)
                        | ((U32)gsau8RxBuf[1] << 16u)
                        | ((U32)gsau8RxBuf[2] <<  8u)
                        | ((U32)gsau8RxBuf[3]);

            if (locFrameLen > D_MAX_FRAME_SIZE)
            {
                APL_LOGT_Submit(E_LOG_ERROR, E_LOG_CAT_PROTOCOL,
                                D_MAKE_ERR_APP(E_STATUS_PROTOCOL),
                                "Bad frame_len, reset RX");
                locRxLen = 0;
                break;
            }

            locTotalNeed = (S32)(D_TCP_PREFIX_SIZE + locFrameLen);

            if (locRxLen < locTotalNeed)
            {
                break;  /* wait for more data */
            }

            /* Parse frame */
            API_PROT_Frame_t locParsed;
            (void)memset(&locParsed, 0, sizeof(locParsed));

            locParseRc = API_PROT_ParseFrame(&gsau8RxBuf[D_TCP_PREFIX_SIZE],
                                              locFrameLen, &locParsed);

            if (locParseRc == E_STATUS_OK)
            {
                /* ── CRITICAL: Handle FW_START and FW_DATA directly (no queue) ─── */
                if ((locParsed.u8Command == D_CMD_FW_START) ||
                    (locParsed.u8Command == D_CMD_FW_DATA))
                {
                    if (locParsed.u8Command == D_CMD_FW_START)
                    {
                        /* Handle FW_START directly */
                        APL_TCPS_HandleFwStartDirect(paramClientFd, &locParsed);
                    }
                    else /* D_CMD_FW_DATA */
                    {
                        /* Handle FW_DATA directly */
                        APL_TCPS_HandleFwDataDirect(paramClientFd, &locParsed);
                    }
                }
                else
                {
                    /* ── Queue small metadata commands ─────────────── */
                    APL_CMDH_Msg_t locMsg;
                    (void)memset(&locMsg, 0, sizeof(locMsg));
                    locMsg.s32SockFd = paramClientFd;
                    locMsg.u8Cmd     = locParsed.u8Command;
                    locMsg.u8Seq     = locParsed.u8Sequence;

                    /* Copy small payload (bounded) */
                    if ((locParsed.u32PayloadLen > 0u) &&
                        (locParsed.u32PayloadLen <= D_CMD_MSG_SMALL_PAYLOAD))
                    {
                        locMsg.u16PayLen = (U16)locParsed.u32PayloadLen;
                        (void)memcpy(locMsg.au8Payload,
                                     locParsed.pu8Payload,
                                     locParsed.u32PayloadLen);
                    }
                    else
                    {
                        locMsg.u16PayLen = 0u;
                    }

                    if (xQueueSend(locCmdQ, &locMsg,
                                   pdMS_TO_TICKS(100u)) != pdTRUE)
                    {
                        APL_LOGT_Submit(E_LOG_WARN, E_LOG_CAT_PROTOCOL,
                                        0u, "CMD queue full");
                    }
                }
            }
            else
            {
                APL_LOGT_Submit(E_LOG_ERROR, E_LOG_CAT_PROTOCOL,
                                (U32)locParseRc, "Frame parse error");
            }

            /* Consume processed bytes */
            locRxLen = locRxLen - locTotalNeed;
            if (locRxLen > 0)
            {
                (void)memmove(gsau8RxBuf,
                              &gsau8RxBuf[locTotalNeed],
                              (size_t)locRxLen);
            }
        }
    }

    (void)lwip_close(paramClientFd);
    APL_LOGT_Submit(E_LOG_INFO, E_LOG_CAT_NETWORK, 0u, "Socket closed");
}

/* ── TCP server task (private) ───────────────────────────────────────────── */
static void APL_TCPS_TaskFunc(void *pvParameters)
{
    S32                locListenFd  = -1;
    S32                locClientFd  = -1;
    struct sockaddr_in locAddr;
    struct sockaddr_in locClientAddr;
    socklen_t          locAddrLen   = 0u;
    S32                locOpt       = 1;

    (void)pvParameters;

    APL_LOGT_Submit(E_LOG_INFO, E_LOG_CAT_NETWORK, 0u,
                    "TCP server task started");

    locListenFd = lwip_socket(AF_INET, SOCK_STREAM, 0);
    if (locListenFd < 0)
    {
        APL_LOGT_Submit(E_LOG_ERROR, E_LOG_CAT_NETWORK,
                        D_MAKE_ERR_APP(E_STATUS_FUNC_ERROR),
                        "socket() failed");
        vTaskDelete((TaskHandle_t)0);
    }
    else
    {
        (void)lwip_setsockopt(locListenFd, SOL_SOCKET, SO_REUSEADDR,
                              &locOpt, sizeof(locOpt));

        (void)memset(&locAddr, 0, sizeof(locAddr));
        locAddr.sin_family      = AF_INET;
        locAddr.sin_port        = lwip_htons((U16)D_TCP_PORT);
        locAddr.sin_addr.s_addr = INADDR_ANY;

        if (lwip_bind(locListenFd,
                      (struct sockaddr *)&locAddr,
                      sizeof(locAddr)) < 0)
        {
            APL_LOGT_Submit(E_LOG_ERROR, E_LOG_CAT_NETWORK,
                            D_MAKE_ERR_APP(E_STATUS_FUNC_ERROR),
                            "bind() failed");
            (void)lwip_close(locListenFd);
            vTaskDelete((TaskHandle_t)0);
        }
        else if (lwip_listen(locListenFd, 1) < 0)
        {
            APL_LOGT_Submit(E_LOG_ERROR, E_LOG_CAT_NETWORK,
                            D_MAKE_ERR_APP(E_STATUS_FUNC_ERROR),
                            "listen() failed");
            (void)lwip_close(locListenFd);
            vTaskDelete((TaskHandle_t)0);
        }
        else
        {
            xil_printf("TCP server on port %u\r\n", D_TCP_PORT);

            for (;;)
            {
                locAddrLen  = sizeof(locClientAddr);
                locClientFd = lwip_accept(locListenFd,
                                          (struct sockaddr *)&locClientAddr,
                                          &locAddrLen);

                if (locClientFd >= 0)
                {
                    APL_TCPS_HandleClient(locClientFd);
                }
                else
                {
                    APL_LOGT_Submit(E_LOG_ERROR, E_LOG_CAT_NETWORK,
                                    D_MAKE_ERR_APP(E_STATUS_FUNC_ERROR),
                                    "accept() failed");
                    vTaskDelay(pdMS_TO_TICKS(1000u));
                }
            }
        }
    }
}

/* ── Public entry point for sys_thread_new ──────────────────────────────── */
void APL_TCPS_ThreadEntry(void *pvParam)
{
    (void)pvParam;
    APL_TCPS_TaskFunc(NULL);
}

/* ── Legacy create function (kept for compatibility) ─────────────────────── */
void APL_TCPS_Create(void)
{
    sys_thread_new("TcpS", (void (*)(void *))APL_TCPS_ThreadEntry, 0,
                   4096u,
                   tskIDLE_PRIORITY + 3u);
}

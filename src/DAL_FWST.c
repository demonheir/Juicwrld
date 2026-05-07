/******************************************************************************
 * FILE    : DAL_FWST.c
 * PURPOSE : Firmware staging to DDR with thread-safe mutex protection.
 ******************************************************************************/

#include "DAL_FWST.h"
#include "API_PCFG.h"
#include "xil_cache.h"
#include "xil_printf.h"
#include "FreeRTOS.h"
#include "semphr.h"
#include <string.h>

/* ── Module-static state (Section 4.1) ───────────────────────────────────── */
static volatile DAL_FWST_State_t  gsState          = E_FW_STAGE_IDLE;
static U32                        gsu32TotalSize   = 0u;
static U32                        gsu32Written     = 0u;
static U32                        gsu32ChunksRcvd  = 0u;
static U32                        gsu32ChunkSize   = 0u;
static U8                        *gspU8Buf         = (U8 *)0;
static U32                        gsu32MaxSize     = 0u;
static SemaphoreHandle_t          gsMutex          = NULL;

/* ── Helper: Lock mutex ──────────────────────────────────────────────────── */
static void DAL_FWST_Lock(void)
{
    if (gsMutex != NULL)
    {
        (void)xSemaphoreTake(gsMutex, portMAX_DELAY);
    }
}

/* ── Helper: Unlock mutex ────────────────────────────────────────────────── */
static void DAL_FWST_Unlock(void)
{
    if (gsMutex != NULL)
    {
        (void)xSemaphoreGive(gsMutex);
    }
}

/* ─────────────────────────────────────────────────────────────────────────── */
EStatus DAL_FWST_Init(U8 *pu8Buf, U32 u32MaxSize)
{
    EStatus locStatus = E_STATUS_OK;

    if (pu8Buf == (U8 *)0)
    {
        locStatus = E_STATUS_NULL_PTR;
    }
    else if (u32MaxSize == 0u)
    {
        locStatus = E_STATUS_NULL_PARAM;
    }
    else
    {
        gspU8Buf         = pu8Buf;
        gsu32MaxSize     = u32MaxSize;
        gsState          = E_FW_STAGE_IDLE;
        gsu32TotalSize   = 0u;
        gsu32Written     = 0u;
        gsu32ChunksRcvd  = 0u;
        gsu32ChunkSize   = 0u;

        /* Create mutex if not already created */
        if (gsMutex == NULL)
        {
            gsMutex = xSemaphoreCreateMutex();
        }
    }

    return locStatus;
}

/* ─────────────────────────────────────────────────────────────────────────── */
EStatus DAL_FWST_Start(U32 u32TotalSize, U32 u32ChunkSize)
{
    EStatus locStatus = E_STATUS_OK;

    DAL_FWST_Lock();

    if (u32TotalSize == 0u)
    {
        locStatus = E_STATUS_NULL_PARAM;
    }
    else if (u32TotalSize > gsu32MaxSize)
    {
        xil_printf("[DAL_FWST] Size %lu exceeds max %lu\r\n",
                   (unsigned long)u32TotalSize, (unsigned long)gsu32MaxSize);
        locStatus = E_STATUS_OUT_OF_BOUNDS;
    }
    else
    {
        gsu32TotalSize  = u32TotalSize;
        gsu32ChunkSize  = (u32ChunkSize > 0u) ? u32ChunkSize : D_FW_CHUNK_SIZE;
        gsu32Written    = 0u;
        gsu32ChunksRcvd = 0u;
        gsState         = E_FW_STAGE_RECEIVING;

        xil_printf("[DAL_FWST] START: %lu bytes, chunk=%lu\r\n",
                   (unsigned long)u32TotalSize,
                   (unsigned long)gsu32ChunkSize);
    }

    DAL_FWST_Unlock();

    return locStatus;
}

/* ─────────────────────────────────────────────────────────────────────────── */
EStatus DAL_FWST_WriteChunk(U32 u32ChunkIdx, const U8 *pu8Data,
                            U32 u32DataLen)
{
    EStatus locStatus = E_STATUS_OK;
    U32     locOffset = 0u;

    DAL_FWST_Lock();

    if (pu8Data == (const U8 *)0)
    {
        locStatus = E_STATUS_NULL_PTR;
    }
    else if (gsState != E_FW_STAGE_RECEIVING)
    {
        xil_printf("[DAL_FWST] ERROR: State=%d, expected RECEIVING(1)\r\n",
                   (int)gsState);
        locStatus = E_STATUS_STAGING;
    }
    else
    {
        locOffset = u32ChunkIdx * gsu32ChunkSize;

        if ((locOffset + u32DataLen) > gsu32MaxSize)
        {
            xil_printf("[DAL_FWST] Chunk %lu overflow\r\n",
                       (unsigned long)u32ChunkIdx);
            gsState = E_FW_STAGE_ERROR;
            locStatus = E_STATUS_OVERFLOW;
        }
        else
        {
            (void)memcpy(&gspU8Buf[locOffset], pu8Data, u32DataLen);
            gsu32Written    = gsu32Written + u32DataLen;
            gsu32ChunksRcvd = gsu32ChunksRcvd + 1u;

            /* Flush D-cache to commit data to DDR */
            Xil_DCacheFlushRange((UINTPTR)&gspU8Buf[locOffset], u32DataLen);

            xil_printf("[DAL_FWST] CHUNK %lu: %lu bytes (%lu/%lu)\r\n",
                       (unsigned long)u32ChunkIdx,
                       (unsigned long)u32DataLen,
                       (unsigned long)gsu32Written,
                       (unsigned long)gsu32TotalSize);
        }
    }

    DAL_FWST_Unlock();

    return locStatus;
}

/* ─────────────────────────────────────────────────────────────────────────── */
EStatus DAL_FWST_End(U32 u32RepChunks, U32 u32RepBytes)
{
    EStatus locStatus = E_STATUS_OK;

    (void)u32RepChunks;
    (void)u32RepBytes;

    DAL_FWST_Lock();

    xil_printf("[DAL_FWST] END: host reports %lu chunks, %lu bytes\r\n",
               (unsigned long)u32RepChunks, (unsigned long)u32RepBytes);

    if (gsu32Written != gsu32TotalSize)
    {
        xil_printf("[DAL_FWST] MISMATCH: staged %lu != expected %lu\r\n",
                   (unsigned long)gsu32Written,
                   (unsigned long)gsu32TotalSize);
        gsState   = E_FW_STAGE_ERROR;
        locStatus = E_STATUS_STAGING;
    }
    else
    {
        gsState = E_FW_STAGE_COMPLETE;
        xil_printf("[DAL_FWST] COMPLETE: %lu bytes OK\r\n",
                   (unsigned long)gsu32Written);
    }

    DAL_FWST_Unlock();

    return locStatus;
}

/* ─────────────────────────────────────────────────────────────────────────── */
void DAL_FWST_Abort(void)
{
    DAL_FWST_Lock();

    gsState          = E_FW_STAGE_IDLE;
    gsu32TotalSize   = 0u;
    gsu32Written     = 0u;
    gsu32ChunksRcvd  = 0u;
    xil_printf("[DAL_FWST] ABORTED\r\n");

    DAL_FWST_Unlock();
}

/* ─────────────────────────────────────────────────────────────────────────── */
DAL_FWST_State_t DAL_FWST_GetState(void)
{
    DAL_FWST_State_t locState;
    DAL_FWST_Lock();
    locState = gsState;
    DAL_FWST_Unlock();
    return locState;
}

/* ─────────────────────────────────────────────────────────────────────────── */
U32 DAL_FWST_GetBytesWritten(void)
{
    U32 locBytes;
    DAL_FWST_Lock();
    locBytes = gsu32Written;
    DAL_FWST_Unlock();
    return locBytes;
}

/* ─────────────────────────────────────────────────────────────────────────── */
U32 DAL_FWST_GetTotalSize(void)
{
    U32 locSize;
    DAL_FWST_Lock();
    locSize = gsu32TotalSize;
    DAL_FWST_Unlock();
    return locSize;
}

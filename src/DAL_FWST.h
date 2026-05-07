/******************************************************************************
 * FILE    : DAL_FWST.h
 * PURPOSE : Firmware staging to DDR — data abstraction layer.
 *           Public types, constants, and API prototypes only (Section 5.2).
 ******************************************************************************/

#ifndef DAL_FWST_H
#define DAL_FWST_H

#include "API_TYPS.h"

/* ── Staging state enumeration ───────────────────────────────────────────── */
typedef enum
{
    E_FW_STAGE_IDLE      = 0u,
    E_FW_STAGE_RECEIVING = 1u,
    E_FW_STAGE_COMPLETE  = 2u,
    E_FW_STAGE_ERROR     = 3u
} DAL_FWST_State_t;

/* ── Public API ──────────────────────────────────────────────────────────── */

/**
 * @brief  Initialize the firmware staging module.
 * @param  pu8Buf      Pointer to DDR staging buffer.
 * @param  u32MaxSize  Maximum staging area size in bytes.
 * @return E_STATUS_OK on success.
 */
EStatus DAL_FWST_Init(U8 *pu8Buf, U32 u32MaxSize);

/**
 * @brief  Start a new firmware upload session.
 * @param  u32TotalSize  Expected firmware size in bytes.
 * @param  u32ChunkSize  Size of each chunk.
 * @return E_STATUS_OK on success.
 */
EStatus DAL_FWST_Start(U32 u32TotalSize, U32 u32ChunkSize);

/**
 * @brief  Write a chunk of firmware data.
 * @param  u32ChunkIdx  Zero-based chunk index.
 * @param  pu8Data      Chunk payload.
 * @param  u32DataLen   Chunk byte count.
 * @return E_STATUS_OK on success.
 */
EStatus DAL_FWST_WriteChunk(U32 u32ChunkIdx, const U8 *pu8Data,
                            U32 u32DataLen);

/**
 * @brief  Finalize staging. Checks byte count.
 * @param  u32RepChunks  Chunk count reported by host.
 * @param  u32RepBytes   Byte count reported by host.
 * @return E_STATUS_OK on success.
 */
EStatus DAL_FWST_End(U32 u32RepChunks, U32 u32RepBytes);

/**
 * @brief  Abort and reset staging.
 */
void DAL_FWST_Abort(void);

/**
 * @brief  Get the current staging state.
 * @return Current state enum value.
 */
DAL_FWST_State_t DAL_FWST_GetState(void);

/**
 * @brief  Get the number of bytes written so far.
 * @return Bytes written.
 */
U32 DAL_FWST_GetBytesWritten(void);

/**
 * @brief  Get the expected total firmware size.
 * @return Total size.
 */
U32 DAL_FWST_GetTotalSize(void);

#endif /* DAL_FWST_H */
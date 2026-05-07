/******************************************************************************
 * FILE    : API_PROT.h
 * PURPOSE : Ayar Protocol frame definitions (SOW Appendix B).
 *           Public prototypes, types, constants only (Section 5.2).
 ******************************************************************************/

#ifndef API_PROT_H
#define API_PROT_H

#include "API_TYPS.h"

/* ── Frame constants (Section 2.2 — D_ macros) ──────────────────────────── */
#define D_START_BYTE           0x55u
#define D_STOP_BYTE            0x0Du
#define D_PROTO_VERSION        0x01u
#define D_HEADER_SIZE          12u
#define D_MIN_FRAME_SIZE       13u
#define D_TCP_PREFIX_SIZE      4u

/* ── Interface codes ─────────────────────────────────────────────────────── */
#define D_IFACE_SYS_0          'S'
#define D_IFACE_SYS_1          'Y'
#define D_IFACE_SYS_2          'S'

/* ── Command codes ───────────────────────────────────────────────────────── */
#define D_CMD_SPI_READ         0x10u
#define D_CMD_SPI_WRITE        0x11u
#define D_CMD_SPI_ERASE        0x12u
#define D_CMD_FW_START         0x20u
#define D_CMD_FW_DATA          0x21u
#define D_CMD_FW_END           0x22u
#define D_CMD_FW_PROGRAM       0x23u
#define D_CMD_FW_VERIFY        0x24u
#define D_CMD_FW_DOWNLOAD_REQ  0x25u
#define D_CMD_I2C_READ         0x30u
#define D_CMD_I2C_WRITE        0x31u
#define D_CMD_I2C_CFG_DIR      0x32u
#define D_CMD_PMBUS_READ       0x40u
#define D_CMD_PMBUS_WRITE      0x41u
#define D_CMD_PMBUS_DUMP       0x42u
#define D_CMD_PING             0xF0u
#define D_CMD_STATUS           0xF1u
#define D_CMD_ABORT            0xFFu

/* ── Response status values ──────────────────────────────────────────────── */
#define D_RESP_STATUS_OK       0x00u
#define D_RESP_STATUS_ERR      0x01u
#define D_RESP_STATUS_BUSY     0x02u

/* ── Parsed frame structure ──────────────────────────────────────────────── */
typedef struct
{
    U8  au8Iface[3];
    U8  u8Version;
    U8  u8Command;
    U8  u8Sequence;
    U8  u8Checksum;
    U32 u32PayloadLen;
    const U8 *pu8Payload;   /* points into raw buffer — not owned */
} API_PROT_Frame_t;

/* ── Public API prototypes ───────────────────────────────────────────────── */

/**
 * @brief  Compute XOR checksum per SOW Appendix B.
 * @param  pu8Frame   Pointer to complete frame bytes.
 * @param  u32FrameLen  Total byte count of the frame.
 * @return Computed checksum byte.
 */
U8 API_PROT_ComputeChecksum(const U8 *pu8Frame, U32 u32FrameLen);

/**
 * @brief  Parse a raw frame buffer into API_PROT_Frame_t.
 * @param  pu8Raw      Pointer to frame starting at Start Byte.
 * @param  u32RawLen   Total byte count.
 * @param  pstOut      Output parsed result.
 * @return E_STATUS_OK on success.
 */
EStatus API_PROT_ParseFrame(const U8 *pu8Raw, U32 u32RawLen,
                            API_PROT_Frame_t *pstOut);

/**
 * @brief  Build a response frame with optional payload.
 *         Writes TCP length prefix + Ayar frame into buffer.
 * @param  pu8Buf      Output buffer.
 * @param  u32BufSize  Size of output buffer.
 * @param  u8Cmd       Command code to echo.
 * @param  u8Seq       Sequence number to echo.
 * @param  pu8Payload  Payload bytes (may be NULL if u32PayLen == 0).
 * @param  u32PayLen   Payload length.
 * @param  pu32Written Output: total bytes written.
 * @return E_STATUS_OK on success.
 */
EStatus API_PROT_BuildResponse(U8 *pu8Buf, U32 u32BufSize,
                               U8 u8Cmd, U8 u8Seq,
                               const U8 *pu8Payload, U32 u32PayLen,
                               U32 *pu32Written);

#endif /* API_PROT_H */
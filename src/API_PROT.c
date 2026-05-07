/******************************************************************************
 * FILE    : API_PROT.c
 * PURPOSE : Ayar Protocol encode/decode implementation.
 *
 * Guidelines compliance:
 *   - All functions prefixed API_PROT_ (Section 2.1)
 *   - Single return per function (Section 10.2)
 *   - All params validated (Section 9.1)
 *   - Const correctness (Section 10.1)
 *   - No goto, no recursion, no dynamic alloc (Section 10.6)
 *   - All variables initialized (Section 7.3)
 *   - Braces always (Section 6.1)
 ******************************************************************************/

#include "API_PROT.h"
#include <string.h>

/* ─────────────────────────────────────────────────────────────────────────── */
U8 API_PROT_ComputeChecksum(const U8 *pu8Frame, U32 u32FrameLen)
{
    U8  locCs = 0u;
    U32 locIdx = 0u;

    if ((pu8Frame != (const U8 *)0) && (u32FrameLen >= D_MIN_FRAME_SIZE))
    {
        /* XOR bytes 1..6 (iface[3], version, cmd, seq) */
        for (locIdx = 1u; locIdx <= 6u; locIdx++)
        {
            locCs ^= pu8Frame[locIdx];
        }

        /* XOR bytes 8..11 (length field) */
        for (locIdx = 8u; locIdx <= 11u; locIdx++)
        {
            locCs ^= pu8Frame[locIdx];
        }

        /* XOR payload bytes 12..(frame_len - 2) */
        for (locIdx = 12u; locIdx < (u32FrameLen - 1u); locIdx++)
        {
            locCs ^= pu8Frame[locIdx];
        }
    }

    return locCs;
}

/* ─────────────────────────────────────────────────────────────────────────── */
EStatus API_PROT_ParseFrame(const U8 *pu8Raw, U32 u32RawLen,
                            API_PROT_Frame_t *pstOut)
{
    EStatus locStatus = E_STATUS_OK;
    U8      locCsCalc = 0u;
    U32     locExpectedLen = 0u;

    /* Parameter validation */
    if ((pu8Raw == (const U8 *)0) || (pstOut == (API_PROT_Frame_t *)0))
    {
        locStatus = E_STATUS_NULL_PTR;
    }
    else if (u32RawLen < D_MIN_FRAME_SIZE)
    {
        locStatus = E_STATUS_OUT_OF_BOUNDS;
    }
    else if (pu8Raw[0] != D_START_BYTE)
    {
        locStatus = E_STATUS_PROTOCOL;
    }
    else if (pu8Raw[u32RawLen - 1u] != D_STOP_BYTE)
    {
        locStatus = E_STATUS_PROTOCOL;
    }
    else
    {
        /* Parse header fields */
        pstOut->au8Iface[0]   = pu8Raw[1];
        pstOut->au8Iface[1]   = pu8Raw[2];
        pstOut->au8Iface[2]   = pu8Raw[3];
        pstOut->u8Version     = pu8Raw[4];
        pstOut->u8Command     = pu8Raw[5];
        pstOut->u8Sequence    = pu8Raw[6];
        pstOut->u8Checksum    = pu8Raw[7];

        pstOut->u32PayloadLen = ((U32)pu8Raw[8]  << 24u)
                              | ((U32)pu8Raw[9]  << 16u)
                              | ((U32)pu8Raw[10] <<  8u)
                              | ((U32)pu8Raw[11]);

        /* Validate frame length consistency */
        locExpectedLen = D_HEADER_SIZE + pstOut->u32PayloadLen + 1u;
        if (u32RawLen != locExpectedLen)
        {
            locStatus = E_STATUS_OUT_OF_BOUNDS;
        }
        else
        {
            /* Set payload pointer */
            if (pstOut->u32PayloadLen > 0u)
            {
                pstOut->pu8Payload = &pu8Raw[D_HEADER_SIZE];
            }
            else
            {
                pstOut->pu8Payload = (const U8 *)0;
            }

            /* Checksum verification */
            locCsCalc = API_PROT_ComputeChecksum(pu8Raw, u32RawLen);
            if (locCsCalc != pstOut->u8Checksum)
            {
                locStatus = E_STATUS_CHECKSUM;
            }
        }
    }

    return locStatus;
}

/* ─────────────────────────────────────────────────────────────────────────── */
EStatus API_PROT_BuildResponse(U8 *pu8Buf, U32 u32BufSize,
                               U8 u8Cmd, U8 u8Seq,
                               const U8 *pu8Payload, U32 u32PayLen,
                               U32 *pu32Written)
{
    EStatus locStatus   = E_STATUS_OK;
    U32     locFrameLen = 0u;
    U32     locTotal    = 0u;
    U8     *locpFrame   = (U8 *)0;
    U8      locCs       = 0u;

    /* Parameter validation */
    if ((pu8Buf == (U8 *)0) || (pu32Written == (U32 *)0))
    {
        locStatus = E_STATUS_NULL_PTR;
    }
    else
    {
        locFrameLen = D_MIN_FRAME_SIZE + u32PayLen;
        locTotal    = D_TCP_PREFIX_SIZE + locFrameLen;

        if (locTotal > u32BufSize)
        {
            locStatus = E_STATUS_OUT_OF_BOUNDS;
        }
        else
        {
            /* TCP length prefix (big-endian) */
            pu8Buf[0] = (U8)((locFrameLen >> 24u) & 0xFFu);
            pu8Buf[1] = (U8)((locFrameLen >> 16u) & 0xFFu);
            pu8Buf[2] = (U8)((locFrameLen >>  8u) & 0xFFu);
            pu8Buf[3] = (U8)( locFrameLen         & 0xFFu);

            /* Frame header */
            locpFrame = &pu8Buf[D_TCP_PREFIX_SIZE];
            locpFrame[0]  = D_START_BYTE;
            locpFrame[1]  = D_IFACE_SYS_0;
            locpFrame[2]  = D_IFACE_SYS_1;
            locpFrame[3]  = D_IFACE_SYS_2;
            locpFrame[4]  = D_PROTO_VERSION;
            locpFrame[5]  = u8Cmd;
            locpFrame[6]  = u8Seq;
            locpFrame[7]  = 0x00u;  /* checksum placeholder */

            /* Packet length (big-endian) */
            locpFrame[8]  = (U8)((u32PayLen >> 24u) & 0xFFu);
            locpFrame[9]  = (U8)((u32PayLen >> 16u) & 0xFFu);
            locpFrame[10] = (U8)((u32PayLen >>  8u) & 0xFFu);
            locpFrame[11] = (U8)( u32PayLen         & 0xFFu);

            /* Payload */
            if ((u32PayLen > 0u) && (pu8Payload != (const U8 *)0))
            {
                (void)memcpy(&locpFrame[D_HEADER_SIZE], pu8Payload, u32PayLen);
            }

            /* Stop byte */
            locpFrame[D_HEADER_SIZE + u32PayLen] = D_STOP_BYTE;

            /* Compute and insert checksum */
            locCs = API_PROT_ComputeChecksum(locpFrame, locFrameLen);
            locpFrame[7] = locCs;

            *pu32Written = locTotal;
        }
    }

    return locStatus;
}
/******************************************************************************
 * FILE    : API_TYPS.h
 * PURPOSE : Project-wide fixed-width typedefs and common status type.
 *           Coding Guidelines Section 3.1, 9.1
 ******************************************************************************/

#ifndef API_TYPS_H
#define API_TYPS_H

/* ── Fixed-width types (Section 3.1) ─────────────────────────────────────── */
typedef unsigned char      U8;
typedef unsigned short     U16;
typedef unsigned long      U32;

typedef signed char        S8;
typedef signed short       S16;
typedef signed long        S32;

/* ── Common status return type (Section 9.1) ─────────────────────────────── */
typedef enum
{
    E_STATUS_OK           = 0u,
    E_STATUS_ERROR        = 1u,
    E_STATUS_NULL_ARGS    = 2u,
    E_STATUS_NULL_PARAM   = 3u,
    E_STATUS_NULL_PTR     = 4u,
    E_STATUS_NULL_FUNC    = 5u,
    E_STATUS_FUNC_ERROR   = 6u,
    E_STATUS_OUT_OF_BOUNDS= 7u,
    E_STATUS_TIMEOUT      = 8u,
    E_STATUS_BUSY         = 9u,
    E_STATUS_CHECKSUM     = 10u,
    E_STATUS_OVERFLOW     = 11u,
    E_STATUS_INVALID_CMD  = 12u,
    E_STATUS_PROTOCOL     = 13u,
    E_STATUS_STAGING      = 14u
} EStatus;

/* ── Boolean-like for clarity ────────────────────────────────────────────── */
#define D_TRUE             1u
#define D_FALSE            0u

#endif /* API_TYPS_H */
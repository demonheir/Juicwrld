/******************************************************************************
 * FILE    : API_ERRC.h
 * PURPOSE : Tiered error code scheme per SOW Appendix C.
 *           Coding Guidelines Sections 2.2 (D_ macros), 3.1 (U32 type)
 *
 * Error code layout (U32):
 *   Bits  0-7  : Peripheral HAL
 *   Bits  8-15 : IC Driver
 *   Bits 16-23 : Application
 *   Bits 24-31 : Miscellaneous
 ******************************************************************************/

#ifndef API_ERRC_H
#define API_ERRC_H

#include "API_TYPS.h"

/* ── Tier shift macros (Section 2.2 — D_ prefix) ────────────────────────── */
#define D_ERR_HAL_SHIFT       0u
#define D_ERR_IC_SHIFT        8u
#define D_ERR_APP_SHIFT       16u
#define D_ERR_MISC_SHIFT      24u

#define D_MAKE_ERR_HAL(e)     ((U32)(e) << D_ERR_HAL_SHIFT)
#define D_MAKE_ERR_IC(e)      ((U32)(e) << D_ERR_IC_SHIFT)
#define D_MAKE_ERR_APP(e)     ((U32)(e) << D_ERR_APP_SHIFT)
#define D_MAKE_ERR_MISC(e)    ((U32)(e) << D_ERR_MISC_SHIFT)

/* ── Extract per-tier error ──────────────────────────────────────────────── */
#define D_GET_ERR_HAL(c)      (((c) >> D_ERR_HAL_SHIFT)  & 0xFFu)
#define D_GET_ERR_IC(c)       (((c) >> D_ERR_IC_SHIFT)   & 0xFFu)
#define D_GET_ERR_APP(c)      (((c) >> D_ERR_APP_SHIFT)  & 0xFFu)
#define D_GET_ERR_MISC(c)     (((c) >> D_ERR_MISC_SHIFT) & 0xFFu)

/* ── Combine errors from different tiers ─────────────────────────────────── */
#define D_COMBINE_ERR(hal, ic, app, misc)  \
    (D_MAKE_ERR_HAL(hal) | D_MAKE_ERR_IC(ic) | D_MAKE_ERR_APP(app) | D_MAKE_ERR_MISC(misc))

#endif /* API_ERRC_H */
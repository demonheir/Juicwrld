/******************************************************************************
 * FILE    : APL_LOGT.h
 * PURPOSE : FreeRTOS logging task — SOW Appendix C.
 *           Public API only (Section 5.2).
 ******************************************************************************/

#ifndef APL_LOGT_H
#define APL_LOGT_H

#include "API_TYPS.h"

/* ── Log levels ──────────────────────────────────────────────────────────── */
typedef enum
{
    E_LOG_DEBUG = 0u,
    E_LOG_INFO  = 1u,
    E_LOG_WARN  = 2u,
    E_LOG_ERROR = 3u
} APL_LOGT_Level_t;

/* ── Log categories ──────────────────────────────────────────────────────── */
typedef enum
{
    E_LOG_CAT_SYSTEM   = 0u,
    E_LOG_CAT_PROTOCOL = 1u,
    E_LOG_CAT_FW_STAGE = 2u,
    E_LOG_CAT_SPI      = 3u,
    E_LOG_CAT_I2C      = 4u,
    E_LOG_CAT_PMBUS    = 5u,
    E_LOG_CAT_NETWORK  = 6u
} APL_LOGT_Category_t;

/**
 * @brief  Create and start the log task. Call once from main.
 */
void APL_LOGT_Create(void);

/**
 * @brief  Submit a log entry. Safe to call from any task context.
 * @param  eLevel     Log level.
 * @param  eCat       Log category.
 * @param  u32ErrCode Error code (0 if none).
 * @param  pu8Msg     Message string (null-terminated).
 */
void APL_LOGT_Submit(APL_LOGT_Level_t eLevel,
                     APL_LOGT_Category_t eCat,
                     U32 u32ErrCode,
                     const char *pu8Msg);

#endif /* APL_LOGT_H */
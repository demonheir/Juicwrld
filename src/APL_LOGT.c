/******************************************************************************
 * FILE    : APL_LOGT.c
 * PURPOSE : FreeRTOS logging task implementation.
 *
 * Guidelines compliance:
 *   - All state static (Section 4.1)
 *   - Single return per function (Section 10.2)
 *   - No dynamic memory (Section 7.1)
 *   - Variables initialized (Section 7.3)
 ******************************************************************************/

#include "APL_LOGT.h"
#include "API_PCFG.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "xil_printf.h"
#include <string.h>

/* ── Log message size (Section 2.2) ──────────────────────────────────────── */
#define D_LOG_MSG_MAX_LEN  128u

/* ── Log entry structure (private) ───────────────────────────────────────── */
typedef struct
{
    APL_LOGT_Level_t    eLevel;
    APL_LOGT_Category_t eCat;
    U32                 u32ErrCode;
    char                acMsg[D_LOG_MSG_MAX_LEN];
} APL_LOGT_Entry_t;

/* ── Module static data (Section 4.1) ────────────────────────────────────── */
static QueueHandle_t gsLogQueue = (QueueHandle_t)0;

static const char * const gscaLevelStr[] = {"DBG", "INF", "WRN", "ERR"};
static const char * const gscaCatStr[]   = {"SYS", "PRT", "FWS", "SPI",
                                             "I2C", "PMB", "NET"};

/* ── Task function (private) ─────────────────────────────────────────────── */
static void APL_LOGT_TaskFunc(void *pvParameters)
{
    APL_LOGT_Entry_t locEntry;

    (void)pvParameters;

    for (;;)
    {
        if (xQueueReceive(gsLogQueue, &locEntry, portMAX_DELAY) == pdTRUE)
        {
            xil_printf("[%s][%s] %s",
                       gscaLevelStr[locEntry.eLevel],
                       gscaCatStr[locEntry.eCat],
                       locEntry.acMsg);

            if (locEntry.u32ErrCode != 0u)
            {
                xil_printf(" err=0x%08lX",
                           (unsigned long)locEntry.u32ErrCode);
            }
            xil_printf("\r\n");
        }
    }
}

/* ─────────────────────────────────────────────────────────────────────────── */
void APL_LOGT_Create(void)
{
    gsLogQueue = xQueueCreate(D_LOG_QUEUE_DEPTH, sizeof(APL_LOGT_Entry_t));
    configASSERT(gsLogQueue != (QueueHandle_t)0);

    (void)xTaskCreate(APL_LOGT_TaskFunc, "LogTask",
                      D_LOG_TASK_STACK, (void *)0,
                      D_LOG_TASK_PRIO, (TaskHandle_t *)0);
}

/* ─────────────────────────────────────────────────────────────────────────── */
void APL_LOGT_Submit(APL_LOGT_Level_t eLevel,
                     APL_LOGT_Category_t eCat,
                     U32 u32ErrCode,
                     const char *pu8Msg)
{
    APL_LOGT_Entry_t locEntry;

    if (gsLogQueue != (QueueHandle_t)0)
    {
        (void)memset(&locEntry, 0, sizeof(locEntry));
        locEntry.eLevel     = eLevel;
        locEntry.eCat       = eCat;
        locEntry.u32ErrCode = u32ErrCode;

        if (pu8Msg != (const char *)0)
        {
            (void)strncpy(locEntry.acMsg, pu8Msg,
                          D_LOG_MSG_MAX_LEN - 1u);
            locEntry.acMsg[D_LOG_MSG_MAX_LEN - 1u] = '\0';
        }

        /* Non-blocking — drop if queue full */
        (void)xQueueSend(gsLogQueue, &locEntry, 0u);
    }
}
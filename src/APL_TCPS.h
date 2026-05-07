/******************************************************************************
 * FILE    : APL_TCPS.h
 * PURPOSE : lwIP socket-based TCP server task.
 *           Public API only (Section 5.2).
 ******************************************************************************/

#ifndef APL_TCPS_H
#define APL_TCPS_H

/**
 * @brief  Create the TCP server task. Call once from main.
 */
void APL_TCPS_ThreadEntry(void *pvParam);
void APL_TCPS_Create(void);

#endif /* APL_TCPS_H */

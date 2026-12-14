/**
 * @file app_tasks.h
 * @author Gao Xing
 * @date 2026/8/11
 * @version 1.0
 */

#ifndef APP_TASKS_H
#define APP_TASKS_H

#include <stdbool.h>

/**
 * @brief Create every application task and hand control to the scheduler.
 *
 * Call once after Board_Init. This entry point reads the resource table,
 * injects only the ports each module uses and assigns task priorities.
 * Task stacks and loop periods belong to each module.
 *
 * @par This file is not CubeMX's
 * main.c is, and everything outside its USER CODE markers is rewritten on Generate
 * Code — task creation being exactly the kind of thing that would be lost. Keeping
 * it here means main.c holds one call inside a USER CODE region.
 *
 * @return false if the board is unavailable, a required task cannot be created,
 *         or the scheduler returns. Telemetry and chassis failures are nonfatal.
 */
bool App_StartTasks(void);

#endif /* APP_TASKS_H */

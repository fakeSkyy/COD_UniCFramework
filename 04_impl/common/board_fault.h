/**
 * @file board_fault.h
 * @brief Board hook shared by fatal exception handlers and the target.
 */
#ifndef BOARD_FAULT_H
#define BOARD_FAULT_H

/**
 * @brief Stop local outputs after the minimal fault record has been committed.
 *
 * Called with interrupts masked, possibly before board initialization. Must
 * tolerate repeated calls and return without waiting, allocating, taking locks
 * or relying on HAL, scheduler state or initialized platform instances.
 */
void Board_FaultStop(void);

#endif /* BOARD_FAULT_H */

/* Editor-only context, force-included by .clangd for board_peripherals.def.
 * Import the real types, hardware declarations and bindings without duplicating
 * them. Never include this file from firmware sources or add it to a target.
 */
#ifndef BOARD_PERIPHERALS_CLANGD_H
#define BOARD_PERIPHERALS_CLANGD_H

#include "board_stm32h7.c"

/* The composition root already expanded the list. A second, uniquely named
 * configuration lets clangd diagnose the main-file initializer and binding.
 * Concatenate Class directly to avoid expanding vendor macros such as DWT.
 */
#define BOARD_DEVICE(Class, name, Getter, bind, ...)                                               \
    static const Board_##Class##_Config_s editor_##name##_config = {__VA_ARGS__};                  \
    _Static_assert(_Generic(&(bind),                                                               \
                       bool (*)(Class##_Instance_s*, const Board_##Class##_Config_s*): 1,          \
                       default: 0),                                                                \
                   "binding does not match peripheral class");

#endif

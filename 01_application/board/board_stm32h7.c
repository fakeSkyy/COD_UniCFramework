/**
 * @file board_stm32h7.c
 * @author Gao Xing
 * @date 2026/9/2
 * @version 1.0
 */

/* Fixed devices are declared only in board_peripherals.def.
 * This file owns typed backend bindings and expands that list into C objects.
 * See docs/build/board-peripherals.md for extension and hardware constraints. */
#define PLAT_ALLOW_CONSTRUCTION
#include "adc.h"
#include "board.h"
#include "fdcan.h"
#include "impl_stm32_adc.h"
#include "impl_stm32_can.h"
#include "impl_stm32_dwt.h"
#include "impl_stm32_flash.h"
#include "impl_stm32_gpio.h"
#include "impl_stm32_iic.h"
#include "impl_stm32_pwm.h"
#include "impl_stm32_spi.h"
#include "impl_stm32_uart.h"
#include "main.h"
#include "plat_adc.h"
#include "plat_can.h"
#include "plat_dwt.h"
#include "plat_flash.h"
#include "plat_gpio.h"
#include "plat_iic.h"
#include "plat_pwm.h"
#include "plat_spi.h"
#include "plat_uart.h"
#include "spi.h"
#include "tim.h"
#include "usart.h"
#include <stddef.h>

/* CubeMX supplies this header after an I2C controller is configured. */
#if __has_include("i2c.h")
#include "i2c.h"
#endif

typedef struct
{
    ADC_HandleTypeDef* handle;
    uint32_t           channel;
} Board_ADC_Config_s;

typedef struct
{
    GPIO_TypeDef* port;
    uint16_t      pin;
} Board_GPIO_Config_s;

typedef struct
{
    I2C_HandleTypeDef* handle;
    uint16_t           dev_addr;
    IIC_Xfer_Mode_e    mode;
} Board_IIC_Config_s;

typedef struct
{
    SPI_HandleTypeDef* handle;
    GPIO_TypeDef*      cs_port;
    uint16_t           cs_pin;
    SPI_Xfer_Mode_e    mode;
} Board_SPI_Config_s;

typedef struct
{
    UART_HandleTypeDef* handle;
    UART_Xfer_Mode_e    mode;
} Board_UART_Config_s;

typedef struct
{
    TIM_HandleTypeDef* handle;
    uint32_t           channel;
} Board_PWM_Config_s;

typedef struct
{
    uint32_t first_sector;
    uint32_t sector_count;
} Board_Flash_Config_s;

typedef struct
{
    const uint32_t* core_clock_hz;
} Board_DWT_Config_s;

#pragma GCC diagnostic error "-Wmissing-prototypes"

/* Concatenate Class directly: vendor headers also define DWT/SPI-like macros. */
#define BOARD_DEVICE(Class, name, Getter, bind, ...)                                               \
    static const Board_##Class##_Config_s s_##name##_config = {__VA_ARGS__};                       \
    static Class##_Instance_s             s_##name;                                                \
    static bool                           s_##name##_up;                                           \
    Class##_Instance_s* Board_##Getter(void) { return s_##name##_up ? &s_##name : NULL; }
#include BOARD_PERIPHERALS_FILE
#undef BOARD_DEVICE

static const char* s_failed;
static bool        s_init_attempted;
static bool        s_init_ok;

static void* create_can_context(const Board_CAN_Config_s* config);

/* Keep contexts alive until reset, including a context whose platform init failed:
 * backends may already have published it to an interrupt-routing registry. */

/** @brief Bind the timebase after the system clock has been configured. */
static inline bool init_dwt(DWT_Instance_s* instance, const Board_DWT_Config_s* config)
{
    void* ctx = IMPL_STM32_DWT_CreateCtx(*config->core_clock_hz);
    if (ctx == NULL)
    {
        return false;
    }
    return PLAT_DWT_Init(instance, IMPL_STM32_DWT_GetOps(), ctx);
}

/** @brief Bind one SPI slave; the backend shares bus arbitration by handle. */
static inline bool init_spi(SPI_Instance_s* instance, const Board_SPI_Config_s* config)
{
    void* ctx =
        IMPL_STM32_SPI_CreateCtx(config->handle, config->cs_port, config->cs_pin, config->mode);
    if (ctx == NULL)
    {
        return false;
    }
    return PLAT_SPI_Init(instance, IMPL_STM32_SPI_GetOps(), ctx);
}

/** @brief Bind the UART and install the platform callback trampolines. */
static inline bool init_uart(UART_Instance_s* instance, const Board_UART_Config_s* config)
{
    void* ctx = IMPL_STM32_UART_CreateCtx(config->handle, config->mode);
    if (ctx == NULL)
    {
        return false;
    }
    return PLAT_UART_Init(instance, IMPL_STM32_UART_GetOps(), ctx);
}

/** @brief Bind one PWM channel to its platform instance. */
static inline bool init_pwm(PWM_Instance_s* instance, const Board_PWM_Config_s* config)
{
    void* ctx = IMPL_STM32_PWM_CreateCtx(config->handle, config->channel);
    if (ctx == NULL)
    {
        return false;
    }
    return PLAT_PWM_Init(instance, IMPL_STM32_PWM_GetOps(), ctx);
}

/** @brief Bind the configured parameter-storage region. */
static inline bool init_flash(Flash_Instance_s* instance, const Board_Flash_Config_s* config)
{
    void* ctx = IMPL_STM32_FLASH_CreateCtx(config->first_sector, config->sector_count);
    if (ctx == NULL)
    {
        return false;
    }
    return PLAT_Flash_Init(instance, IMPL_STM32_FLASH_GetOps(), ctx);
}

/** @brief Bind one analog input; CubeMX owns the ADC hardware setup. */
static inline bool init_adc(ADC_Instance_s* instance, const Board_ADC_Config_s* config)
{
    void* ctx = IMPL_STM32_ADC_CreateCtx(config->handle, config->channel);
    if (ctx == NULL)
    {
        return false;
    }
    return PLAT_ADC_Init(instance, IMPL_STM32_ADC_GetOps(), ctx);
}

/** @brief Bind a pin without changing its CubeMX-configured mode. */
static inline bool init_gpio(GPIO_Instance_s* instance, const Board_GPIO_Config_s* config)
{
    void* ctx = IMPL_STM32_GPIO_CreateCtx(config->port, config->pin);
    if (ctx == NULL)
    {
        return false;
    }
    return PLAT_GPIO_Init(instance, IMPL_STM32_GPIO_GetOps(), ctx);
}

/** @brief Bind an I2C slave using its unshifted seven-bit address. */
static inline bool init_iic(IIC_Instance_s* instance, const Board_IIC_Config_s* config)
{
    void* ctx = IMPL_STM32_IIC_CreateCtx(config->handle, config->dev_addr, config->mode);
    if (ctx == NULL)
    {
        return false;
    }
    return PLAT_IIC_Init(instance, IMPL_STM32_IIC_GetOps(), ctx);
}

/** @brief Bind a fixed CAN node; the application installs callbacks before Start. */
static inline bool init_can(CAN_Instance_s* instance, const Board_CAN_Config_s* config)
{
    void* ctx = create_can_context(config);
    if (ctx == NULL)
    {
        return false;
    }
    return PLAT_CAN_Init(instance, IMPL_STM32_CAN_GetOps(), ctx);
}

/* Only readiness and failure reporting are shared across peripheral classes. */
#define BOARD_DEVICE(Class, name, Getter, bind, ...)                                               \
    do                                                                                             \
    {                                                                                              \
        if (!bind(&s_##name, &s_##name##_config))                                                  \
        {                                                                                          \
            s_failed = #name;                                                                      \
            return false;                                                                          \
        }                                                                                          \
        s_##name##_up = true;                                                                      \
    } while (0);

bool Board_Init(void)
{
    if (s_init_attempted)
    {
        return s_init_ok;
    }
    s_init_attempted = true;

#include BOARD_PERIPHERALS_FILE

    s_init_ok = true;
    return true;
}
#undef BOARD_DEVICE

const char* Board_FailedDevice(void) { return s_failed; }

/* ========================================================================= */
/*  CAN node factory                                                         */
/* ========================================================================= */

/* Fixed and application-created CAN nodes share configuration and validation.
 * FDCAN1 and FDCAN2 keep the names the application already uses. FDCAN3 (PD12/PD13)
 * exists on this part and is initialised by CubeMX, but it is deliberately not
 * listed: adding a bus here is what creates its selector, and an enumerator for a
 * connector nothing is plugged into only invites a node to be created on it.
 *
 * FDCAN2 receives on FIFO 1, and that is not a detail this file can hide. CubeMX gave
 * FDCAN1 and FDCAN3 eight elements in receive FIFO 0 and none in FIFO 1, and FDCAN2
 * the reverse. A FIFO with zero elements does not exist, so a filter routed to it
 * discards every match — the backend therefore picks whichever FIFO the peripheral
 * actually has rather than alternating between them as the bxCAN driver did. Nothing
 * here has to change for that; it is recorded because a future CubeMX edit that
 * zeroes both FIFOs on a bus would make every node on it fail to come up, and this is
 * where a reader would look. */

/** @brief Validate a CAN node and create its backend context without starting it. */
static void* create_can_context(const Board_CAN_Config_s* config)
{
    /* Indexed by the same enum board.h declares, and the _Static_assert below is what
     * keeps the two agreed now that no generator does it. Adding a bus is: one
     * enumerator in board.h, one row here. Miscount and the build stops. */
    static FDCAN_HandleTypeDef* const handle_of[] = {
        [BOARD_CAN1] = &hfdcan1,
        [BOARD_CAN2] = &hfdcan2,
    };

    _Static_assert((sizeof handle_of / sizeof handle_of[0]) == (size_t) BOARD_CAN_COUNT,
                   "handle_of and Board_CANBus_e must list the same buses");

    /* One unsigned compare covers both ends, including BOARD_CAN_COUNT itself — a
     * valid enum constant a caller could reach by mistake. */
    if (config == NULL || (unsigned) config->bus >= (sizeof handle_of / sizeof handle_of[0]) ||
        config->tx_id > 0x7FFu || config->rx_id_first > config->rx_id_last ||
        config->rx_id_last > 0x7FFu)
    {
        return NULL;
    }

    FDCAN_HandleTypeDef* handle = handle_of[config->bus];
    return config->rx_id_first == config->rx_id_last
               ? IMPL_STM32_CAN_CreateCtx(handle, config->tx_id, config->rx_id_first)
               : IMPL_STM32_CAN_CreateCtxRange(handle, config->tx_id, config->rx_id_first,
                                               config->rx_id_last);
}

CAN_Instance_s* Board_CANCreate(const Board_CAN_Config_s* config)
{
    void* ctx = create_can_context(config);
    if (ctx == NULL)
    {
        return NULL;
    }

    /* Create, not Init: how many nodes exist is decided at runtime by the
     * application, so there is no fixed storage to hand in. */
    return PLAT_CAN_Create(IMPL_STM32_CAN_GetOps(), ctx);
}

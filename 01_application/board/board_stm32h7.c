/**
 * @file board_stm32h7.c
 * @author Gao Xing
 * @date 2026/9/2
 * @version 1.0
 */

/* See docs/build/board-peripherals.md for wiring and hardware constraints. */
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

static Board_Resources_s s_resources;
static const char*       s_failed;
static bool              s_init_attempted;
static bool              s_init_ok;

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

/** @brief Bind a node without starting its filter or controller. */
static bool init_can(void* ctx, CAN_Instance_s* node, const CAN_NodeConfig_s* config)
{
    FDCAN_HandleTypeDef* handle   = ctx;
    void*                node_ctx = config->rx_id_first == config->rx_id_last
                                        ? IMPL_STM32_CAN_CreateCtx(handle, config->tx_id, config->rx_id_first)
                                        : IMPL_STM32_CAN_CreateCtxRange(handle, config->tx_id, config->rx_id_first,
                                                                        config->rx_id_last);
    return node_ctx != NULL && PLAT_CAN_Init(node, IMPL_STM32_CAN_GetOps(), node_ctx);
}

/** @brief Bind in startup order. Only a complete set is published. */
static const char* bind_resources(Board_Resources_s* resources)
{
    /* FDCAN1 uses FIFO 0 and FDCAN2 uses FIFO 1. FDCAN3 is unwired. */
    static const CAN_Bus_s can1 = {.ctx = &hfdcan1, .init_node = init_can};
    static const CAN_Bus_s can2 = {.ctx = &hfdcan2, .init_node = init_can};
    resources->can1             = &can1;
    resources->can2             = &can2;

    static DWT_Instance_s timebase;
    if (!init_dwt(&timebase, &(Board_DWT_Config_s) {.core_clock_hz = &SystemCoreClock}))
    {
        return "timebase";
    }
    resources->timebase = &timebase;

    static SPI_Instance_s imu_accel;
    if (!init_spi(&imu_accel, &(Board_SPI_Config_s) {.handle  = &hspi2,
                                                     .cs_port = ACCEL_CS_GPIO_Port,
                                                     .cs_pin  = ACCEL_CS_Pin,
                                                     .mode    = SPI_XFER_IT}))
    {
        return "imu_accel";
    }
    resources->imu_accel = &imu_accel;

    static SPI_Instance_s imu_gyro;
    if (!init_spi(&imu_gyro, &(Board_SPI_Config_s) {.handle  = &hspi2,
                                                    .cs_port = GYRO_CS_GPIO_Port,
                                                    .cs_pin  = GYRO_CS_Pin,
                                                    .mode    = SPI_XFER_IT}))
    {
        return "imu_gyro";
    }
    resources->imu_gyro = &imu_gyro;

    static SPI_Instance_s status_led;
    if (!init_spi(&status_led,
                  &(Board_SPI_Config_s) {
                      .handle = &hspi6, .cs_port = NULL, .cs_pin = 0u, .mode = SPI_XFER_IT}))
    {
        return "status_led";
    }
    resources->status_led = &status_led;

    static UART_Instance_s debug_uart;
    if (!init_uart(&debug_uart, &(Board_UART_Config_s) {.handle = &huart10, .mode = UART_XFER_IT}))
    {
        return "debug_uart";
    }
    resources->debug_uart = &debug_uart;

    static PWM_Instance_s buzzer_pwm;
    if (!init_pwm(&buzzer_pwm, &(Board_PWM_Config_s) {.handle = &htim12, .channel = TIM_CHANNEL_2}))
    {
        return "buzzer_pwm";
    }
    resources->buzzer_pwm = &buzzer_pwm;

    static PWM_Instance_s imu_heater;
    if (!init_pwm(&imu_heater, &(Board_PWM_Config_s) {.handle = &htim3, .channel = TIM_CHANNEL_4}))
    {
        return "imu_heater";
    }
    resources->imu_heater = &imu_heater;

    static Flash_Instance_s param_flash;
    if (!init_flash(&param_flash,
                    &(Board_Flash_Config_s) {.first_sector = IMPL_STM32_FLASH_PARAM_SECTOR,
                                             .sector_count = 1u}))
    {
        return "param_flash";
    }
    resources->param_flash = &param_flash;

    return NULL;
}

bool Board_Init(void)
{
    if (!s_init_attempted)
    {
        s_init_attempted = true;
        s_failed         = bind_resources(&s_resources);
        s_init_ok        = s_failed == NULL;
    }
    return s_init_ok;
}

const Board_Resources_s* Board_GetResources(void) { return s_init_ok ? &s_resources : NULL; }

const char* Board_FailedDevice(void) { return s_failed; }

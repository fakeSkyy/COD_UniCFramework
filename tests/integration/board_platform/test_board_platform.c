/**
 * @file test_board_platform.c
 * @author Kiro
 * @date 2026/8/24
 * @version 1.0
 */
#include "board.h"
#include "fdcan.h"
#include "main.h"
#include "mock_board_backend_contract.h"
#include "spi.h"
#include "tim.h"
#include "unity.h"
#include "usart.h"
#include <stdlib.h>

#include "support/alloc/host_alloc_tracker.h"

static int              contexts[9];
static unsigned         spi_attaches, uart_attaches, can_attaches;
static IMPL_SPI_TxCb    spi_tx_callbacks[3];
static void*            spi_callback_args[3];
static IMPL_UART_TxCb   uart_tx_callback;
static void*            uart_callback_arg;
static SPI_Instance_s*  completed_spi;
static UART_Instance_s* completed_uart;

static void     on_spi_tx(SPI_Instance_s* spi) { completed_spi = spi; }
static void     on_uart_tx(UART_Instance_s* uart) { completed_uart = uart; }
static uint32_t dwt_cycle(void* c)
{
    (void) c;
    return 10u;
}
static uint64_t dwt_cycle64(void* c)
{
    (void) c;
    return 10u;
}
static uint32_t dwt_freq(void* c)
{
    (void) c;
    return 1000000u;
}
static uint64_t dwt_us(void* c)
{
    (void) c;
    return 10u;
}
static void dwt_delay(void* c, uint32_t u)
{
    (void) c;
    (void) u;
}
static const DWT_Ops_s dwt_ops = {dwt_cycle, dwt_cycle64, dwt_freq, dwt_us, dwt_delay};
static bool            spi_tx(void* c, const uint8_t* d, uint16_t l, uint32_t t)
{
    (void) c;
    (void) d;
    (void) l;
    (void) t;
    return true;
}
static bool spi_rx(void* c, uint8_t* d, uint16_t l, uint32_t t)
{
    (void) c;
    (void) d;
    (void) l;
    (void) t;
    return true;
}
static bool spi_txrx(void* c, const uint8_t* t, uint8_t* r, uint16_t l, uint32_t o)
{
    (void) c;
    (void) t;
    (void) r;
    (void) l;
    (void) o;
    return true;
}
static bool spi_txa(void* c, const uint8_t* d, uint16_t l)
{
    (void) c;
    (void) d;
    (void) l;
    return true;
}
static bool spi_rxa(void* c, uint8_t* d, uint16_t l)
{
    (void) c;
    (void) d;
    (void) l;
    return true;
}
static bool spi_txrxa(void* c, const uint8_t* t, uint8_t* r, uint16_t l)
{
    (void) c;
    (void) t;
    (void) r;
    (void) l;
    return true;
}
static void spi_attach(void* c, IMPL_SPI_TxCb t, IMPL_SPI_RxCb r, IMPL_SPI_ErrCb e, void* a)
{
    TEST_ASSERT_LESS_THAN_UINT(3u, spi_attaches);
    TEST_ASSERT_EQUAL_PTR(&contexts[spi_attaches + 1u], c);
    TEST_ASSERT_NOT_NULL(t);
    TEST_ASSERT_NOT_NULL(r);
    TEST_ASSERT_NOT_NULL(e);
    TEST_ASSERT_NOT_NULL(a);
    spi_tx_callbacks[spi_attaches]  = t;
    spi_callback_args[spi_attaches] = a;
    spi_attaches++;
}
static bool spi_sel(void* c)
{
    (void) c;
    return true;
}
static void spi_desel(void* c) { (void) c; }
static bool spi_busy(void* c)
{
    (void) c;
    return false;
}
static const SPI_Ops_s spi_ops = {spi_tx,    spi_rx,     spi_txrx, spi_txa,   spi_rxa,
                                  spi_txrxa, spi_attach, spi_sel,  spi_desel, spi_busy};
static bool            uart_tx(void* c, const uint8_t* d, uint16_t l, uint32_t t)
{
    (void) c;
    (void) d;
    (void) l;
    (void) t;
    return true;
}
static uint16_t uart_rx(void* c, uint8_t* d, uint16_t l, uint32_t t)
{
    (void) c;
    (void) d;
    (void) t;
    return l;
}
static bool uart_txa(void* c, const uint8_t* d, uint16_t l)
{
    (void) c;
    (void) d;
    (void) l;
    return true;
}
static void uart_attach(void* c, IMPL_UART_RxCb r, IMPL_UART_TxCb t, IMPL_UART_ErrCb e, void* a)
{
    TEST_ASSERT_EQUAL_PTR(&contexts[4], c);
    TEST_ASSERT_NOT_NULL(r);
    TEST_ASSERT_NOT_NULL(t);
    TEST_ASSERT_NOT_NULL(e);
    TEST_ASSERT_NOT_NULL(a);
    uart_tx_callback  = t;
    uart_callback_arg = a;
    uart_attaches++;
}
static bool uart_start(void* c, uint8_t* b, uint16_t s)
{
    (void) c;
    (void) b;
    (void) s;
    return true;
}
static void             uart_stop(void* c) { (void) c; }
static const UART_Ops_s uart_ops = {uart_tx, uart_rx, uart_txa, uart_attach, uart_start, uart_stop};
static bool             pwm_start(void* c)
{
    (void) c;
    return true;
}
static void pwm_stop(void* c) { (void) c; }
static void pwm_compare(void* c, uint32_t v)
{
    (void) c;
    (void) v;
}
static uint32_t pwm_period(void* c)
{
    (void) c;
    return 1000u;
}
static uint32_t pwm_freq(void* c, uint32_t f)
{
    (void) c;
    return f;
}
static const PWM_Ops_s pwm_ops = {pwm_start, pwm_stop, pwm_compare, pwm_period, pwm_freq};
static bool            flash_read(void* c, uint32_t o, uint8_t* d, size_t l)
{
    (void) c;
    (void) o;
    (void) d;
    (void) l;
    return true;
}
static bool flash_write(void* c, uint32_t o, const uint8_t* d, size_t l)
{
    (void) c;
    (void) o;
    (void) d;
    (void) l;
    return true;
}
static bool flash_erase(void* c, uint32_t o)
{
    (void) c;
    (void) o;
    return true;
}
static uint32_t flash_sector(void* c, uint32_t o)
{
    (void) c;
    (void) o;
    return 7u;
}
static uint32_t flash_base(void* c, uint32_t o)
{
    (void) c;
    (void) o;
    return 0u;
}
static uint32_t flash_sector_size(void* c, uint32_t o)
{
    (void) c;
    (void) o;
    return 131072u;
}
static uint32_t flash_size(void* c)
{
    (void) c;
    return 131072u;
}
static bool flash_erased(void* c, uint32_t o, size_t l)
{
    (void) c;
    (void) o;
    (void) l;
    return true;
}
static uint32_t flash_gran(void* c)
{
    (void) c;
    return 32u;
}
static const Flash_Ops_s flash_ops = {flash_read,   flash_write,  flash_erase,
                                      flash_sector, flash_base,   flash_sector_size,
                                      flash_size,   flash_erased, flash_gran};
static bool              can_send(void* c, const uint8_t* d, uint8_t l)
{
    (void) c;
    (void) d;
    (void) l;
    return true;
}
static bool can_send_to(void* c, uint32_t i, const uint8_t* d, uint8_t l)
{
    (void) c;
    (void) i;
    (void) d;
    (void) l;
    return true;
}
static void can_attach(void* c, IMPL_CAN_RxCb r, IMPL_CAN_ErrCb e, void* a)
{
    (void) c;
    (void) r;
    (void) e;
    TEST_ASSERT_NOT_NULL(a);
    can_attaches++;
}
static bool can_start(void* c)
{
    (void) c;
    return true;
}
static uint32_t can_free(void* c)
{
    (void) c;
    return 3u;
}
static const CAN_Ops_s can_ops = {can_send, can_send_to, can_attach, can_start, can_free};
static void*           alloc_cb(size_t n, int calls)
{
    (void) calls;
    return TEST_TrackedMalloc(n);
}
static void free_cb(void* p, int calls)
{
    (void) calls;
    TEST_TrackedFree(p);
}

void setUp(void)
{
    mock_board_backend_contract_Init();
    spi_attaches = uart_attaches = can_attaches = 0u;
    PLAT_malloc_StubWithCallback(alloc_cb);
    PLAT_free_StubWithCallback(free_cb);
}
void tearDown(void)
{
    mock_board_backend_contract_Verify();
    mock_board_backend_contract_Destroy();
}
/* Expected backend parameters; real platform code binds the resulting contexts. */
static void expect_all(void)
{
    IMPL_STM32_DWT_CreateCtx_ExpectAndReturn(SystemCoreClock, &contexts[0]);
    IMPL_STM32_DWT_GetOps_ExpectAndReturn(&dwt_ops);
    IMPL_STM32_SPI_CreateCtx_ExpectAndReturn(&hspi2, ACCEL_CS_GPIO_Port, ACCEL_CS_Pin, SPI_XFER_IT,
                                             &contexts[1]);
    IMPL_STM32_SPI_GetOps_ExpectAndReturn(&spi_ops);
    IMPL_STM32_SPI_CreateCtx_ExpectAndReturn(&hspi2, GYRO_CS_GPIO_Port, GYRO_CS_Pin, SPI_XFER_IT,
                                             &contexts[2]);
    IMPL_STM32_SPI_GetOps_ExpectAndReturn(&spi_ops);
    IMPL_STM32_SPI_CreateCtx_ExpectAndReturn(&hspi6, NULL, 0u, SPI_XFER_IT, &contexts[3]);
    IMPL_STM32_SPI_GetOps_ExpectAndReturn(&spi_ops);
    IMPL_STM32_UART_CreateCtx_ExpectAndReturn(&huart10, UART_XFER_IT, &contexts[4]);
    IMPL_STM32_UART_GetOps_ExpectAndReturn(&uart_ops);
    IMPL_STM32_PWM_CreateCtx_ExpectAndReturn(&htim12, TIM_CHANNEL_2, &contexts[5]);
    IMPL_STM32_PWM_GetOps_ExpectAndReturn(&pwm_ops);
    IMPL_STM32_PWM_CreateCtx_ExpectAndReturn(&htim3, TIM_CHANNEL_4, &contexts[6]);
    IMPL_STM32_PWM_GetOps_ExpectAndReturn(&pwm_ops);
    IMPL_STM32_FLASH_CreateCtx_ExpectAndReturn(7u, 1u, &contexts[7]);
    IMPL_STM32_FLASH_GetOps_ExpectAndReturn(&flash_ops);
}
static void test_real_platform_init_order_accessors_and_can_buses(void)
{
    expect_all();
    TEST_ASSERT_TRUE(Board_Init());
    TEST_ASSERT_NOT_NULL(Board_GetResources());
    TEST_ASSERT_NULL(Board_FailedDevice());
    TEST_ASSERT_NOT_NULL(Board_GetResources()->timebase);
    TEST_ASSERT_NOT_NULL(Board_GetResources()->imu_accel);
    TEST_ASSERT_NOT_NULL(Board_GetResources()->imu_gyro);
    TEST_ASSERT_NOT_NULL(Board_GetResources()->status_led);
    TEST_ASSERT_NOT_NULL(Board_GetResources()->debug_uart);
    TEST_ASSERT_NOT_NULL(Board_GetResources()->buzzer_pwm);
    TEST_ASSERT_NOT_NULL(Board_GetResources()->imu_heater);
    TEST_ASSERT_NOT_NULL(Board_GetResources()->param_flash);
    TEST_ASSERT_EQUAL_UINT(3u, spi_attaches);
    TEST_ASSERT_EQUAL_UINT(1u, uart_attaches);
    IMPL_STM32_CAN_CreateCtx_ExpectAndReturn(&hfdcan2, 0x200u, 0x205u, &contexts[8]);
    IMPL_STM32_CAN_GetOps_ExpectAndReturn(&can_ops);
    const CAN_NodeConfig_s config = {
        .tx_id       = 0x200u,
        .rx_id_first = 0x205u,
        .rx_id_last  = 0x205u,
    };
    CAN_Instance_s* can = PLAT_CAN_CreateNode(Board_GetResources()->can2, &config);
    TEST_ASSERT_NOT_NULL(can);
    TEST_ASSERT_EQUAL_PTR(&contexts[8], can->ctx);
    const CAN_NodeConfig_s range = {0x200u, 0x201u, 0x204u};
    IMPL_STM32_CAN_CreateCtxRange_ExpectAndReturn(&hfdcan1, 0x200u, 0x201u, 0x204u, &contexts[0]);
    IMPL_STM32_CAN_GetOps_ExpectAndReturn(&can_ops);
    CAN_Instance_s* feedback = PLAT_CAN_CreateNode(Board_GetResources()->can1, &range);
    TEST_ASSERT_NOT_NULL(feedback);
    TEST_ASSERT_EQUAL_PTR(&contexts[0], feedback->ctx);
    TEST_ASSERT_EQUAL_UINT(2u, can_attaches);
}
static void test_repeated_init_preserves_real_platform_bindings(void)
{
    SPI_Instance_s*  accel = Board_GetResources()->imu_accel;
    UART_Instance_s* uart  = Board_GetResources()->debug_uart;
    TEST_ASSERT_TRUE(Board_Init());
    TEST_ASSERT_NOT_NULL(Board_GetResources());
    TEST_ASSERT_NULL(Board_FailedDevice());
    TEST_ASSERT_EQUAL_PTR(accel, Board_GetResources()->imu_accel);
    TEST_ASSERT_EQUAL_PTR(uart, Board_GetResources()->debug_uart);
    TEST_ASSERT_EQUAL_UINT(0u, spi_attaches);
    TEST_ASSERT_EQUAL_UINT(0u, uart_attaches);
}

static void test_bound_contexts_and_callback_routes(void)
{
    SPI_Instance_s* devices[] = {Board_GetResources()->imu_accel, Board_GetResources()->imu_gyro,
                                 Board_GetResources()->status_led};
    for (unsigned i = 0u; i < 3u; i++)
    {
        TEST_ASSERT_EQUAL_PTR(&spi_ops, devices[i]->ops);
        TEST_ASSERT_EQUAL_PTR(&contexts[i + 1u], devices[i]->ctx);
        TEST_ASSERT_EQUAL_PTR(devices[i], spi_callback_args[i]);
        PLAT_SPI_OnSendComplete(devices[i], on_spi_tx);
    }
    UART_Instance_s* uart = Board_GetResources()->debug_uart;
    TEST_ASSERT_EQUAL_PTR(&uart_ops, uart->ops);
    TEST_ASSERT_EQUAL_PTR(&contexts[4], uart->ctx);
    TEST_ASSERT_EQUAL_PTR(uart, uart_callback_arg);
    PLAT_UART_OnSendComplete(uart, on_uart_tx);
    TEST_ASSERT_EQUAL_PTR(&contexts[0], Board_GetResources()->timebase->ctx);
    TEST_ASSERT_EQUAL_PTR(&contexts[5], Board_GetResources()->buzzer_pwm->ctx);
    TEST_ASSERT_EQUAL_PTR(&contexts[6], Board_GetResources()->imu_heater->ctx);
    TEST_ASSERT_EQUAL_PTR(&contexts[7], Board_GetResources()->param_flash->ctx);

    /* Repeated initialization must preserve installed application callbacks. */
    TEST_ASSERT_TRUE(Board_Init());
    for (unsigned i = 0u; i < 3u; i++)
    {
        completed_spi = NULL;
        spi_tx_callbacks[i](spi_callback_args[i]);
        TEST_ASSERT_EQUAL_PTR(devices[i], completed_spi);
    }
    completed_uart = NULL;
    uart_tx_callback(uart_callback_arg);
    TEST_ASSERT_EQUAL_PTR(uart, completed_uart);
}
int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_real_platform_init_order_accessors_and_can_buses);
    RUN_TEST(test_repeated_init_preserves_real_platform_bindings);
    RUN_TEST(test_bound_contexts_and_callback_routes);
    return UNITY_END();
}

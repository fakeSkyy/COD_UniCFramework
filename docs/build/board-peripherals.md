# Board Peripheral Declarations

For the Chinese module guide, see [Board README](../../01_application/board/README.md).

Add fixed peripherals in `01_application/board/board_peripherals.def`.
For a supported type, one entry generates storage, configuration, the public
accessor and initialization. Entries run in file order.

```c
BOARD_DEVICE(PWM, extra_pwm, ExtraPWM, init_pwm,
             .handle = &htim12, .channel = TIM_CHANNEL_4)
```

This exposes `Board_ExtraPWM()` without editing `board.h` or `Board_Init()`.
The timer channel and pin must be configured and unclaimed. Use an existing
entry as a template. All nine existing STM32H7 BSP classes are supported.
Initializers must be constant;
DWT stores the clock address and reads its value at initialization time.

Fields: platform class, unique storage name, unique getter suffix, typed binding
function, then designated configuration members. Duplicate names and incompatible
types fail compilation. Do not put includes, ordinary declarations or side effects
in the production list.

The list is expanded three times: public declarations, private storage/configuration/
accessors, and startup calls. The public pass discards vendor expressions, so
applications still need no HAL headers. There is no runtime name lookup.

## Writing Rules and Editor Support

The `.def` file is a C X-macro list, not a separate configuration language:

```c
BOARD_DEVICE(PWM, extra_pwm, ExtraPWM, init_pwm,
             .handle = &htim12, .channel = TIM_CHANNEL_4)
```

- `PWM` selects the exact class from the table below; `Flash` uses mixed case.
- `extra_pwm` is a unique C identifier used for storage and failure reporting.
- `ExtraPWM` is a unique accessor suffix, producing `Board_ExtraPWM()`.
- `init_pwm` must be the binding for that class; normally keep the template value.
- Remaining arguments are C designated initializers for the class configuration.
  Separate members with commas; use the actual hardware handles and constants.
  The outer call needs no trailing semicolon and no comma between entries.
- Keep entries in initialization order. Do not add an include guard, because the
  same list intentionally expands multiple times. Only declarations via
  `BOARD_DEVICE` and comments belong in the production list.

Open the repository folder as the VS Code workspace. Workspace settings associate
`board_peripherals*.def` with C. The project snippets offer `board-adc`,
`board-gpio`, `board-iic`, `board-can`, `board-dwt`, `board-spi`, `board-uart`,
`board-pwm` and `board-flash`. Type a prefix and press Tab, or select it with
Ctrl+Space; Tab advances through editable values. Snippets are available in C
files throughout this workspace and their defaults are placeholders, not proof
that a hardware resource is available.

Run `./build.sh` once to generate `build/compile_commands.json`. For the production
list opened directly, `.clangd` force-includes `board_peripherals_clangd.h`, which
imports the actual board types and bindings for hover, navigation and diagnostics.
It is editor-only and is never included by firmware. Macro-argument completion can
depend on parser/index state; use the templates for predictable field insertion.
If settings have not refreshed, select C language mode and run **clangd: Restart
language server**. A quick standalone diagnostic check is:

```sh
clangd --check=01_application/board/board_peripherals.def --compile-commands-dir=build
```

A new peripheral class additionally needs backend includes, a typed configuration
and a binding function in the board implementation, plus any build source changes.
Hardware setup remains CubeMX's responsibility. CAN nodes retain the optional
application-owned `Board_CANCreate(&config)` path; existing chassis nodes use it.

## Supported Classes

| Class | Binding | Configuration members |
| --- | --- | --- |
| ADC | `init_adc` | `handle`, `channel` |
| GPIO | `init_gpio` | `port`, `pin` |
| IIC | `init_iic` | `handle`, `dev_addr`, `mode` |
| CAN | `init_can` | `bus`, `tx_id`, `rx_id_first`, `rx_id_last` |
| DWT | `init_dwt` | `core_clock_hz` (pointer) |
| SPI | `init_spi` | `handle`, `cs_port`, `cs_pin`, `mode` |
| UART | `init_uart` | `handle`, `mode` |
| PWM | `init_pwm` | `handle`, `channel` |
| Flash | `init_flash` | `first_sector`, `sector_count` |

The default list contains active declarations and commented templates for the
remaining classes. `Flash` is case-sensitive. `dma_buf` is a memory helper, not
an instance class. RTOS objects and device drivers are owned by their modules.

- ADC currently allows one context per hardware ADC; declaring multiple channels
  on the same handle fails initialization. This is not a scan-sequence API.
- GPIO uses the CubeMX pin mode; do not reuse SPI chip-select pins or other owned pins.
- IIC addresses are unshifted seven-bit values (for example `0x68`). The backend
  is built, but this board currently has no configured I2C controller. Generate
  its hardware initialization and `i2c.h` in CubeMX before enabling an IIC row.
- Fixed CAN rows support single IDs (equal endpoints) and inclusive ranges.
  Install callbacks via the generated accessor, then call `PLAT_CAN_Start`.
  Neither fixed binding nor `Board_CANCreate` starts a node. Receive IDs must
  not overlap another fixed or application-created node on the same bus.

Initialization runs once before tasks start. Failure stops at the first entry
and is latched until reset; prior successful devices stay available. Contexts
still allocate at startup. No destruction sequence is generated.

`test_board_extension` compiles the real board with an appended entry.
`test_board_all_peripherals` replaces the defaults with ADC, GPIO, IIC and both
CAN node forms, checking typed arguments, instance identity, initialization order,
context/platform failures and repeated calls. Alternative builds
may set `BOARD_PERIPHERALS_FILE` consistently for all users of `board.h`; ordinary
additions only edit the default list.

## Hardware Notes

The following constraints were retained from the original composition root.

Timebase first: a plain cycle counter with no dependency on any other
peripheral, so having it up front means everything created later can rely on
microsecond delays being available.

CYCCNT counts CPU cycles, so what it needs is the core clock — taken from a
value the RCC maintains rather than hardcoded, so that retuning the clock tree
in CubeMX cannot silently skew every conversion.

Not HAL_RCC_GetHCLKFreq(), which is what this used to say. On the F407 HCLK and
SYSCLK were the same 168 MHz, so HCLK happened to be the core clock and the
wrong question got the right answer. Here AHBCLKDivider is RCC_HCLK_DIV2: the
core runs at 550 MHz while HCLK is 275 MHz, so passing HCLK would make every
microsecond conversion and every delay come out 2x long. SystemCoreClock is the
CMSIS variable HAL_RCC_ClockConfig() sets to the CM7 core clock, and
SystemClock_Config() has run by the time Board_Init is called.

Consequence of 550 MHz for callers: CYCCNT is 32 bits, so it wraps every
~7.8 s rather than the F407's ~25.6 s, and the 64-bit timeline is reconstructed
by observing those wraps. Anything relying on PLAT_DWT_GetTimeline_* must poll
more than twice as often as it did on the F407, or the timeline silently loses
2^32 cycles per missed wrap.

The BMI088 is two dies in one package with independent register maps and
separate chip selects, so it needs two handles rather than one. They are not
interchangeable: the accelerometer inserts a dummy byte into every read and the
gyroscope does not, so the read paths genuinely differ.

The SPI backend owns both chip-select pins and drives them as part of every
transfer. There is deliberately no separate GPIO entry for either: a second
owner of a chip select desynchronises against the transfer, and a CS that goes
inactive mid-frame aborts it at the sensor.

Both pass the same &hspi2, which is what makes the backend give them a shared
bus-arbitration record so their transfers cannot overlap. Interrupt-driven
rather than DMA: the transfers are a few bytes each, so DMA setup would cost
more than it saves — and on this part that is no longer only an efficiency
argument, because DMA1/DMA2 cannot reach DTCM, where .bss lives.

hspi2, not the F407's hspi1. SPI2 is the only SPI peripheral CubeMX configured
here (PB13 SCK, PC1 MOSI, PC2_C MISO), and the two chip selects it configured —
PC0 and PC3_C — are labelled for this sensor. Confirmed working against the
hardware: both dies answer their who-am-I on these pins.

The SPI2 prescaler is load-bearing: 32, not 8. A BMI088 accepts at most 10 MHz
on SPI. The kernel clock here is 240 MHz, so prescaler 32 gives 7.5 MHz — the
same value the vendor's own example for this board uses — while the 8 that was
configured gave 24 MHz, 2.4x over the limit.

That failure is worth describing because it does not look like a clock problem.
The gyro die still answered correctly (0x0F) while the accelerometer returned a
consistent, plausible-looking 0x23 instead of 0x1E — stable across retries, not
obviously noise. Every SPI call reported success; only the payload was wrong.
The two dies differ because the accelerometer inserts a dummy byte into every
read, so it needs one more bus turnaround to survive. A single device answering
correctly is therefore NOT evidence that the bus rate is legal.

If either die ever fails its ID check, verify this prescaler before suspecting
the wiring.

A SPI instance that is not talking to a SPI device. The status LED is a WS2812
on PA7, which is SPI6_MOSI. It has no clock line and no chip select: it decodes
the width of the high pulse on a single wire, and SPI6 is here only because its
shift register can generate that waveform without a critical section. Hence
NULL for the port and 0 for the pin — the SPI backend accepts a CS-less device,
see IMPL_STM32_SPI_CreateCtx.

The CubeMX settings this depends on, and why they are not obvious. SPI6 must be
Transmit Only Master, and three of its parameters are load-bearing for
dev_ws2812.c's byte-per-bit encoding:

  Kernel clock   -> HSE, 24 MHz. Set in HAL_SPI_MspInit in spi.c, not in
                    main.c: H7's CubeMX puts each peripheral's own clock source
                    in its MspInit and reserves main.c for sources shared
                    between peripherals (PLL2, CKPER). Worth knowing because
                    grepping main.c for it finds nothing and suggests it was
                    never generated.
  Prescaler /4   -> 6.0 MHz, which is DEV_WS2812_SCK_HZ. That constant is the
                    driver's stated requirement; this line and the kernel clock
                    above are what satisfy it. Nothing checks the two agree, so
                    changing either without the other is silent.
  Data Size 8    -> one whole byte per colour bit. CubeMX defaults this to 4
                    bits when the .ioc has no DataSize key, which halves the
                    clock count and produces a waveform the strip cannot decode
                    — with no error anywhere, because HAL_SPI_Init accepts it
                    and the transfer reports success.

All three are in the .ioc (RCC.SPI6CLockSelection, SPI6.BaudRatePrescaler,
SPI6.DataSize). If the LED ever shows the wrong colour or ignores data, check
them in that order.

CubeMX also assigned PA5 to SPI6_SCK. A WS2812 does not use a clock, so that
pin is spent for nothing — harmless today because nothing else claims it.

SPI_XFER_IT here selects nothing, and must not be changed to DMA. dev_ws2812
sends through PLAT_SPI_Send, the blocking path, which ignores this argument
entirely — 124 bytes at 6 MHz is 165 us, too short to be worth an interrupt.
The mode is only consulted by the async calls, and for SPI6 those would not work
as generated: CubeMX enabled no SPI6 interrupt and produced no SPI6_IRQHandler,
so an interrupt-driven transfer would never complete. Switching this to
SPI_XFER_DMA would additionally require a DMA stream and a buffer outside DTCM.
Leave it, and keep using the blocking send.

The telemetry link, PE2/PE3 at 921600. USART10 is the port app_telemetry.c
streams the attitude estimate out of, in VOFA+ justFloat format for plotting.

The baud rate is what sets the achievable frame rate: 921600, eight times
USART1's 115200, which is why the telemetry divider can be what it is. A
32-byte frame is 320 bit-times, so the line carries ~2880 frames a second and
200 Hz uses 7% of it rather than 56%. Raising the frame rate is now a question
of whether anything needs it, not of whether the wire can take it. That number
lives in CubeMX (USART10.BaudRate), so TELEM_DIVIDER in app_telemetry.c is
chosen against it and nothing checks the two agree.

UART_XFER_IT rather than DMA, which is not the obvious choice. DMA is unusable
here regardless of what CubeMX configured: DMA1/DMA2 cannot reach DTCM, and this
linker script puts .bss there, so a send from an ordinary static buffer is
rejected outright by the backend (see dma_reachable in impl_stm32_uart.c).
Fixing that needs an AXI SRAM section in STM32H723xG_flash.ld — a CubeMX-owned
file with no user region around the memory map, so a regeneration would silently
drop it and telemetry would stop with every send returning false.

Interrupt mode has no such constraint and costs one interrupt per byte, which at
921600 is 92 k/s. That is no longer negligible next to the 1 kHz attitude loop,
so it is the reason to watch App_Telemetry_Skipped rather than assume headroom.
The send is still asynchronous, so the task is not blocked for the 350 us a
32-byte frame occupies the wire.

Unlike SPI6, this path works as generated: CubeMX enabled USART10_IRQn at
priority 5 and stm32h7xx_it.c forwards USART10_IRQHandler to HAL_UART_IRQHandler.

TIM12 CH2, not the F407's TIM4 CH3. Only TIM3 (CH4 on PB1) and TIM12 (CH2 on
PB15) are configured on this part, and the F407's buzzer pin PD14/TIM4_CH3 does
not exist in this configuration at all, so the entry had to move to one of the
two. TIM12 is the one whose CubeMX setup is shaped like a tone generator —
prescaler 0 and period 20999, i.e. the full counter range left free for the
frequency to be rewritten — whereas TIM3 is preloaded to a fixed 172 Hz
(Prescaler=80-1, Period=20000 over the 275 MHz APB1 kernel clock) with
autoreload preload enabled, the shape of a servo or a heater where the duty
varies and the frequency does not.

That reasoning was an inference from the timer configuration; it is now
confirmed. The vendor's own CtrBoard-H7_BUZZER example puts the buzzer on PB15
as S_TIM12_CH2 — the same pin, timer and channel this entry already used. The
potential conflict this paragraph used to warn about is therefore resolved
rather than merely unlikely: the buzzer is PB15/TIM12_CH2 and the heater below
is PB1/TIM3_CH4, so both claims hold on separate pins.

Note what the example does not settle. It carries no GPIO_Label either — the
buzzer is identified by the project's purpose, exactly as the heater was — so
this is confirmation from the vendor's own working configuration, not from a
schematic this repository holds. Its period differs too (Prescaler 24-1,
Period 2000-1 for 5 kHz against a 240 MHz kernel, where ours is prescaler 0 and
20999). That difference does not matter and must not be copied: dev_buzzer
rewrites the frequency per note through PLAT_PWM_SetFreqAndDuty, so the .ioc
value is only a starting point, and the wide-open counter is what makes an
arbitrary tone expressible.

There is no clock argument. Which APB domain a timer is on, and whether the RCC
doubles that domain's clock for its timers, are properties of the chip — so the
backend derives the rate from the handle rather than having this file state a
number it has no way to check. See timer_input_clk_hz in impl_stm32_pwm.c.

PB1 / TIM3_CH4, confirmed from the vendor's own example project, not our
schematic. The vendor's CtrBoard-H7_IMU_TempCtrl example
(gitee.com/kit-miao/dm-mc02) drives its BMI088 heater on this exact
pin/timer/channel, and our .ioc already configures PB1 as S_TIM3_CH4 PWM — so
this entry is a confirmed board fact, not the inference the buzzer entry above
still is.

172 Hz here, 1 kHz in the vendor example — deliberately not changed to match.
TIM3 is Prescaler=80-1 / Period=20000 over the 275 MHz APB1 kernel clock, i.e.
~171.9 Hz and 20000 duty steps, where the vendor runs their timer at 1 kHz. A
heater is a resistive load with a sub-second thermal time constant, so a 5.8 ms
PWM period is invisible to it — nothing here calls for touching the CubeMX
timer configuration to chase the vendor's number.

The control loop lives in 01_application/imu/app_imu.c, stepped from the same
task that already reads DEV_BMI088_GetTemperature, at that reading's own 10 Hz
refresh rate rather than the 1 kHz attitude-loop rate.

Parameter storage in the safe sector. Which sector that is comes from the
backend, not from here — it depends on the part's flash layout. It is also the
one value in this file that cannot be checked at runtime: every access is
bounds-tested against the region, so naming the wrong sector is what would let
a bad offset reach the firmware.

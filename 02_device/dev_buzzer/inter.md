# dev_buzzer 接口说明

基于平台 PWM 驱动无源蜂鸣器，以周期 Tick 推进音符和旋律。
公开头文件：[dev_buzzer.h](dev_buzzer.h)。

## 创建与时序

- `DEV_Buzzer_Create(pwm, tick_hz, volume)` 分配实例，失败返回 NULL；PWM 须预先绑定硬件。
- `tick_hz` 是调用 Tick 的实际频率，必须非零；创建后输出静音。
- `DEV_Buzzer_Tick(buz)` 每周期调用一次；停止调用会使当前音符无法按时结束。
- 频率单位 Hz，音符持续时间单位 ms；`volume` 为占空比百分数，限制到 0～100。

## 播放接口

- `DEV_Buzzer_Beep` 播放一个定长音符并替换当前播放；时长为 0 时不操作。
- `DEV_Buzzer_Play` 播放 `DEV_Buzzer_Tone_s` 数组；`loop` 决定是否循环。
- `DEV_BUZZER_REST` 表示休止，`DEV_BUZZER_END` 是时长为 0 的结束项。
- `DEV_Buzzer_PlaySeq` 接受 `UTIL_Seq_Frame_s` 数组，通道 0 为音高，支持渐变音高。
- 两种序列均以 `ms == 0` 结束，数组只被引用，不复制，须存活至播放结束。
- `DEV_Buzzer_Stop` 立即静音并放弃当前序列。
- `DEV_Buzzer_SetVolume` 修改占空比，正在发声时立即生效。
- `DEV_Buzzer_IsPlaying` 查询播放是否活跃；循环序列不会自行进入空闲。

## 生命周期与调用约束

- 当前公开 API 没有销毁函数，适合启动时创建并在整个运行期持有。
- PWM 实例必须持续有效；播放状态由调用者串行访问，避免 Tick 与修改播放并发。
- 头文件提供 `DEV_NOTE_*` 常用音高常量；输出频率仍受 PWM 定时器量化影响。

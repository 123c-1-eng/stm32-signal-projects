# 快速参考卡 - 信号分离装置

## 🔌 引脚定义速查

| 引脚 | 功能       | 方向 | 说明                    |
| ---- | ---------- | ---- | ----------------------- |
| PA0  | ADC1_IN0   | 输入 | 混合信号C输入（0-3.3V） |
| PA4  | AD9833_CS1 | 输出 | AD9833芯片1片选         |
| PA5  | SPI1_SCK   | 输出 | SPI时钟                 |
| PA7  | SPI1_MOSI  | 输出 | SPI数据                 |
| PC4  | AD9833_CS2 | 输出 | AD9833芯片2片选         |
| PE0  | START_KEY  | 输入 | 启动按键（下降沿触发）  |
| PF10 | LED_STATUS | 输出 | 状态指示LED             |

## 🎛️ 关键参数速查

```c
// 在 config.h 中修改

// === 采样参数 ===
#define ADC_BUFFER_SIZE    2048     // 采样点数
#define SAMPLING_RATE      100000   // 100kHz采样率

// === 频率扫描 ===
#define FREQ_SCAN_START    20000    // 20kHz起始
#define FREQ_SCAN_END      100000   // 100kHz结束
#define FREQ_SCAN_STEP_COARSE  5000 // 5kHz粗扫描
#define FREQ_SCAN_STEP_FINE    1000 // 1kHz精扫描

// === 相位跟踪 ===
#define PHASE_UPDATE_MS    500      // 500ms更新周期
#define PHASE_UPDATE_ENABLE 1       // 1=启用, 0=禁用

// === 波形选择 ===
#define DEFAULT_WAVEFORM   0        // 0=正弦, 1=三角, 2=方波

// === 相位偏移 ===
#define DEFAULT_PHASE_OFFSET 0.0f   // 默认0度
```

## 🔍 LED状态指示

| LED状态 | 含义               |
| ------- | ------------------ |
| 快闪5次 | 系统初始化成功     |
| 熄灭    | 等待启动           |
| 常亮    | 正在采样/检测      |
| 快闪3次 | 分离成功           |
| 常亮    | 运行中（相位跟踪） |
| 熄灭    | 错误状态           |

## ⚡ 操作流程

```
1. 上电
   ↓
2. LED快闪5次（初始化）
   ↓
3. LED熄灭（就绪）
   ↓
4. 连接输入信号到PA0
   ↓
5. 按PE0启动键
   ↓
6. LED常亮（检测中，约3秒）
   ↓
7. LED快闪3次（成功）
   ↓
8. LED常亮（运行中）
   ↓
9. 从AD9833输出端获取A'和B'
```

## 🐛 故障速查表

| 问题         | 可能原因     | 快速检查       |
| ------------ | ------------ | -------------- |
| LED不闪烁    | 程序未运行   | 检查下载、电源 |
| 按键无响应   | 中断未配置   | 检查PE0连接    |
| 检测不到信号 | 输入幅度不对 | 示波器测PA0    |
| 输出无信号   | SPI通信失败  | 检查SCK/MOSI   |
| 相位漂移     | 晶振未共享   | 检查MCLK连接   |
| 频率不准     | 采样率错误   | 检查TIM2配置   |

## 📏 测试信号参数

### 基本测试

```
信号A: 50kHz, 1Vpp
信号B: 100kHz, 1Vpp
混合C: A + B
```

### 发挥测试1（5kHz步进）

```
信号A: 25kHz, 1Vpp
信号B: 85kHz, 1Vpp
混合C: A + B
```

### 发挥测试2（三角波）

```
信号A: 50kHz, 1Vpp, 三角波
信号B: 100kHz, 1Vpp, 三角波
混合C: A + B
```

## 🔧 调试命令速查

### Keil调试器

```c
// 在Watch窗口添加：
system_state          // 状态机当前状态
signal_info.freq_a    // 检测到的频率A
signal_info.freq_b    // 检测到的频率B
signal_info.phase_a   // 相位A
signal_info.phase_b   // 相位B
start_flag            // 启动标志
buffer_ready          // 缓冲区就绪标志
```

### 关键断点位置

```c
SignalProcessor_Start()        // 启动时
Goertzel_FindPeaks()           // 频率检测
AD9833_SetFrequency()          // 频率设置
SignalProcessor_UpdatePhase()  // 相位更新
HAL_GPIO_EXTI_Callback()       // 按键中断
```

## 📊 性能基准

| 指标       | 典型值  | 最差值 |
| ---------- | ------- | ------ |
| 采样时间   | 20ms    | 20ms   |
| 粗扫描时间 | 1.5s    | 2s     |
| 精扫描时间 | 1s      | 1.5s   |
| 总检测时间 | 2.5s    | 3.5s   |
| 频率精度   | ±100Hz | ±1kHz |
| 相位精度   | ±1°   | ±2°  |

## 🎯 常用修改

### 1. 加快检测速度

```c
// config.h
#define FREQ_SCAN_STEP_COARSE  10000  // 改为10kHz
#define ADC_BUFFER_SIZE        1024   // 减少采样点
```

### 2. 提高精度

```c
// config.h
#define FREQ_SCAN_STEP_FINE    500    // 改为500Hz
#define ADC_BUFFER_SIZE        4096   // 增加采样点
```

### 3. 改变相位偏移

```c
// signal_processor.c 初始化函数中
signal_info.phase_offset = 90.0f;  // 设置为90度
```

### 4. 改变输出波形

```c
// config.h
#define DEFAULT_WAVEFORM  1  // 改为三角波
```

### 5. 关闭相位跟踪

```c
// config.h
#define PHASE_UPDATE_ENABLE  0  // 禁用相位跟踪
```

## 📐 计算公式

### AD9833频率寄存器

```
FREQ_REG = (目标频率 × 2^28) / 25MHz
```

### AD9833相位寄存器

```
PHASE_REG = (相位角度 / 180°) × 2048
```

### ADC采样率

```
采样率 = 84MHz / (TIM2_PSC+1) / (TIM2_ARR+1)
      = 84MHz / 1 / 840
      = 100kHz
```

### Goertzel频率分辨率

```
Δf = 采样率 / 采样点数
   = 100kHz / 2048
   ≈ 48.8Hz
```

## 🔐 安全检查

### 上电前

- [ ] 电源电压正确（3.3V）
- [ ] 极性正确
- [ ] 无短路
- [ ] 晶振连接正确

### 测试前

- [ ] 输入信号幅度在范围内（0.5-2.8V）
- [ ] 示波器探头10X档
- [ ] 共地连接
- [ ] 启动键可用

### 运行中

- [ ] 芯片温度正常
- [ ] LED指示正常
- [ ] 波形稳定
- [ ] 无异常噪声

## 📞 紧急联系

### 编译错误

→ 查看 `KEIL_SETUP.md`

### 硬件问题

→ 查看 `HARDWARE_GUIDE.md`

### 参数调整

→ 修改 `config.h`

### 算法问题

→ 查看 `goertzel.c` 注释

## 🎓 核心代码片段

### 手动触发检测（调试用）

```c
// 在main.c的USER CODE 2中添加
SignalProcessor_Start();  // 跳过按键直接启动
```

### 强制输出固定频率（测试AD9833）

```c
// 在main.c的USER CODE 2中添加
AD9833_SetFrequency(AD9833_CS1, 50000);
AD9833_SetPhase(AD9833_CS1, 0);
AD9833_SetWaveform(AD9833_CS1, AD9833_OUT_SINE);
```

### 查看检测结果（需串口）

```c
// 在检测完成后添加
printf("Freq A: %lu Hz\n", signal_info.freq_a);
printf("Freq B: %lu Hz\n", signal_info.freq_b);
```

---

**提示**: 将此卡打印出来，放在工作台上方便查阅！

**版本**: v1.0 | **日期**: 2026-07-21

# 信号分离装置 - STM32F407实现

## 系统架构

### 硬件配置
- **MCU**: STM32F407ZGT6 @ 168MHz
- **ADC**: PA0 (ADC1_IN0)，100kHz采样率，DMA传输
- **SPI**: PA5(SCK), PA7(MOSI), PA6(MISO)
- **CS引脚**: PA4 (AD9833_CS1), PC4 (AD9833_CS2)
- **启动键**: PE0 (外部中断，下降沿触发，上拉)
- **状态LED**: PF10

### 软件模块

#### 1. AD9833驱动 (ad9833.c/h)
- 控制两片AD9833 DDS芯片
- 支持频率设置：0.093Hz分辨率
- 支持相位设置：0.088°分辨率
- 支持波形选择：正弦波/三角波/方波
- 共享25MHz晶振，确保相位同步

#### 2. Goertzel算法 (goertzel.c/h)
- 频率检测：5kHz步进扫描20-100kHz
- 精确模式：±2kHz范围1kHz步进
- 相位检测：基于I/Q相关
- 双峰检测：自动识别两个最强频率分量

#### 3. 信号处理器 (signal_processor.c/h)
- 状态机控制：IDLE → SAMPLING → DETECTING → RUNNING
- 自动频率检测
- 实时相位跟踪（500ms更新周期）
- DMA双缓冲机制

## 工作流程

1. **系统初始化**
   - 配置ADC + DMA (2048采样点，100kHz)
   - 初始化两片AD9833
   - LED闪烁5次表示就绪

2. **按下启动键**
   - 开始ADC采样
   - 采集2048点数据（20.48ms）

3. **频率检测阶段**
   - Goertzel扫描20-100kHz
   - 识别两个主频率
   - 精确频率±1kHz

4. **相位检测与输出配置**
   - 检测两个频率的初始相位
   - 配置AD9833_CS1输出A'（频率A，相位A）
   - 配置AD9833_CS2输出B'（频率B，相位B+偏移）
   - LED快闪3次表示成功

5. **运行阶段**
   - 持续ADC采样
   - 每500ms更新一次相位
   - 补偿晶振漂移

## 关键参数

```c
#define ADC_BUFFER_SIZE     2048    // 采样缓冲区
#define SAMPLING_RATE       100000  // 100kHz采样率
#define PHASE_UPDATE_MS     500     // 相位更新周期
#define AD9833_MCLK         25000000UL  // 25MHz晶振
```

## 精度指标

| 指标 | 性能 |
|------|------|
| 频率检测精度 | ±1kHz |
| 频率输出分辨率 | 0.093Hz |
| 相位输出分辨率 | 0.088° |
| 相位跟踪周期 | 500ms |
| 信号检测时间 | < 3秒 |

## 引脚定义（CubeMX配置）

```
输入信号C → PA0 (ADC1_IN0)

SPI1控制AD9833:
├─ PA5: SPI1_SCK
├─ PA7: SPI1_MOSI
├─ PA4: AD9833_CS1 (输出A')
└─ PC4: AD9833_CS2 (输出B')

按键与指示:
├─ PE0: START_KEY (下降沿中断)
└─ PF10: LED_STATUS
```

## 编译说明

### 添加源文件到Keil工程
1. 在Keil中打开 `seperate.uvprojx`
2. 将以下文件添加到工程：
   - Core/Src/ad9833.c
   - Core/Src/goertzel.c
   - Core/Src/signal_processor.c
3. 确保头文件路径包含 `Core/Inc`

### 编译选项
- Optimization: Level 2 (-O2)
- Use MicroLIB: Yes (提供数学函数支持)
- C99 Mode: Yes (支持浮点数学)

## 使用方法

1. **上电初始化**
   - LED快闪5次，然后熄灭表示系统就绪

2. **输入混合信号C**
   - 连接到PA0
   - 幅度范围：0-3.3V（ADC输入）

3. **按下启动键**
   - 系统自动检测频率
   - LED常亮表示正在处理
   - LED快闪3次表示分离成功

4. **输出信号**
   - A': AD9833_CS1输出端
   - B': AD9833_CS2输出端
   - 需要运放电路放大到≥1V

## 运放放大电路建议

```
AD9833输出(0.6Vpp) → 运放×2放大 → 输出(≥1V)

建议使用：
- TLV9062 双运放
- 增益：×2
- 带宽：>1MHz
```

## 发挥功能扩展

### 发挥1：三角波支持
已实现，修改 `signal_processor.c` 中的：
```c
signal_info.waveform = 1;  // 0=正弦, 1=三角
```

### 发挥2：相位控制
修改 `signal_processor.c` 中的：
```c
signal_info.phase_offset = 90.0f;  // 设置B相对A的相位偏移(度)
```

可扩展按键或旋钮控制，分辨率5°。

## 调试信息

可以添加串口输出（未实现）：
```c
printf("Freq A: %lu Hz, Phase: %.1f°\n", signal_info.freq_a, signal_info.phase_a);
printf("Freq B: %lu Hz, Phase: %.1f°\n", signal_info.freq_b, signal_info.phase_b);
```

## 常见问题

### Q1: LED不闪烁
- 检查PF10连接
- 检查系统时钟配置

### Q2: 检测不到信号
- 确认PA0有输入信号
- 检查信号幅度（建议0.5-2.5V）
- 确认频率在20-100kHz范围

### Q3: 输出相位漂移
- 确认两片AD9833共享同一个25MHz晶振
- 检查相位更新周期（可调整PHASE_UPDATE_MS）

### Q4: 编译错误
- 确认添加了数学库支持（-lm）
- 启用C99模式
- 检查所有源文件都已添加到工程

## 性能优化建议

1. **提高频率分辨率**
   - 增加ADC_BUFFER_SIZE到4096
   - 但会增加检测时间

2. **加快检测速度**
   - 减少扫描范围
   - 增加步进大小（牺牲精度）

3. **提高相位精度**
   - 减小PHASE_UPDATE_MS到200ms
   - 使用更高采样率

4. **降低功耗**
   - 检测完成后进入睡眠模式
   - 降低相位更新频率

## 版本信息

- 版本：v1.0
- 日期：2026-07-21
- 作者：信号分离小组
- 方案：中期方案（软件相位跟踪）

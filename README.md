# STM32 Signal Processing & DDS Projects

基于 **STM32F407 / STM32F103** 的信号测量、波形识别、双路信号分离及 DDS（AD9833 / AD9959）驱动工程合集，包含全部自写嵌入式软件源码、CubeMX 工程配置文件（`.ioc`）、Keil MDK 工程配置以及上板校准与调试排坑文档。

> 为保持仓库轻量可读，ST 官方可由 CubeMX 自动生成的 `Drivers/`（HAL / CMSIS）与 Keil 编译中间产物未纳入版本控制；打开各目录下的 `.ioc` 文件点击 **Generate Code** 即可一键还原完整编译环境。

---

## 项目一览

| 目录 | 主控芯片 | 项目定位 | 核心技术与亮点 | 文档入口 |
| :--- | :--- | :--- | :--- | :--- |
| [`recognize/`](./recognize) | STM32F407ZGTx | 周期信号波形识别及参数测量装置（2026 电赛 G 题） | ADC+DMA 8192 点双半区循环缓冲（单帧 4096 点）、多级降采样、TIM2 32 位输入捕获 + 软件迟滞过零测频、DAC 控 AD603 四档自动量程（`-13 / -6 / +5 / +20 dB`）分段系数标定、TJC 串口屏实时波形渲染；上板全流程调通，测量误差 ≤2% | [测量修复与上板校准](./recognize/MEASUREMENT_FIX_NOTES.md) |
| [`seperate/`](./seperate) | STM32F407ZGTx | 双路混合信号分离装置（电赛备赛实战） | STM32F407 + 双 AD9833（SPI）、五态状态机（`IDLE→SAMPLING→DETECTING→RUNNING→ERROR`）、三通道 ADC+DMA 采样、Goertzel 粗/精频谱扫描、谐波折叠波形判别与数字 I/Q 软件相位闭环跟踪 | [项目说明](./seperate/README.md) · [硬件接线](./seperate/HARDWARE_GUIDE.md) · [测试步骤](./seperate/测试步骤.md) |
| [`final/`](./final) | STM32F407ZGTx | AD9833 句柄化重构驱动（F407） | 面向对象的 `SPI_HandleTypeDef` 封装，支持正弦/三角/方波/二分频方波输出及 25 MHz MCLK 频率字计算 | [`MDK-ARM/ad9833.h`](./final/MDK-ARM/ad9833.h) |
| [`ad9959/`](./ad9959) | STM32F407ZGTx | AD9959 多通道 DDS 驱动工程 | 基于 STM32F407 控制 AD9959 通道选择、寄存器写入与频率输出 | [`MDK-ARM/ad9959.h`](./ad9959/MDK-ARM/ad9959.h) |
| [`AD9833/`](./AD9833) | STM32F103C8Tx | AD9833 基础 SPI 驱动工程（F103） | STM32F103 平台 SPI 驱动 AD9833 寄存器（FREQ0/1、PHASE0/1、28 位频率字写入） | [`MDK-ARM/ad9833.h`](./AD9833/MDK-ARM/ad9833.h) |

---

## 核心工程架构速览

### 1. `recognize/` — 周期信号波形识别及参数测量装置
- **`Core/Src/wave_detect.c`**：基于 4096 点双半区帧缓冲完成上下分位点 Vpp 提取（抑制毛刺与过冲）、带迟滞上升沿线性插值测频、占空比计算及基于归一化波形系数与平台占比的波形分类。
- **`Core/Src/ad603.c`**：通过片上 DAC 控制 AD603 增益，按实测 5 点增益曲线与 11 点通道系数做分段线性插值，并实现 4 档自动量程滞回切换与削顶保护。
- **`Core/Src/freq_measure.c`**：TIM2 32 位自由运行输入捕获 + 异常跳变剔除 + 中值滤波 + 内部晶振频偏修正。
- **`Core/Src/tjc_screen.c`**：串口透传至淘晶驰串口屏实时波形控件与测量读数。
- **`MEASUREMENT_FIX_NOTES.md`**：记录 VDDA 实测、三点幅度标定、前端衰减偏置与比较器接入等板级调试避坑经验。

### 2. `seperate/` — 双路混合信号分离装置
- **`Core/Src/signal_processor.c`**：五态状态机统一调度三通道 ADC+DMA 采样、频率/波形检测与周期相位跟踪闭环。
- **`Core/Src/goertzel.c`**：针对目标频段做粗扫 + 精扫双峰提取，并通过奇次谐波折叠比自动判别正弦波与三角波。
- **`Core/Src/ad9833.c` & `Core/Src/hmi.c`**：双片 AD9833 频率/相位独立控制与人机交互接口。

---

## 复现与编译步骤

1. 安装 **STM32CubeMX** 与 **Keil MDK-ARM**（对应 STM32F4xx / STM32F1xx Device Family Pack）。
2. 使用 STM32CubeMX 打开目标子目录下的 `*.ioc` 文件，直接点击 **GENERATE CODE**，自动补齐 `Drivers/` 目录下的 ST 官方 HAL/CMSIS 库。
3. 打开对应 `MDK-ARM/*.uvprojx` 工程编译并烧录至开发板。
4. 硬件连线与上板校准请优先查阅：
   - `recognize/MEASUREMENT_FIX_NOTES.md`
   - `seperate/HARDWARE_GUIDE.md`、`seperate/KEIL_SETUP.md`、`seperate/测试步骤.md`

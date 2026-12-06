# Keil工程配置指南

## 1. 添加源文件到工程

### 打开Keil工程
1. 双击打开 `MDK-ARM\seperate.uvprojx`

### 添加用户源文件
在Project窗口中，右键点击 `Application/User/Core` 组：

**需要添加的.c文件：**
- `Core/Src/ad9833.c`
- `Core/Src/goertzel.c`
- `Core/Src/signal_processor.c`

这些文件应该添加到与 `main.c` 同一组中。

### 确认头文件路径
点击魔术棒图标 → C/C++ → Include Paths，确认包含：
```
../Core/Inc
```

## 2. 编译器设置

### C/C++选项卡
- **Optimization**: Level 2 (-O2)
- **C99 Mode**: 勾选
- **Warnings**: All Warnings

### 定义宏（可选）
在 `Preprocessor Symbols - Define` 中可以添加：
```
USE_HAL_DRIVER
STM32F407xx
ARM_MATH_CM4
```

### 使用MicroLIB
在 `Target` → `Code Generation` 中：
- 勾选 **Use MicroLIB**

这样可以提供 `printf` 和数学函数支持。

## 3. 链接器设置

在 `Linker` 选项卡中：
- **Use Memory Layout from Target Dialog**: 勾选
- **Scatter File**: 默认即可

## 4. 调试设置

### Debug选项卡
- **Use**: ST-Link Debugger（或者你使用的调试器）
- **Settings** → Flash Download → 勾选 `Reset and Run`

## 5. 编译项目

### 编译步骤
1. 点击 `Build` 按钮（F7）
2. 检查输出窗口是否有错误
3. 应该看到：`0 Error(s), X Warning(s)`

### 常见编译错误及解决

#### 错误1: `undefined reference to 'sqrtf'`
**原因**: 未启用数学库
**解决**: 勾选 `Use MicroLIB`

#### 错误2: `cannot open source input file "config.h"`
**原因**: 头文件路径不正确
**解决**: 添加 `../Core/Inc` 到 Include Paths

#### 错误3: `'for' loop initial declarations are only allowed in C99 mode`
**原因**: 未启用C99模式
**解决**: 勾选 C99 Mode

#### 错误4: `multiple definition of 'HAL_ADC_ConvCpltCallback'`
**原因**: 回调函数定义冲突
**解决**: 确保 `HAL_ADC_ConvCpltCallback` 只在 `signal_processor.c` 中定义

## 6. 下载到开发板

### 连接硬件
1. 使用ST-Link连接STM32F407开发板
2. 连接USB供电

### 下载程序
1. 点击 `Download` 按钮（F8）
2. 等待下载完成
3. 程序自动运行

### 验证运行
- LED应该快速闪烁5次，然后熄灭
- 表示系统初始化成功

## 7. 文件结构

```
seperate/
├── Core/
│   ├── Inc/
│   │   ├── main.h
│   │   ├── config.h          ← 配置文件（新增）
│   │   ├── ad9833.h          ← AD9833驱动（新增）
│   │   ├── goertzel.h        ← Goertzel算法（新增）
│   │   ├── signal_processor.h ← 信号处理器（新增）
│   │   └── ...
│   └── Src/
│       ├── main.c
│       ├── ad9833.c          ← AD9833驱动（新增）
│       ├── goertzel.c        ← Goertzel算法（新增）
│       ├── signal_processor.c ← 信号处理器（新增）
│       └── ...
├── Drivers/
│   └── STM32F4xx_HAL_Driver/
├── MDK-ARM/
│   └── seperate.uvprojx      ← Keil工程文件
└── README.md
```

## 8. 内存使用估算

### Flash使用
- HAL库: ~40KB
- 用户代码: ~10KB
- **总计**: ~50KB / 1MB

### RAM使用
- ADC缓冲区: 2048 × 2 = 4KB
- 堆栈: ~2KB
- 全局变量: ~1KB
- **总计**: ~7KB / 192KB

完全够用！

## 9. 优化建议

### 如果Flash不够
在 `C/C++` → `Optimization` 中：
- 选择 `Level 3 (-O3)` 或 `Optimize for Size (-Os)`

### 如果RAM不够
在 `config.h` 中修改：
```c
#define ADC_BUFFER_SIZE  1024  // 减小缓冲区
```

### 如果速度不够快
- 使用 `-Ofast` 优化
- 启用FPU：在 `Target` 中选择 `FPU: Single Precision`

## 10. 调试技巧

### 使用断点
在关键位置设置断点：
- `SignalProcessor_Start()` - 验证启动触发
- `Goertzel_FindPeaks()` - 检查频率检测
- `HAL_ADC_ConvCpltCallback()` - 验证DMA工作

### 查看变量
在调试模式下，添加到Watch窗口：
```c
signal_info.freq_a
signal_info.freq_b
signal_info.phase_a
signal_info.phase_b
system_state
```

### Logic Analyzer（逻辑分析仪）
如果有逻辑分析仪，可以监控：
- PA4 (AD9833_CS1)
- PC4 (AD9833_CS2)
- PA5 (SPI_SCK)
- PA7 (SPI_MOSI)

验证SPI时序是否正确。

## 11. 下一步

配置完成后，请参考：
- `README.md` - 系统架构和使用方法
- `config.h` - 调整参数配置
- 硬件连接文档 - 接线说明

祝你比赛顺利！🎉

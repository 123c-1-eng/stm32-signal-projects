# 软件SPI完整配置指南

## ✅ 已完成的修改

### 1. ad9833.c - 改用软件SPI
- ✅ 移除硬件SPI依赖
- ✅ 添加软件SPI位操作
- ✅ 可配置延时和引脚

### 2. ad9833.h - 引脚配置
- ✅ 添加软件SPI引脚定义
- ✅ 可调节SPI速度

### 3. main.c - 注释掉SPI初始化
- ✅ 注释 `MX_SPI1_Init()`

### 4. 额外文件
- ✅ `ad9833_fast.h` - 快速版本（可选）
- ✅ `SOFTWARE_SPI_GUIDE.md` - 详细说明

## 📋 CubeMX配置步骤

### 方案A：完全移除硬件SPI（推荐）

1. **打开seperate.ioc文件**

2. **配置PA5（原SPI1_SCK）**
   - 左侧引脚列表找到PA5
   - 右键 → Reset
   - 重新配置为 GPIO_Output
   - 参数设置：
     ```
     GPIO output level: Low
     GPIO mode: Output Push Pull
     GPIO Pull-up/Pull-down: No pull-up and no pull-down
     Maximum output speed: High
     User Label: SPI_SCK_SW
     ```

3. **配置PA7（原SPI1_MOSI）**
   - 左侧引脚列表找到PA7
   - 右键 → Reset
   - 重新配置为 GPIO_Output
   - 参数设置：
     ```
     GPIO output level: Low
     GPIO mode: Output Push Pull
     GPIO Pull-up/Pull-down: No pull-up and no pull-down
     Maximum output speed: High
     User Label: SPI_MOSI_SW
     ```

4. **删除SPI1外设**
   - 在左侧Connectivity中点击SPI1
   - 将Mode设置为 Disable

5. **保存并重新生成代码**
   - File → Save
   - Project → Generate Code

### 方案B：保留硬件SPI配置（备用）

如果你想保留硬件SPI作为备用，只需：

1. 保持SPI1配置不变
2. 在main.c中注释 `MX_SPI1_Init()`
3. PA5/PA7仍然配置为SPI功能，软件也可以操作

## 🔌 引脚连接

```
STM32F407           AD9833_1          AD9833_2
─────────────────────────────────────────────
PA5 (SCK)    ───┬──► SCLK       ┌──► SCLK
PA7 (MOSI)   ───┼──► SDATA      │─► SDATA
                │                │
PA4 (CS1)    ─────► FSYNC       │
PC4 (CS2)    ───────────────────┴──► FSYNC

3.3V         ───┬──► VCC        ┌──► VCC
GND          ───┼──► GND        │──► GND
                │                │
25MHz晶振    ───┴──► MCLK       └──► MCLK (共享！)
```

## ⚙️ 速度调节

在 `ad9833.h` 中修改：

```c
#define AD9833_SPI_DELAY_CYCLES 10  // 当前值
```

**调节建议：**
- `5` - 约0.5us，SPI ~1MHz，最快
- `10` - 约1us，SPI ~500kHz，**标准**（推荐）
- `20` - 约2us，SPI ~250kHz，最稳定
- `50` - 约5us，SPI ~100kHz，调试用

## 🚀 性能对比

| 版本 | 速度 | 代码大小 | 稳定性 | 使用场景 |
|------|------|---------|--------|---------|
| 标准软件SPI | 中等 | 小 | 好 | **推荐使用** |
| 快速软件SPI | 快 | 中 | 好 | 需要高速时 |
| 硬件SPI | 最快 | 最小 | 不稳定 | 不推荐 |

## 📝 使用方法

### 标准版本（当前代码）

无需额外操作，直接使用：

```c
AD9833_Init();
AD9833_SetFrequency(AD9833_CS1, 50000);
AD9833_SetPhase(AD9833_CS1, 0);
AD9833_SetWaveform(AD9833_CS1, AD9833_OUT_SINE);
```

### 快速版本（可选）

如果需要更快的速度，修改 `ad9833.c`：

1. 在文件开头添加：
```c
#include "ad9833_fast.h"
```

2. 替换 `AD9833_WriteData` 函数：
```c
static void AD9833_WriteData(AD9833_CS_TypeDef cs, uint16_t data)
{
    // 选择芯片
    if (cs == AD9833_CS1) {
        AD9833_CS1_LOW();
    } else {
        AD9833_CS2_LOW();
    }

    // 快速发送数据
    AD9833_FastWrite16(data);

    // 取消选择
    if (cs == AD9833_CS1) {
        AD9833_CS1_HIGH();
    } else {
        AD9833_CS2_HIGH();
    }
}
```

## 🐛 测试验证

### 1. 基本测试

在 `main.c` 的 `USER CODE BEGIN 2` 后面添加：

```c
// 测试AD9833软件SPI
AD9833_SetFrequency(AD9833_CS1, 50000);
AD9833_SetWaveform(AD9833_CS1, AD9833_OUT_SINE);
HAL_Delay(1000);

// 用示波器观察AD9833输出应该有50kHz正弦波
```

### 2. 示波器验证SPI时序

用示波器同时观察：
- **CH1**: PA5 (SCK) - 应该看到时钟脉冲
- **CH2**: PA7 (MOSI) - 应该看到数据变化
- **CH3**: PA4 (CS1) - 低电平期间传输

**正常波形特征：**
```
CS  ‾‾‾‾\____________________/‾‾‾‾
           ↓ 16个时钟周期 ↓
SCK ______/‾\__/‾\__/‾\__/‾\_______
           ↑   ↑   ↑   ↑
MOSI ======X===X===X===X==========
          D15 D14 ... D1 D0
```

### 3. 频率准确性测试

```c
// 测试多个频率
uint32_t test_freqs[] = {20000, 50000, 75000, 100000};

for (int i = 0; i < 4; i++) {
    AD9833_SetFrequency(AD9833_CS1, test_freqs[i]);
    HAL_Delay(500);
    // 用频率计测量AD9833输出
}
```

## ⚠️ 常见问题

### Q1: 编译错误 "undefined reference to hspi1"

**原因**: 代码中还在引用硬件SPI

**解决**: 
- 确认使用最新的 `ad9833.c`（已移除 `extern SPI_HandleTypeDef hspi1;`）
- 确认 `main.c` 中已注释 `MX_SPI1_Init()`

### Q2: AD9833无输出

**检查清单**:
- [ ] PA5/PA7是否配置为GPIO输出
- [ ] PA4/PC4片选是否正常
- [ ] AD9833供电是否正常（3.3V）
- [ ] 25MHz晶振是否工作
- [ ] 用示波器看PA5是否有时钟

### Q3: 输出频率不准

**可能原因**:
- SPI速度太快，数据错误
- 增大 `AD9833_SPI_DELAY_CYCLES` 到20或更高

### Q4: 输出有毛刺/噪声

**解决方法**:
- 缩短接线长度
- 加去耦电容（100nF靠近AD9833）
- 使用屏蔽线

### Q5: 性能不够

**优化方案**:
1. 使用 `ad9833_fast.h` 中的快速版本
2. 减小 `AD9833_SPI_DELAY_CYCLES`
3. 开启编译器优化（-O2或-O3）

## 📊 时序参数

### AD9833 SPI要求

| 参数 | 最小值 | 典型值 | 最大值 | 单位 |
|------|--------|--------|--------|------|
| SCK频率 | - | 5 | 40 | MHz |
| 建立时间 | 10 | - | - | ns |
| 保持时间 | 10 | - | - | ns |
| CS有效时间 | 20 | - | - | ns |

### 软件SPI性能

| 延时设置 | SCK频率 | 传输时间(16位) | 备注 |
|---------|---------|---------------|------|
| 5 | ~1 MHz | ~16 us | 快速 |
| 10 | ~500 kHz | ~32 us | **推荐** |
| 20 | ~250 kHz | ~64 us | 稳定 |
| 50 | ~100 kHz | ~160 us | 调试 |

## 🔄 硬件SPI对比

如果将来想切回硬件SPI：

### 优点
- 速度快（可达20Mbps）
- CPU占用低
- 可使用DMA

### 缺点
- 不稳定（你的问题）
- 配置复杂
- 调试困难

### 切换方法
1. 在CubeMX中重新启用SPI1
2. 恢复 `ad9833.c` 中的硬件SPI代码
3. 取消注释 `main.c` 中的 `MX_SPI1_Init()`

## 📖 参考资料

- AD9833数据手册：SPI时序图（第15页）
- STM32F4参考手册：GPIO章节
- 软件SPI原理：位操作实现SPI协议

## ✅ 检查清单

配置完成后检查：

- [ ] ad9833.c 已更新为软件SPI版本
- [ ] ad9833.h 中引脚定义正确
- [ ] main.c 中注释了 `MX_SPI1_Init()`
- [ ] CubeMX中PA5/PA7配置为GPIO输出
- [ ] 编译无错误
- [ ] 下载到板子
- [ ] 示波器验证SPI时序正确
- [ ] AD9833输出正常

---

**状态**: ✅ 软件SPI配置完成

**建议**: 先用标准版本测试，如果速度不够再换快速版本

**技术支持**: 参考 `SOFTWARE_SPI_GUIDE.md` 和 `ad9833_fast.h`

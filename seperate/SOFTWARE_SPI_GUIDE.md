# AD9833软件SPI配置说明

## 问题说明

AD9833硬件SPI驱动不稳定，改用GPIO软件模拟SPI。

## 修改内容

### 1. CubeMX配置修改

**原配置（硬件SPI）：**
- PA5: SPI1_SCK
- PA7: SPI1_MOSI
- PA6: SPI1_MISO（实际不用）

**新配置（软件SPI）：**
需要在CubeMX中将PA5和PA7改为普通GPIO输出：

```
PA5 → GPIO_Output（原SPI1_SCK）
  - Output Level: Low
  - Mode: Output Push Pull
  - Pull: No pull-up and no pull-down
  - Speed: High

PA7 → GPIO_Output（原SPI1_MOSI）
  - Output Level: Low
  - Mode: Output Push Pull
  - Pull: No pull-up and no pull-down
  - Speed: High

PA6 → 不使用（可配置为GPIO_Input或不配置）
```

### 2. 代码修改

`ad9833.c` 已修改为软件SPI实现：

**核心改动：**
- 移除了 `extern SPI_HandleTypeDef hspi1;`
- 添加了 `AD9833_SPI_Delay()` 延时函数
- 添加了 `AD9833_SPI_WriteByte()` 位操作函数
- 修改了 `AD9833_WriteData()` 使用软件SPI

**时序说明：**
```
FSYNC ‾‾‾‾\___________________/‾‾‾‾
              ↓ 16位数据 ↓
SCK   ____/‾\__/‾\__/‾\__/‾\____
              ↑       ↑
MOSI  ====X===X===X===X===X====
         D15 D14 ...  D1  D0
```

AD9833 SPI模式：
- CPOL = 0（时钟空闲为低）
- CPHA = 1（第二个边沿采样，即上升沿）
- MSB先发送
- 16位数据传输

### 3. main.c修改

如果使用软件SPI，main.c中不需要SPI初始化：

```c
// 注释掉或删除SPI初始化
// MX_SPI1_Init();  // ← 可以注释掉
```

但保留GPIO初始化：
```c
MX_GPIO_Init();  // ← 必须保留
```

### 4. 引脚定义

当前代码硬编码了引脚：
```c
// SCK = PA5 = GPIOA, GPIO_PIN_5
// MOSI = PA7 = GPIOA, GPIO_PIN_7
// CS1 = PA4 = AD9833_CS1_GPIO_Port, AD9833_CS1_Pin
// CS2 = PC4 = AD9833_CS2_GPIO_Port, AD9833_CS2_Pin
```

如果你的引脚不同，需要修改 `ad9833.c` 中的引脚定义。

### 5. 速度调整

如果SPI通信不稳定，调整延时：

```c
static void AD9833_SPI_Delay(void)
{
    for (volatile uint32_t i = 0; i < 10; i++);  // 当前约1us
    // 增大数字 = 更慢更稳定
    // 减小数字 = 更快但可能不稳定
}
```

**推荐值：**
- 快速：`i < 5`（约0.5us，SPI速率~1MHz）
- 标准：`i < 10`（约1us，SPI速率~500kHz）
- 稳定：`i < 20`（约2us，SPI速率~250kHz）

### 6. 示波器验证

用示波器观察PA5（SCK）和PA7（MOSI）：

**正常波形：**
```
PA5(SCK): 方波，每次传输16个脉冲
PA7(MOSI): 数据位变化
PA4(CS1): 低电平期间传输数据
```

**时序要求：**
- SCK频率：100kHz - 5MHz（典型500kHz）
- 建立时间：>10ns
- 保持时间：>10ns

### 7. 故障排查

#### 问题1：输出无信号
**检查：**
- PA5是否有时钟波形
- PA7是否有数据变化
- PA4/PC4片选是否正常

#### 问题2：频率不准
**可能原因：**
- 延时太短，数据传输错误
- 增加 `AD9833_SPI_Delay()` 延时

#### 问题3：输出有毛刺
**可能原因：**
- 接线太长，信号完整性差
- 缩短接线，加去耦电容

### 8. 性能对比

| 模式 | 速度 | 稳定性 | 占用CPU |
|------|------|--------|---------|
| 硬件SPI | 快 | 不稳定 | 低（DMA） |
| 软件SPI | 较快 | 稳定 | 较高 |

软件SPI每次传输16位约需：
- 延时10: ~40us
- 延时20: ~80us
- 对系统影响：<1%（偶尔调用）

### 9. 测试代码

在 `main.c` 的 `USER CODE BEGIN 2` 中添加测试：

```c
// 测试软件SPI
AD9833_SetFrequency(AD9833_CS1, 50000);  // 50kHz
HAL_Delay(100);
AD9833_SetFrequency(AD9833_CS1, 100000); // 100kHz
HAL_Delay(100);

// 用示波器观察AD9833输出端
// 应该看到频率从50kHz变为100kHz
```

### 10. 优化建议

如果软件SPI还是有问题，可以尝试：

#### 方案A：调整时钟相位
修改位操作顺序（CPHA=0）：
```c
// 先设置数据，再拉高时钟
if (data & 0x80) {
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_SET);
} else {
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_RESET);
}
HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);  // 上升沿
HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET); // 下降沿
```

#### 方案B：使用宏定义加速
```c
#define SPI_SCK_LOW()   GPIOA->BSRR = GPIO_PIN_5 << 16
#define SPI_SCK_HIGH()  GPIOA->BSRR = GPIO_PIN_5
#define SPI_MOSI_LOW()  GPIOA->BSRR = GPIO_PIN_7 << 16
#define SPI_MOSI_HIGH() GPIOA->BSRR = GPIO_PIN_7
```

直接操作寄存器，速度更快。

---

## 总结

✅ 已修改为软件SPI  
✅ 无需硬件SPI外设  
✅ 更稳定可靠  
⚠️ 需要在CubeMX中将PA5/PA7改为GPIO输出  
⚠️ 可根据实际情况调整延时

如果还有问题，请检查：
1. PA5/PA7是否配置为GPIO输出
2. 示波器观察时序是否正确
3. AD9833供电是否正常
4. 25MHz晶振是否工作

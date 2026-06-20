# CAN协议说明

本文档描述STM32-Tillage-Attitude-Monitor项目使用的CAN协议数据格式。

---

## 📋 协议概述

本项目通过CAN总线发送MPU6050的姿态数据（俯仰角、横滚角、偏航角）。

- **CAN ID**: 可配置（默认0x123，标准帧）
- **数据长度**: 8字节
- **数据速率**: 50Hz（每20ms发送一帧）
- **波特率**: 500Kbps

---

## 📊 数据格式

### 姿态数据包（ID: 0x123）

| 字节 | 名称 | 类型 | 说明 |
|------|------|------|------|
| 0-1  | Pitch | int16_t | 俯仰角（单位: 0.01°） |
| 2-3  | Roll  | int16_t | 横滚角（单位: 0.01°） |
| 4-5  | Yaw   | int16_t | 偏航角（单位: 0.01°） |
| 6-7  | 保留 | uint16_t | 预留扩展使用 |

**数据格式**: 小端模式（Little-Endian）  
**数值范围**:
- Pitch: -18000 ~ +18000（对应 -180.00° ~ +180.00°）
- Roll:  -18000 ~ +18000（对应 -180.00° ~ +180.00°）
- Yaw:   -18000 ~ +18000（对应 -180.00° ~ +180.00°）

---

## 📟 示例数据

### 示例1: 水平静止状态
```
CAN ID:  0x123（标准帧）
DLC:     8字节
Data:    0x00 0x00  0x00 0x00  0x00 0x00  0x00 0x00

解析:
  Pitch = (int16_t)(0x0000) = 0      → 0.00°
  Roll  = (int16_t)(0x0000) = 0      → 0.00°
  Yaw   = (int16_t)(0x0000) = 0      → 0.00°
```

### 示例2: 向前倾斜15度
```
CAN ID:  0x123（标准帧）
DLC:     8字节
Data:    0x5C 0x3C  0x00 0x00  0x00 0x00  0x00 0x00

解析:
  Pitch = (int16_t)(0x3C5C) = 1500   → 15.00°
  Roll  = (int16_t)(0x0000) = 0      → 0.00°
  Yaw   = (int16_t)(0x0000) = 0      → 0.00°
```

### 示例3: 负角度（向后倾斜-20度）
```
CAN ID:  0x123（标准帧）
DLC:     8字节
Data:    0x30 0xD4  0x00 0x00  0x00 0x00  0x00 0x00

解析:
  Pitch = (int16_t)(0xD430) = -2000  → -20.00°
  Roll  = (int16_t)(0x0000) = 0      → 0.00°
  Yaw   = (int16_t)(0x0000) = 0      → 0.00°
```

**负数表示**: 使用补码表示法，例如 -2000 = 0xD430（十六进制）

---

## 🔢 数据解析代码

### C语言解析示例

```c
#include <stdint.h>
#include <stdio.h>

// CAN消息结构体
typedef struct
{
    uint32_t id;       // CAN ID
    uint8_t  dlc;      // 数据长度
    uint8_t  data[8];  // 数据缓冲区
} CanRxMsg;

// 解析姿态数据
void Parse_Attitude_Data(CanRxMsg *msg)
{
    if(msg->id != 0x123) return;
    
    // 小端模式解析
    int16_t pitch = (int16_t)((msg->data[1] << 8) | msg->data[0]);
    int16_t roll  = (int16_t)((msg->data[3] << 8) | msg->data[2]);
    int16_t yaw   = (int16_t)((msg->data[5] << 8) | msg->data[4]);
    
    // 转换为实际角度
    float pitch_deg = pitch / 100.0f;
    float roll_deg  = roll  / 100.0f;
    float yaw_deg   = yaw   / 100.0f;
    
    printf("Pitch: %.2f°, Roll: %.2f°, Yaw: %.2f°\r\n",
           pitch_deg, roll_deg, yaw_deg);
}
```

### Python解析示例（使用python-can库）

```python
import can

def parse_attitude_data(can_msg):
    if can_msg.arbitration_id != 0x123:
        return None
    
    # 小端模式解析
    pitch = int.from_bytes(can_msg.data[0:2], byteorder='little', signed=True)
    roll  = int.from_bytes(can_msg.data[2:4], byteorder='little', signed=True)
    yaw   = int.from_bytes(can_msg.data[4:6], byteorder='little', signed=True)
    
    return {
        'pitch': pitch / 100.0,
        'roll':  roll  / 100.0,
        'yaw':   yaw   / 100.0
    }

# 使用python-can接收数据
bus = can.interface.Bus(channel='can0', bustype='socketcan')

for msg in bus:
    attitude = parse_attitude_data(msg)
    if attitude:
        print(f"Pitch: {attitude['pitch']:.2f}°, "
              f"Roll: {attitude['roll']:.2f}°, "
              f"Yaw: {attitude['yaw']:.2f}°")
```

---

## 🔧 CAN ID配置

### 修改CAN ID

编辑 `User/main.c` 中的 `CAN_Send_Attitude()` 函数：

```c
void CAN_Send_Attitude(float pitch, float roll, float yaw)
{
    CanTxMsg tx_msg;
    
    tx_msg.StdId = 0x123;  // ← 改成你想要的CAN ID（0x000 ~ 0x7FF）
    tx_msg.IDE = 0;         // 标准帧（11位ID）
    tx_msg.RTR = 0;         // 数据帧
    tx_msg.DLC = 8;
    
    // ... 填充数据 ...
    
    CAN_Transmit(CAN1, &tx_msg);
}
```

---

## ⚡ 数据速率配置

默认数据速率为50Hz（每20ms发送一帧）。修改方法：

编辑 `User/main.c` 中TIM3的中断回调函数，在定时器中断中发送CAN数据：

```c
// TIM3中断回调（每20ms调用一次）
void TIM3_IRQHandler(void)
{
    if(TIM_GetITStatus(TIM3, TIM_IT_Update) == SET)
    {
        // 读取姿态数据并发送CAN
        if(mpu_dmp_get_data(&pitch, &roll, &yaw) == 0)
        {
            CAN_Send_Attitude(pitch, roll, yaw);
        }
        TIM_ClearITPendingBit(TIM3, TIM_IT_Update);
    }
}
```

---

## 📈 CAN总线负载计算

假设：
- CAN波特率: 500Kbps
- 本设备数据速率: 50Hz
- 每帧数据: ~64 bit（ID + DLC + 8字节数据 + CRC等）

**计算**:
```
本设备占用带宽 = 50帧/s × 64 bit/帧 = 3200 bit/s
总线负载 = 3200 / 500000 × 100 = 0.64%
```

结论：单个设备占用带宽很小，可以同时连接多个设备。

---

## 🚨 注意事项

1. **CAN ID冲突**: 确保总线上每个设备的CAN ID唯一
2. **总线负载**: 不要超过70%总线负载，否则可能丢包
3. **终端电阻**: CAN总线两端必须各接1个120Ω终端电阻
4. **波特率匹配**: 总线上所有设备的CAN波特率必须一致
5. **数据范围**: 姿态角度范围为 -180.00° ~ +180.00°

---

## 📚 参考资料

1. **CAN总线协议**: [ISO 11898](https://www.iso.org/standard/63648.html)
2. **python-can库**: [python-can文档](https://python-can.readthedocs.io/)
3. **STM32 CAN外设**: [STM32参考手册 - CAN章节](https://www.st.com/resource/en/reference_manual/)

---

**最后更新**: 2026-06-20

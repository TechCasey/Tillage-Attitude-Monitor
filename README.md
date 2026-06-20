# STM32-Tillage-Attitude-Monitor

**基于STM32 + MPU6050的农机深松深翻作业姿态监测演示项目**

---

## 📖 项目简介

本项目基于STM32F103，通过I2C接口读取MPU6050姿态传感器数据，使用DMP硬件解算俯仰角(Pitch)和横滚角(Roll)，实时监测深松深翻农机具的作业姿态，并通过CAN总线将姿态数据上报。

### 主要功能
- ✅ MPU6050姿态检测 (I2C接口 + DMP硬件解算)
- ✅ 俯仰角/横滚角实时计算
- ✅ CAN总线数据上报
- ✅ 串口调试输出
- ✅ 独立看门狗 (IWDG) 防止程序跑飞
- ✅ 定时采样 (20ms/50Hz)

### 硬件平台
- **MCU**: STM32F103C8T6
- **传感器**: MPU6050 (6轴姿态传感器)
- **通信接口**: CAN总线 (需外接TJA1050收发器)
- **调试接口**: USART串口

---

## 🔧 硬件连接

### STM32F103 ↔ MPU6050 (I2C接口)

| MPU6050引脚 | 说明 | STM32引脚 | 备注 |
|------------|------|-----------|------|
| VCC | 电源正 (3.3V) | 3.3V | 不可接5V！ |
| GND | 电源地 | GND | - |
| SCL | I2C时钟线 | PB6 (I2C1_SCL) | 需4.7kΩ上拉电阻 |
| SDA | I2C数据线 | PB7 (I2C1_SDA) | 需4.7kΩ上拉电阻 |
| INT | 数据就绪中断 | PB5 (可选) | DMP中断输出 |

### STM32F103 ↔ TJA1050 (CAN收发器)

| TJA1050引脚 | STM32引脚 | 备注 |
|-------------|-----------|------|
| RXD | PA11 (CAN_RX) | - |
| TXD | PA12 (CAN_TX) | - |
| CANH | CAN总线H | 需120Ω终端电阻 |
| CANL | CAN总线L | 需120Ω终端电阻 |

### LED状态指示

| LED | STM32引脚 | 说明 |
|-----|-----------|------|
| LED1 | PA0 | 系统运行指示 (闪烁) |
| LED2 | PA1 | 错误指示 (DMP初始化失败时闪烁) |

---

## 📂 目录结构

```
STM32-Tillage-Attitude-Monitor/
├── Doc/                          # 文档
│   ├── README.md                 # 本文件
│   ├── Hardware.md               # 硬件连接详细说明
│   └── Protocol.md               # CAN协议说明
├── Driver/                       # 驱动层
│   ├── MPU6050/                 # MPU6050驱动
│   │   ├── mpu6050.c/h         # MPU6050底层驱动
│   │   ├── mpuiic.c/h          # I2C底层时序
│   │   └── eMPL/                # DMP驱动 (Invensense官方)
│   │       ├── inv_mpu.c/h
│   │       └── inv_mpu_dmp_motion_driver.c/h
│   ├── CAN/                     # CAN驱动
│   ├── LED/                     # LED驱动
│   ├── TIMER/                   # 定时器驱动
│   └── USART/                   # 串口驱动
├── Core/                         # STM32核心文件
├── User/                         # 应用层
│   ├── main.c                   # 主程序
│   └── main.h
├── STM32F10x_Firmware_Library/  # STM32标准外设库
└── .gitignore
```

---

## 🚀 快速开始

### 1. 硬件准备
- STM32F103开发板
- MPU6050模块
- TJA1050 CAN收发器模块 (可选)
- USB-TTL串口模块

### 2. 软件准备
- Keil uVision5
- STM32F10x标准外设库
- ST-Link v2下载器

### 3. 编译和下载
1. 打开 `User/` 目录下的Keil工程文件
2. 编译工程 (Build)
3. 使用ST-Link下载到STM32

### 4. 运行
1. 打开串口调试助手 (波特率115200)
2. 复位STM32
3. 观察串口输出的姿态角度数据
4. 观察LED1每秒闪烁 (系统正常运行)

---

## 📊 核心代码说明

### 主循环 (main.c)

```c
int main(void)
{
    SYS_Init();  // 系统初始化
    
    while(1)
    {
        MPU_Read();    // 读取MPU6050姿态数据
        IWDG_Feed();  // 喂独立看门狗
    }
}
```

### 系统初始化 (SYS_Init)

```c
void SYS_Init(void)
{
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    delay_init();
    uart_init(115200);
    MPU_Init();
    
    // 初始化DMP
    while(mpu_dmp_init())
    {
        LED1 = !LED1; delay_ms(50);
        printf("DMP init failed!\r\n");
    }
    
    // 初始化CAN
    CAN_Mode_Init(CAN_SJW_1tq, CAN_BS2_8tq,
                  CAN_BS1_9tq, 8, CAN_Mode_Normal);
    
    // 初始化定时器 (20ms中断)
    TIM3_Int_Init(199, 7199);
    
    // 初始化独立看门狗 (3.2s超时)
    IWDG_Init(IWDG_Prescaler_128, 1000);
    
    printf("Initialization succeed!\r\n");
}
```

### 姿态数据读取 (MPU_Read)

```c
void MPU_Read(void)
{
    if(mpu_dmp_get_data(&pitch, &roll, &yaw) == 0)
    {
        // 读取成功，通过CAN上报
        CAN_Send_Attitude(pitch, roll, yaw);
        
        // 调试输出
        printf("Pitch: %.2f, Roll: %.2f, Yaw: %.2f\r\n",
               pitch, roll, yaw);
    }
}
```

---

## 📋 CAN协议说明

### 姿态数据包 (ID: 可配置，默认0x123)

| 字节 | 内容 | 类型 | 说明 |
|------|------|------|------|
| 0-1  | Pitch | int16_t | 俯仰角 (单位: 0.01°) |
| 2-3  | Roll  | int16_t | 横滚角 (单位: 0.01°) |
| 4-5  | Yaw   | int16_t | 偏航角 (单位: 0.01°) |
| 6-7  | 保留 | uint16_t | 预留扩展使用 |

**数据示例**:
```
CAN ID:  0x123
DLC:     8
Data:    0x5C 0x3C  0x00 0x00  0x00 0x00  0x00 0x00

解析:
  Pitch = 1500  → 15.00°
  Roll  = 0     →  0.00°
  Yaw   = 0     →  0.00°
```

---

## 🔥 可学习的技术点

1. **I2C通信**: 如何通过I2C读取MPU6050寄存器
2. **DMP使用**: 使用MPU6050内置DMP硬件进行姿态解算
3. **CAN总线**: STM32 CAN外设配置和数据发送
4. **独立看门狗**: IWDG防止程序跑飞
5. **定时器中断**: TIM3产生精确20ms采样周期

---

## ⚠️ 注意事项

1. **MPU6050供电**: 必须使用3.3V，接5V会烧坏传感器
2. **I2C上拉**: SCL和SDA必须接4.7kΩ上拉电阻
3. **CAN终端电阻**: CAN总线两端必须各接120Ω终端电阻
4. **DMP初始化**: 如果DMP初始化失败，检查MPU6050的I2C地址 (AD0引脚)

---

## 📚 参考资料

1. **STM32F103数据手册**: [ST官方](https://www.st.com/)
2. **MPU6050 Datasheet**: [Invensense官方](https://invensense.tdk.com/)
3. **CAN总线协议**: [ISO 11898](https://www.iso.org/standard/63648.html)

---

## 📄 许可证

本项目代码仅供参考学习使用。  
MPU6050 DMP驱动库版权归Invensense所有。

---

## ✉️ 联系作者

如有问题或建议，欢迎提交Issue或Pull Request！

**GitHub**: [TechCasey/STM32-Tillage-Attitude-Monitor](https://github.com/TechCasey/STM32-Tillage-Attitude-Monitor)

---

**最后更新**: 2026-06-20

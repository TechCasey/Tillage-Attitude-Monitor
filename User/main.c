/**
 ******************************************************************************
 * @file    main.c
 * @version V1.0
 * @date    2024-01-01
 * @brief   STM32 + MPU6050 姿态监测主程序
 ******************************************************************************
 */
#include "main.h"

/* 全局变量定义 */
float pitch, roll, yaw;          // 姿态角度
short aacx, aacy, aacz;         // 加速度计原始数据
short gyrox, gyroy, gyroz;      // 陀螺仪原始数据
short temp;                       // 温度值

extern uint8_t PrintfFlag;

/* 结构体定义 */
struct MPU6050_Struct
{
    u8 flag;       // 数据采集成功标志位
    u8 speed;      // 采样计数
} mpu6050;


/**
 * @brief  简单延时函数 (ms)
 * @param  nms: 延时毫秒数
 * @retval None
 */
void Delay_ms(u32 nms)
{
    while(nms > 0)
    {
        delay_us(1000);
        nms--;
    }
}


/**
 * @brief  主函数
 * @param  None
 * @retval int
 */
int main(void)
{
    SYS_Init();   // 系统初始化

    while(1)      // 主循环
    {
        MPU_Read();   // 读取MPU6050姿态数据
        IWDG_Feed(); // 喂独立看门狗

        /* 串口打印输出 (由PrintfFlag控制，每500ms打印一次) */
        if(PrintfFlag == 1)
        {
            PrintfFlag = 0;
            printf("Pitch:%.2f Roll:%.2f Yaw:%.2f\r\n", pitch, roll, yaw);
        }
    }
}


/**
 * @brief  系统初始化函数
 * @param  None
 * @retval None
 */
void SYS_Init(void)
{
    /* 中断优先级分组配置 */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

    /* 硬件初始化 */
    delay_init();       // 延时函数初始化
    uart_init(115200);  // 串口初始化 (波特率115200)
    MPU_Init();         // MPU6050硬件初始化

    /* 延时等待MPU6050上电稳定 */
    delay_ms(99);

    /* 初始化DMP (数字运动处理器) */
    while(mpu_dmp_init())
    {
        LED1 = !LED1;
        delay_ms(50);
        LED1 = !LED1;     // LED闪烁指示初始化失败
        printf("DMP Initialization failed!\r\n");
    }
    printf("DMP Initialization succeed!\r\n");

    /* CAN总线初始化 (波特率500Kbps) */
    CAN_Mode_Init(CAN_SJW_1tq, CAN_BS2_8tq,
                  CAN_BS1_9tq, 8, CAN_Mode_Normal);

    /* 打印编译时间 */
    printf("Compile time:%s %s\r\n", __DATE__, __TIME__);
    printf("System Initialization succeed!\r\n");

    delay_ms(999);    // 延时等待打印完成

    /* 结构体初始化 */
    mpu6050.flag = 0;
    mpu6050.speed = 0;

    /* TIM3定时器初始化 (产生20ms周期中断) */
    TIM3_Int_Init(199, 7199);

    /* 独立看门狗初始化 (超时时间3.2秒) */
    IWDG_Init(IWDG_Prescaler_128, 1000);
}


/**
 * @brief  MPU6050数据读取和处理
 * @param  None
 * @retval None
 */
void MPU_Read(void)
{
    /* 使用DMP获取姿态数据 */
    if(mpu_dmp_get_data(&pitch, &roll, &yaw) == 0)
    {
        /* 读取温度值 */
        temp = MPU_Get_Temperature();

        /* 读取加速度计原始数据 */
        MPU_Get_Accelerometer(&aacx, &aacy, &aacz);

        /* 读取陀螺仪原始数据 */
        MPU_Get_Gyroscope(&gyrox, &gyroy, &gyroz);

        /* 采样计数 */
        mpu6050.speed++;

        /* 每采样1次，设置数据有效标志位 */
        if(mpu6050.speed == 1)
        {
            mpu6050.flag = 1;    // 数据有效
            mpu6050.speed = 0;    // 计数清零
        }
    }
    else   /* DMP读取失败 */
    {
        mpu6050.flag = 0;    // 数据无效
    }
}


/**
 * @brief  CAN发送姿态数据 (示例函数，需根据硬件完善)
 * @param  pitch: 俯仰角 (单位: 0.01°)
 * @param  roll:  横滚角 (单位: 0.01°)
 * @param  yaw:   偏航角 (单位: 0.01°)
 * @retval None
 */
void CAN_Send_Attitude(float pitch, float roll, float yaw)
{
    CanTxMsg tx_msg;

    /* 填充CAN消息 */
    tx_msg.StdId = 0x123;      // 标准帧ID (可修改)
    tx_msg.IDE   = 0;           // 标准帧
    tx_msg.RTR   = 0;           // 数据帧
    tx_msg.DLC   = 8;           // 数据长度8字节

    /* 将浮点数转换为int16_t (放大100倍，精度0.01°) */
    int16_t p = (int16_t)(pitch * 100.0f);
    int16_t r = (int16_t)(roll  * 100.0f);
    int16_t y = (int16_t)(yaw   * 100.0f);

    /* 小端模式填充数据 */
    tx_msg.Data[0] = (uint8_t)(p & 0xFF);
    tx_msg.Data[1] = (uint8_t)((p >> 8) & 0xFF);
    tx_msg.Data[2] = (uint8_t)(r & 0xFF);
    tx_msg.Data[3] = (uint8_t)((r >> 8) & 0xFF);
    tx_msg.Data[4] = (uint8_t)(y & 0xFF);
    tx_msg.Data[5] = (uint8_t)((y >> 8) & 0xFF);
    tx_msg.Data[6] = 0x00;
    tx_msg.Data[7] = 0x00;

    /* 发送CAN消息 */
    CAN_Transmit(CAN1, &tx_msg);
}


/***** Copyright (c) 2024 Demo Project *****/

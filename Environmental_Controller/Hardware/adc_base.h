#ifndef _ADC_BASE_H
#define _ADC_BASE_H
#include "stm32f4xx.h"
#include "base.h"
#define ADC_ERR_VLAUE 0XFFFF
/*********************************************************
 * 传感器与ADC配置模块
 * 核心：ADC采集 + 传感器有效区间映射 + PWM控制适配
 * 格式：小黑格式
 *********************************************************/

/*------ ADC触发模式枚举 ------*/
/**
 * @brief ADC采样触发方式选择
 */
typedef enum ADC_Trigger_Mode{
    TRIGGER_SOFT,  /**< 软件触发：CPU主动发起ADC采样 */
    TRIGGER_HARD   /**< 硬件触发：定时器/外部引脚触发ADC采样 */
}ADC_Trigger_Mode;

/*------ ADC 硬件配置结构体 ------*/
/**
 * @brief  ADC外设基础配置（绑定ADC实例、通道、对应GPIO）
 */
typedef struct ADC_Info{
    ADC_TypeDef *adc;       /**< 使用的ADC外设基地址（如ADC1、ADC2） */
    uint8_t     channel;    /**< ADC采样通道号（如ADC_CHANNEL_1） */
    Gpio_Base   gpio;       /**< 采样引脚对应的GPIO配置结构体 */
}ADC_Info;

/*------ 传感器有效区间映射结构体 ------*/
/**
 * @brief  【核心功能】传感器ADC有效区间映射配置
 * @details
 * 解决问题：传感器理论量程远大于实际工作量程，导致ADC采样值波动极小，
 *           直接造成PWM调节不明显、控制迟钝、灵敏度低。
 * 工作原理：将传感器【实际有效工作区间】强行映射到【完整控制区间】，
 *           放大有效变化，提高控制灵敏度与响应速度。
 * 应用示例：温度传感器理论范围：-20°C ~ 100°C，但实际环境可能只有：20°C ~ 35°C
 *           如果仍然按照完整量程进行映射，那么 ADC 数值变化会非常小，改变一度占比就是 1/120
 *           实际有效区间占比 1/15，很明显第一种占比很小
 * 最终会导致：
 * 1. PWM 调节变化不明显
 * 2. 控制灵敏度低
 * 3. 输出响应迟钝
 * @warning !!!!! 创建该结构体后建议手动初始化或清零。
 */
typedef struct Sensor_Effective_Range_t{
    int  raw_min;           /**< ADC原始值：有效区间下限（对应实际物理量最小值） */
    int  raw_max;           /**< ADC原始值：有效区间上限（对应实际物理量最大值） */

    /**
     * @brief    物理量 → ADC原始值 转换回调函数
     * @param    raw_val: 输出参数，存储转换后的ADC原始值
     * @note     用途：将用户设置的温度/湿度等物理量，转换为ADC值用于逻辑比较
     * @example  输入目标温度30℃ → 转换为对应ADC值
     * @purpose  用户想设置的是温度的映射范围而不是adc，配置好这个函数输入温度即可
     */
    void (*Physical_to_Raw)(int16_t *raw_val);
}Sensor_Effective_Range_t;

/*------ 传感器总句柄结构体 ------*/
/**
 * @brief  传感器统一管理句柄（包含配置、采样、状态、映射全参数）
 */
typedef struct {
    char                    *name;              /**< 传感器名称（如"Temp_Sensor"） */
    uint32_t                sample_interval_ms; /**< 定时采样周期（单位：毫秒） */
    uint32_t               work_interval_ms; /**< 工作模式采样周期（单位：毫秒） */
    ADC_Trigger_Mode        trigger_mode;       /**< ADC采样触发模式 */
    uint8_t                 percentage;         /**< 在环境控制中的控制占比 */
    ADC_Info                adc;                /**< 绑定的ADC硬件配置 */

    /**
     * @brief    ADC读取接口函数
     * @param    adc: ADC配置结构体指针
     * @return   采集到的ADC原始值
     */
    uint32_t                (*Read_func)(ADC_Info *adc);

    uint32_t                raw_value;          /**< 当前最新ADC原始采样值 */
    uint32_t                last_sample_time;   /**< 上一次成功采样的时间戳 */

    /**
     * @brief    输出极性配置（适配PWM控制逻辑）
     * @retval   1: 正向变化，PWM输出更强
     * @retval   0: 反向变化，PWM输出更弱
     * @example  温度越高 PWM 越大 -> 正向
     *           温度越高 PWM 越小 -> 反向
     */
    uint8_t                 polarity;

    System_Error_t          error;              /**< 传感器故障/错误状态码 */
    Sensor_Effective_Range_t *effective_range;  /**< 指向有效区间映射配置结构体 */
}Sensor_Handle_t;

/*==================== 函数声明 ====================*/

/*------ ADC硬件触发初始化 ------*/
/**
 * @brief   初始化ADC硬件触发模式，并绑定定时器
 * @param   adc: ADC配置结构体指针
 * @param   TIM: 用于产生硬件触发事件的定时器外设基地址
 * @note    调用前需确保定时器已配置好触发输出（如更新事件或OC脉冲）
 */
void adc_hard_init(ADC_Info *adc, TIM_TypeDef *TIM);

/*------ ADC软件触发初始化 ------*/
/**
 * @brief   初始化ADC软件触发模式
 * @param   adc: ADC配置结构体指针
 * @note    软件模式下，需要手动调用读取函数启动ADC转换
 */
void adc_soft_init(ADC_Info *adc);

/*------ ADC硬件触发读取 ------*/
/**
 * @brief   在硬件触发模式下读取ADC转换结果
 * @param   adc: ADC配置结构体指针
 * @return  读取到的ADC原始值
 * @note    硬件触发模式下，ADC转换由定时器自动启动，本函数仅读取结果寄存器
 */
uint32_t adc_hard_read(ADC_Info *adc);

/*------ ADC软件触发读取 ------*/
/**
 * @brief   在软件触发模式下启动ADC转换并读取结果
 * @param   adc: ADC配置结构体指针
 * @return  读取到的ADC原始值
 * @note    每次调用都会启动一次ADC转换（软件触发），然后等待转换完成并读取
 */
uint32_t adc_soft_read(ADC_Info *adc);

/*------ ADC配置结构体创建 ------*/
/**
 * @brief   填充ADC_Info结构体成员，完成ADC硬件配置信息的组装
 * @param   info:      ADC_Info结构体指针（输出）
 * @param   adc:       ADC外设基地址（如ADC1）
 * @param   channel:   ADC通道号
 * @param   gpio_port: 对应的GPIO端口（如GPIOA）
 * @param   gpio_pin:  对应的GPIO引脚号
 * @note    仅初始化结构体内容，不涉及外设寄存器配置
 */
void ADC_Info_Create(ADC_Info *info, ADC_TypeDef *adc, uint8_t channel,
                     GPIO_TypeDef *gpio_port, uint16_t gpio_pin);

/*------ 传感器句柄创建 ------*/
/**
 * @brief   创建并初始化传感器句柄结构体
 * @param   sensor:             传感器句柄指针（输出）
 * @param   adc:                ADC硬件配置结构体指针
 * @param   name:               传感器名称字符串
 * @param   sample_interval_ms: 采样间隔（毫秒）
 * @param   Trigger_mode:       ADC触发模式（软触发/硬触发）
 * @param   effective_range:    有效区间配置结构体指针（注意参数名与类型名相同，保留原样）
 * @note    使用前请确保有效区间配置已创建
 */
void Sensor_Handle_Create(Sensor_Handle_t *sensor, ADC_Info *adc, char *name,
                          uint32_t sample_interval_ms, ADC_Trigger_Mode Trigger_mode,
                          Sensor_Effective_Range_t *effective_range);

/*------ 传感器有效区间映射创建 ------*/
/**
 * @brief   创建传感器有效区间映射结构体
 * @param   raw_min: ADC有效区间下限（对应物理量最小值）
 * @param   raw_max: ADC有效区间上限（对应物理量最大值）
 * @return  初始化完成的 Sensor_Effective_Range_t 结构体
 * @warning 返回的是结构体副本，若需要指针请另行取地址
 */
Sensor_Effective_Range_t Sensor_Effective_Range_Create(int raw_min, int raw_max);

/*------ 传感器采样值获取 ------*/
/**
 * @brief   获取传感器最新采样值（带时间间隔控制）
 * @param   sensor: 传感器句柄指针
 * @retval  1: 采样成功，新值已存入 sensor->raw_value
 * @retval  0: 采样失败（未到采样时间或读取错误）
 * @note    函数内部会根据 last_sample_time 判断是否到达采样间隔
 */
int Sensor_Read(Sensor_Handle_t *sensor);

#endif
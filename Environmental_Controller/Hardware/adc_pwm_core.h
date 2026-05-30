#ifndef ADC_PWM_CORE_H
#define ADC_PWM_CORE_H
#include "adc_pwm_module.h"
#include "use.h"
/*------ 采样状态处理函数 ------*/
/**
 * @brief   采样状态：判断是否达到预设采样时间，若达到则执行传感器采样
 * @param   enviroment: 环境控制器结构体指针
 * @note    函数内部会比较当前时间与 last_sample_time 及 sample_interval_ms，
 *          决定是否调用 Sensor_Read 更新传感器 raw_value
 */
void sample_state(Enviroment_Controller_t *enviroment);
/*------ 触发状态处理函数 ------*/
/**
 * @brief   触发状态：判断是否达到触发时间，若达到则根据传感器数据计算并设置 PWM 输出值
 * @param   enviroment: 环境控制器结构体指针
 * @note    通常调用 Controller_Calculate_Duty 计算占空比，然后更新 PWM 输出
 */
void trigger_state(Enviroment_Controller_t *enviroment);

/*------ 状态管理主循环函数 ------*/
/**
 * @brief   环境控制器状态管理循环（主调度函数）
 * @param   enviroment: 环境控制器结构体指针
 * @param   x:          错误信息打印 X 坐标（透传给 error_handler）
 * @param   y:          错误信息打印 Y 坐标（透传给 error_handler）
 * @details 根据当前 state 调用对应的状态处理函数（采样/触发/错误），实现状态机轮转
 */
void loop_adc_pwm(Enviroment_Controller_t *enviroment, int x, int y);

/*------ 错误处理函数 ------*/
/**
 * @brief   环境控制器错误处理函数
 * @param   enviroment: 环境控制器结构体指针
 * @param   x:          错误信息打印的 X 坐标
 * @param   y:          错误信息打印的 Y 坐标
 * @note    函数名保留原拼写 "erro_handler"（应为 error_handler，但此处不改）
 */
void erro_handler(Enviroment_Controller_t *enviroment, int x, int y);

/*------ 获取当前状态函数 ------*/
/**
 * @brief   获取环境控制器当前的运行状态
 * @param   enviroment: 环境控制器结构体指针
 * @return  当前状态（Enviroment_Controller_State 枚举值）
 */
Enviroment_Controller_State EC_get_state(Enviroment_Controller_t *enviroment);
#endif
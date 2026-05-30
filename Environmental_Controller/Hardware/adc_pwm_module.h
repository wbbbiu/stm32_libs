#ifndef ADC_PWM_MODULE_H
#define ADC_PWM_MODULE_H
#include "adc_base.h"
#include "pwm_base.h"
/*********************************************************
 * 环境控制器模块
 * 核心：多传感器融合控制 + PWM输出映射 + 状态管理
 * 格式：小黑格式
 *********************************************************/

/*------ 环境控制器状态枚举 ------*/
/**
 * @brief   环境控制器当前运行状态
 */
typedef enum{
    SAMPLE_STATE,    /**< 采样状态：正在采集传感器数据 */
    TRIGGER_STATE,   /**< 触发状态：根据采样结果修改PWM输出 */
    ERROR_STATE      /**< 错误状态：控制器发生异常 */
}Enviroment_Controller_State;

/*------ 环境控制器主结构体 ------*/
/**
 * @brief   环境控制器结构体（多传感器融合控制）
 * @details
 * 环境控制器不再使用单一传感器控制PWM输出，而是使用多个传感器协同工作，
 * 实现对外界环境的整体控制。例如风扇转速可根据多个传感器的影响按占比综合调节。
 */
typedef struct {
    Sensor_Handle_t *sensors;       /**< 传感器数组指针（待融合的多个传感器） */
    uint8_t sensor_count;           /**< 传感器数目 */
    uint8_t proportion_base;        /**< 占比基数：所有传感器影响占比之和。
                                         对于某一传感器，其实际影响占比 = sensor[i].percentage / proportion_base */

    uint32_t sample_interval_ms;    /**< 环境控制器采样间隔（毫秒） */
    uint32_t work_interval_ms;    /**< 环境控制器白天工作模式采样间隔（毫秒）
    此处单独存储是因为其他模式可能改变我们预设的采样模式导致丢失原本采样时间,比如我设置风扇,到晚上采样时间是动态的*/
    uint32_t last_sample_time;      /**< 上一次采样的时间戳 */

    PWM_Info *pwm;                  /**< PWM输出通道配置 */
    uint32_t current_duty;          /**< 当前占空比（最新计算值） */
    uint16_t state;                 /**< 当前状态（见 Enviroment_Controller_State 枚举） */
    System_Error_t error;           /**< 错误状态码 */

    /**
     * @brief   PWM输出限幅范围
     * @note    防止PWM完全关闭或变化过快，保证系统稳定
     */
    uint16_t pwm_out_min;           /**< PWM输出最小值（下限） */
    uint16_t pwm_out_max;           /**< PWM输出最大值（上限） */
}Enviroment_Controller_t;

/*==================== 函数声明 ====================*/

/*------ 环境控制器初始化函数 ------*/
/**
 * @brief   创建并初始化环境控制器结构体
 * @param   enviroment_controller: 环境控制器结构体指针（输出）
 * @param   sensors:               传感器数组指针
 * @param   sensor_count:          传感器数量
 * @param   pwm:                   PWM配置结构体指针
 * @param   sample_interval_ms:    控制器采样间隔（毫秒）
 * @param   out_min:               PWM输出最小值
 * @param   out_max:               PWM输出最大值
 * @note    函数名为 Enivroment_Controller_Create（注意拼写，保留原样）
 */
void Enivroment_Controller_Create(Enviroment_Controller_t *enivroment_controller,
                                  Sensor_Handle_t *sensors, uint8_t sensor_count,
                                  PWM_Info *pwm, uint32_t sample_interval_ms,
                                  uint32_t out_min, uint32_t out_max);

/*------ 占空比计算函数 ------*/
/**
 * @brief   根据环境控制器中所有传感器的ADC值及占比，计算最终PWM占空比
 * @param   enviroment_controller: 环境控制器结构体指针
 * @return  计算得到的占空比值（已限幅至 pwm_out_min ~ pwm_out_max）
 * @details 计算流程：
 *          1. 遍历所有传感器，获取每个传感器的 raw_value
 *          2. 根据每个传感器的 percentage 和 proportion_base 计算加权ADC值
 *          3. 将加权后的ADC值通过 map_and_clamp 映射到PWM输出范围
 * @note    返回值可直接写入 current_duty 或直接设置PWM
 */
int Controller_Calculate_Duty(Enviroment_Controller_t *enviroment_controller);
#endif
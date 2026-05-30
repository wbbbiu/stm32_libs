#include"adc_pwm_module.h"
#include "use.h"
#define ADC_MAX_VALUE 4095
void Enivroment_Controller_Create(Enviroment_Controller_t *enivroment_controller,Sensor_Handle_t *sensors,uint8_t sensor_count,PWM_Info *pwm,uint32_t sample_interval_ms,uint32_t out_min,uint32_t out_max){
    enivroment_controller->current_duty=pwm->now_duty;
    enivroment_controller->pwm=pwm;
    enivroment_controller->sensor_count=sensor_count;
    enivroment_controller->sensors=sensors;
    enivroment_controller->proportion_base=0;
    enivroment_controller->last_sample_time=0;
    enivroment_controller->state=SAMPLE_STATE;
    enivroment_controller->error=pwm->error;
    enivroment_controller->pwm_out_max=out_max;
    enivroment_controller->sample_interval_ms=sample_interval_ms;
    enivroment_controller->work_interval_ms=sample_interval_ms;
    enivroment_controller->pwm_out_min=out_min;
    for(int i=0;i<sensor_count;i++){
        enivroment_controller->proportion_base+=sensors[i].percentage;//计算出占比计数
    }
}
/*------ 数值线性映射与限幅（静态内联辅助函数）------*/
/**
 * @brief   将一个数值从输入范围线性映射到输出范围，并进行限幅
 * @param   x:      待映射的输入值
 * @param   in_min: 输入范围下限
 * @param   in_max: 输入范围上限
 * @param   out_min: 输出范围下限
 * @param   out_max: 输出范围上限
 * @return  映射并限幅后的输出值
 * @example 将ADC值(0~4095)映射到PWM占空比(0~1000)：map_and_clamp(2048, 0, 4095, 0, 1000) → 500
 * @note    若 x < in_min 则返回 out_min；若 x > in_max 则返回 out_max
 */
static uint32_t map_and_clamp(int32_t x, int32_t in_min, int32_t in_max, int32_t out_min, int32_t out_max) {
  
    if (x <= in_min) return (uint32_t)out_min;
    if (x >= in_max) return (uint32_t)out_max;
    int64_t val = (int64_t)(x - in_min) * (out_max - out_min);
    int32_t div = (in_max - in_min);
    return (uint32_t)((val / div) + out_min);

}
int Controller_Calculate_Duty(Enviroment_Controller_t *env){
    int val=0;
    Sensor_Handle_t *sensors=env->sensors;
    if(env->proportion_base==0){
        env->error.bits.module=MOD_ENV;
        env->error.bits.errno=DIV_ZERO;
        return 0;
    }
    uint32_t total_demand = 0; 
    //拿出所有的这个控制器
    for(int i = 0; i < env->sensor_count; i++){
        Sensor_Handle_t *sensor = &env->sensors[i];
        int16_t in_min = sensor->effective_range->raw_min;
        int16_t in_max = sensor->effective_range->raw_max;
        if(sensor->effective_range->Physical_to_Raw != 0){ //如果有物理映射就映射
            sensor->effective_range->Physical_to_Raw(&in_min);
            sensor->effective_range->Physical_to_Raw(&in_max);
        }

        uint32_t active_demand = 0;//adc的值
        if(sensor->polarity == 1){ 
            //如果是正面映射直接映射
            active_demand = map_and_clamp(sensor->raw_value, in_min, in_max, env->pwm_out_min, env->pwm_out_max);
        } else { 
           //负面的话反向映射,运算结果是负数但是因为无符号就会从-1变max-1,max-1变1
            active_demand = map_and_clamp(sensor->raw_value, in_min, in_max, env->pwm_out_max, env->pwm_out_min);
        }

       //100/(100+50)
        total_demand += (active_demand * sensor->percentage) / env->proportion_base;
    }

    PWM_SetDuty(env->pwm, total_demand);
    env->last_sample_time = get_sys_tick();
         return 1;
}

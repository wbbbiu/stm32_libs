#include "stm32f4xx.h"
#include "user_usart.h"
#include "use.h"
#include "base.h"
#include "adc_pwm_core.h"
#include <math.h>
#include "selfDelay.h"
/*
本样例是使用风扇,这个温度和这个亮度都会对风扇进行影响,温度影响较大
并且,天黑后进入夜间模式，且温度越低,这个采样时间就越长,并且是线性增长
*/
static inline void begin(void){
  user_init();
  Sys_Tick_Init();//心跳配置
  if(!sys_tick_flag){
    print_str(0,0,"systick init error");
  }else{
    print_str(0,0,"begin:");
  }
}
//温度转这个adc的函数
static inline int NTC_Get_Temperature(uint16_t adc_val)
{
  const float R25 = 10000.0f;   // 25℃热敏电阻阻值
  const float B = 3950.0f;      // B值
  const float R = 10000.0f;     // 模块内部分压电阻
  const float VCC = 3.3f;       // 供电电压
  const uint16_t ADC_MAX = 4095;// 12位ADC最大值
  // 1. 计算AO口电压
  float V = (float)adc_val / ADC_MAX * VCC;
  // 2. 计算热敏电阻实时阻值（分压公式）
  float Rntc = R * V / (VCC - V);
  // 3. B值公式计算开尔文温度（非线性核心）
  float T = 1.0f / (1.0f/298.15f + log(Rntc/R25)/B);
  // 4. 转换为摄氏温度
  float temp = T - 273.15f;
  return (int)temp;
}
void Dynamic_Interval_Strategy(Enviroment_Controller_t *env, uint32_t light_adc_val) {
  uint32_t NIGHT_THRESHOLD = 2500;//预设天黑的光敏值
  uint32_t BASE_INTERVAL = 1000; 
  
  if (light_adc_val > NIGHT_THRESHOLD) {
     //根据温度调整,温度越低采样间隔越长
      uint32_t coldness = env->sensors[1].raw_value-env->sensors[1].effective_range->raw_min; 
      
      uint32_t extra_sleep_ms = (coldness * coldness) / 100;
      
      // 更新系统的下一次采样间隔
      env->sample_interval_ms = BASE_INTERVAL + extra_sleep_ms;
      
  } else {
      // 白天模式：保持高频警觉，每秒采样
      env->sample_interval_ms = env->work_interval_ms; 
  }
}
Enviroment_Controller_t env_ctl;
Sensor_Handle_t light_sensor;
Sensor_Handle_t temperature_sensor;
PWM_Info fan;
int main(){
  begin();
  GPIO_OutInit(GPIOA,GPIO_Pin_3,1);
  GPIO_OutInit(GPIOA,GPIO_Pin_4,0);
  ADC_Info_Create(&temperature_sensor.adc,ADC1,ADC_Channel_2,GPIOA,GPIO_Pin_2);
  Sensor_Effective_Range_t sensor_Effective_Range=Sensor_Effective_Range_Create(900,1900);//温度有效范围
  Sensor_Handle_Create(&temperature_sensor,&temperature_sensor.adc,"temperature",2000,TRIGGER_SOFT,&sensor_Effective_Range);
  temperature_sensor.percentage=100;
  temperature_sensor.polarity=0;

  ADC_Info_Create(&light_sensor.adc,ADC2,ADC_Channel_7,GPIOA,GPIO_Pin_7);
  Sensor_Effective_Range_t sensor_Effective_Range2=Sensor_Effective_Range_Create(0,4096);
  Sensor_Handle_Create(&light_sensor,&light_sensor.adc,"ligth",2000,TRIGGER_SOFT,&sensor_Effective_Range2);
  light_sensor.percentage=50;
  light_sensor.polarity=0;
   
  PWM_Create(&fan,TIM2,TIM_Channel_3,20000,2000,1);
  int ret=PWM_BaseInit(&fan);
  if(ret<0)
  print_str(0,4,"pwm init is error");
  GPIO_AFOutInit(GPIOB,GPIO_Pin_10,GPIO_AF_TIM2);
   
  Sensor_Handle_t sensors[]={light_sensor,temperature_sensor};
  Enivroment_Controller_Create(&env_ctl,sensors,2,&fan,20,300,2000);
  PWM_SetDuty(&fan,2000);
  if(fan.error.all){
    print_str(0,5,Err_Str[fan.error.bits.module][fan.error.bits.errno]);
  }
  Delay_ms(1000);
  uint32_t last_time=0;
  while(1){
    if(get_sys_tick()-last_time>5){
   
    print_str(0,3,"now duty:"); print_int(5,3,fan.now_duty);
    print_str(0,4,sensors[0].name); print_int(8,4,sensors[0].raw_value);
    print_str(0,5,sensors[1].name); print_int(8,5,NTC_Get_Temperature(sensors[1].raw_value));
    char buf[32];
    sprintf(buf,"sample time %06u",env_ctl.sample_interval_ms);
    print_str(0,6,buf);
			last_time=get_sys_tick();
    }
    loop_adc_pwm(&env_ctl,0,1);
    
 
    if(EC_get_state(&env_ctl)==TRIGGER_STATE){
      Dynamic_Interval_Strategy(&env_ctl,sensors[0].raw_value);
    }
   
  }
   

}

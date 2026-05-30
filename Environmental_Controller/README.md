# 多传感器融合环境控制器

一个面向嵌入式平台的多输入、单输出协同控制模块。  
它不关心具体的传感器类型或执行器种类，只通过“权重占比”和“区间映射”将多个物理量统一转化为最终的控制输出（如 PWM）。  
非常适合需要综合判断温度、光照、湿度等信号的场景。

## 🧠 设计优点

### 1. 多传感器权重融合

**问题**：单一传感器控制逻辑简单，但实际环境往往需要综合多个因素才能做出合理决策，传统 `if-else` 链路难以维护和扩展。

**做法**：每个传感器持有一个 `percentage` 权重，所有传感器权重之和为 `proportion_base`。  
系统将每个传感器的采集值先映射为一个独立的“需求值”，再按 `百分比/基数` 折算贡献，最后累加得到**总需求**，直接驱动执行器。

- 无需硬编码阈值：传感器的“影响力”由权重决定，增减传感器只需修改数组和权重。
- 方向自动适配：通过极性标记（正向/反向）自动调整映射方向，无论传感器特性如何，逻辑层统一处理。

```mermaid
flowchart LR
    A[每个传感器<br>获取 raw_value] --> B[根据极性<br>映射到 PWM 需求值]
    B --> C[需求值 × 该传感器占比]
    C --> D[累加所有传感器贡献]
    D --> E[输出总需求<br>设置 PWM 占空比]
```

### 2. 物理量与逻辑层解耦

问题：直接操作 ADC 原始值既不直观又难复用，换一种传感器或量程就要重写控制逻辑。
做法：每个传感器可配置一个 Physical_to_Raw 回调函数。
用户在创建传感器时可以用物理量（如 20℃ ~ 50℃）设置有效区间，模块在计算前会自动调用该回调，将物理界限转换为 ADC 值，后续所有数学运算仍基于原始 ADC 值完成。
应用层配置友好，维护者只需关注业务量程。
底层映射算法保持通用，修改传感器只需更换回调，控制器代码零改动。
🧱 模块职责图

```mermaid
graph LR
    subgraph 传感器层
        ADC_Info[ADC 硬件配置]
        EffectiveRange[有效区间映射]
        SensorHandle[传感器句柄]
    end

    subgraph 控制层
        Controller[环境控制器]
    end

    subgraph 执行层
        PWM_Info[PWM 输出]
    end

    ADC_Info -->|组合进| SensorHandle
    EffectiveRange -->|配置| SensorHandle
    SensorHandle -->|多个被管理| Controller
    Controller -->|计算占空比并写入| PWM_Info
```

ADC_Info：描述硬件通道与引脚，被传感器句柄直接包含。
Sensor_Effective_Range_t：定义有效工作区间及物理量转换回调，挂载在句柄上。
Sensor_Handle_t：统一管理采样、极性、读函数、状态等，是控制器的基本单元。
Enviroment_Controller_t：管理一组传感器，执行加权融合，将最终需求写入 PWM。
⏱️ 辅助设计：非阻塞时间管理
模块内部所有定时操作均基于全局 SysTick 时间戳，不使用 delay_ms 等阻塞函数。
主循环中通过时间差判断采样与触发时机，CPU 负载极低，便于集成更多功能或升级为 RTOS。
🚀 快速使用（以风扇控制为例）
假设系统使用温度传感器和光照传感器共同控制一个风扇：
温度影响较大，权重 100；光照影响较小，权重 50。
温度越高风扇转速越低（反向），光照越强转速越高（正向）。

```c
// 1. 创建传感器
/*
1.设置有效范围
2.创建传感器
3.设置占比
4.设置极性
*/
Sensor_Handle_t temp_sensor, light_sensor;
Sensor_Effective_Range_t temp_range = Sensor_Effective_Range_Create(900, 1900);
Sensor_Handle_Create(&temp_sensor, &temp_sensor.adc, "temp", 2000, TRIGGER_SOFT, &temp_range);
temp_sensor.percentage = 100;
temp_sensor.polarity = 0;   // 反向

Sensor_Effective_Range_t light_range = Sensor_Effective_Range_Create(0, 4096);
Sensor_Handle_Create(&light_sensor, &light_sensor.adc, "light", 2000, TRIGGER_SOFT, &light_range);
light_sensor.percentage = 50;
light_sensor.polarity = 1;  // 正向

// 2. 创建 PWM 输出
PWM_Info fan;
PWM_Create(&fan, TIM2, TIM_Channel_3, 20000, 2000, 1);
PWM_BaseInit(&fan);

// 3. 创建控制器
Sensor_Handle_t sensors[] = {light_sensor, temp_sensor};
Enviroment_Controller_t env;
Enivroment_Controller_Create(&env, sensors, 2, &fan, 20, 300, 2000);

// 4. 主循环
while (1) {
    loop_adc_pwm(&env, 0, 1);               // 非阻塞采样与计算
    // 可在此处添加显示、通信等任务
}
```

通过串口打印 env.current_duty 和传感器值，即可观察温度和光照变化时风扇占空比的平滑联动。
📁 文件依赖
adc_base.h / adc_pwm_module.h / adc_pwm_core.c：控制器核心定义与接口
base.h：系统基础库、时钟初始化、GPIO 初始化、全局滴答时钟
lcd.h：正点原子封装的屏幕使用
pwm_base.h：PWM 输出抽象

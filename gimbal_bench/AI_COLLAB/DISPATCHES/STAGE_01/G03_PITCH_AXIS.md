# 派单 G03 — Pitch 轴驱动 + 编码器反馈 + 机械限位钳位

> 致 反重力：**本单是代码单 + 实测单。你带用户一步步做，用户亲手接线/CubeMX/编译/实车验证。**
> 派单人：WorkBuddy ｜ 时间：2026-12-23 16:35 ｜ 依据：作战地图 STAGE_01 第 3 单
> 前置：**G01 ✅ / G02 ✅ 实车验收通过**；主工程 `breathing` 全程零改动

---

## 0. 本单性质与分工

```text
你（反重力）执行：
  1. W1 出 Pitch 相序/DIR/机械限位实测指南，用户回传后你判方向、定钳位范围
  2. 实现 Pitch 驱动 + 非阻塞位置闭环（复用 G02 的成熟模式）
  3. 处理 Yaw/Pitch 双轴在同一主循环里非阻塞交替更新
  4. 出分步指南、核对验收、整理回传
用户执行：
  1. 亲手接线 + CubeMX 增量配置（PB0/PB1 配 EXTI0/1 双边沿 + NVIC，不动已有配置）
  2. 编译下载、实车测试、放行
```

## 1. ★ 重大通道纠正（G02 实车确认，别接反）

```text
D36A 原装电机插法：
  第 1 路 (ST1/DIR1/EN1) → Pitch（顶部，夹视觉）
  第 2 路 (ST2/DIR2/EN2) → Yaw（底座）

F407 侧：
  Yaw   = STEP1=PA2 / DIR1=PA3 / EN1=PA4  → 物理接 D36A 第 2 路（宏名不变，已跑通）
  Pitch = STEP2=PC0 / DIR2=PC1 / EN2=PC2  → 物理接 D36A 第 1 路（本单要接）
```

> 实测记录 §3 已按此修正。**G03 接 Pitch 一定接到 D36A 第 1 路**，别按旧记录接第 2 路。

## 2. ★ 引脚方案硬约束：必须与主工程融合零冲突（沿用 V2 §10）

```text
沙盒的工程目的之一是"调通后一次性合并进主工程 breathing（阶段 4）"，
所以所有引脚/外设选择必须按【融合后无冲突】来定，不能只看沙盒板上物理空闲。

实测核对 breathing.ioc：
  PA0-WKUP = M3_1 / S_TIM5_CH1 / Locked=true；PA1 = M3_2 / S_TIM5_CH2 / Locked=true
  TIM5 = Encoder TI12（M3 底盘编码器）；PA5=TIM2_CH1、PB3=TIM2_CH2，TIM2 = Encoder TI12（M4）
  → PA0/PA1 和 TIM2/TIM5 均被底盘占用，不能用！

V2 §10 已双重核对过的主工程空闲脚位（融合零冲突，本单严格照此执行）：
  Yaw   编码器 A/B → PC6/PC7 → TIM8 硬件编码器（已实现）
  Pitch 编码器 A/B → PB0/PB1 → EXTI0/EXTI1 双边沿软件正交解码（本单）
  Yaw   控制脚 PA2/PA3/PA4；Pitch 控制脚 PC0/PC1/PC2
  脉冲 TIM6/TIM7；视觉 USART3 PC10/PC11
  → 主工程 ioc 中 PB0/PB1/PC0/PC1/PC2/PC6/PC7/PC10/PC11/PA2/PA3/PA4 全部未出现，
    TIM6/7/8、USART3、EXTI0/1 均未启用 ✓

融合后资源总账（无冲突）：
  底盘：TIM1(PWM) + TIM2~5(编码器) + I2C1(OLED) + I2C2(IMU) + USART1(HC-12)
  云台：TIM6/7(脉冲) + TIM8(编码器) + EXTI0/1 + 6 GPIO
  视觉：USART3 PC10/PC11 @115200

★ EXTI 软件解码关键细节（不能漏，否则分辨率错 4 倍）：
  A/B 两相都开【上升沿 + 下降沿】双边沿中断 → 4 倍频 4000 计数/圈 = 0.09°/计数
  若只设单边沿 → 仅 1000 计数/圈 = 0.36°/计数
  CubeMX：PB0/PB1 设为 GPIO_EXTI0 / GPIO_EXTI1，触发方式 Rising/Falling
  NVIC：EXTI0_IRQn / EXTI1_IRQn 使能，优先级低于 SysTick（1ms PID 优先）
  中断处理：两相都触发，读另一相电平判增减（标准正交解码状态机）
  CPU 负载（V2 估算）：30RPM 两轴约 4000 次中断/秒 ≈ 0.6%；100RPM ≈ 2%，云台低速无压力
```

## 3. 已确定事实（不用再问）

```text
供电：D36A 12V 独立供电 + 与 F407 共地；编码器 VCC=5V（与 Yaw 同规格，6 针正面 GND/Z/PWM/B/A/VCC）
细分：MS1/2/3 全 OFF = 1/16 = 3200 脉冲/圈 = 0.1125°/脉冲（两路共用拨码）
EN：高电平使能（板级 MOS 反相）
Yaw 已验证：TIM8 PC6/PC7，~4002 计数/圈，0.09°/计数，1.25125 cnt/step
Yaw 闭环参数（gimbal.h）：±90° 限幅 / 20 cnt 到位 / 25 步每批 / 1600 步硬上限 / 100 cnt 丢步锁死
Yaw DIR 映射（俯视）：DIR=0 逆时针 cnt 增，DIR=1 顺时针 cnt 减
Pitch 行程：约 270°，★ 不能转 360°（线会缠绕）；无碰停归零，需软件钳位
Pitch 安全位：中位（建议 90°~135°，让摄像头朝前不下垂、不顶底）
★ 步进断电无保持力矩，Pitch 会因重力下坠 → 停机不切 EN，保持使能
```

## 4. 当前代码状态（已验证可用，不要推翻）

| 项 | 当前值 |
|---|---|
| `gimbal.h` | Yaw 常量 + `Gimbal_State_t` + `Gimbal_Yaw_ZeroInit/SetTargetDeg/Update/Get*` 等接口 |
| `gimbal.c` | `Gimbal_Init/Step/StepDir` + Yaw 非阻塞单批闭环（25 步/批，内部 `s_*` 静态状态） |
| `main.c` | `G02_TEST_TARGET_DEG = 0.0f`（上电不动）；`OLED_ShowYawStatus()` 四行 TARGET/CURR/ERR/STATE |
| 已知红线 | TIM8 16 位强转 `(int16_t)(uint16_t)` 严禁改回；`Gimbal_Step(800)` 未恢复，别恢复 |

## 5. 允许修改（仅限）

```text
gimbal_bench.ioc            ← 仅用户亲手点：PB0/PB1 配 GPIO_EXTI0/1 双边沿 + NVIC（模型不改）
Core/Src/gpio.c             ← 仅 CubeMX 重生成产物（用户操作），模型不改
Core/Src/stm32f4xx_it.c/.h  ← 仅 CubeMX 重生成产物（用户操作），模型不改
Core/Inc/gimbal.h           ← 新增 Pitch 常量与接口
Core/Src/gimbal.c           ← 新增 Pitch 驱动 + EXTI 正交解码 + 闭环（Yaw 逻辑不要改坏）
Core/Src/main.c             ← 双轴初始化、双轴 Update、OLED 显示扩展
```

## 6. 禁止修改（硬边界）

```text
Core/Src/gpio.c / i2c.c / oled.c / main.h（已有 User Label 宏够用）
TIM8 编码器配置、Yaw 已验证的闭环逻辑与安全参数（除非回传说明必要并获 WorkBuddy 同意）
主工程 breathing\ 任何文件
AI_COLLAB\ 下文档（由 WorkBuddy 收口）
```

**绝对禁止**：改回 16 位无符号强转；恢复 `Gimbal_Step(800)`；把 Pitch 接到 D36A 第 2 路；让 Pitch 越过机械限位。

## 7. 具体工作项

### W1 — 接线 + 三项前置实测（必做，第一项，阻塞后续）

```text
1. 用户断电接线：
   F407 PC0 → D36A ST1；PC1 → DIR1；PC2 → EN1（第 1 路 = Pitch）
   Pitch 编码器 A/B → PB0/PB1，VCC→5V，GND→共地，Z/PWM 悬空
   用户 CubeMX 配 PB0=GPIO_EXTI0、PB1=GPIO_EXTI1，触发方式 Rising/Falling 双边沿，
   NVIC 使能 EXTI0_IRQn / EXTI1_IRQn（优先级低于 SysTick），
   重生成后重新 Add 手动 .c（gimbal.c / oled.c 等）

2. 测 Pitch 编码器 A/B 相序：
   手动单向转 Pitch 轴，看软件解码的 pitch_cnt 增减，记录并填实测记录 §4/§6；
   同时核对 4 倍频：手转一圈应约 4000 计数（若为 ~1000 说明只开了单边沿中断）

3. 测 Pitch DIR 映射（PC1 电平↔转向）：
   先人为把 Pitch 摆到中位附近，DIR=0 发少量脉冲（如 100 脉冲 = 11.25°），
   看 CNT 增减和实际转向；DIR=1 同样发 100 脉冲；得出映射，填实测记录 §4

4. ★ 测机械限位两端角度（最关键）：
   从人为中位出发，缓慢发脉冲向一侧转直到机械挡块（或明显堵转），记录相对中位的角度/计数；
   回中位，再向另一侧同样测。得出安全钳位范围 [min_cnt, max_cnt]，
   并给中位一个明确的 CNT 基准（填入实测记录 §5）
   ★ 这一步宁可保守，别把轴顶死在限位上反复发力

W1 没过不许写闭环。
```

### W2 — Pitch 驱动与闭环接口（必做）

```text
在 gimbal.h/c 增加 Pitch 侧接口（命名与 Yaw 对称，签名你定，回传列出）：
- Gimbal_Pitch_ZeroInit()      // 读 EXTI 软件解码 pitch_cnt 存基准，目标设中位
- Gimbal_Pitch_SetTargetDeg()
- Gimbal_Pitch_Update()        // 非阻塞单批，返回 Gimbal_State_t
- Get* 系列

换算链与 Yaw 同构：步进 3200 脉冲/圈、编码器 ~4000 计数/圈（Pitch 编码器分辨率须 W1 实测确认，
若不是 4000 按实测值改常量）、1 脉冲 ≈ 1.25 计数；代入具体例子验算。
```

### W3 — 机械限位钳位 + 重力安全（必做，本单与 Yaw 最大差异）

```text
1. 目标角钳位：用 W1 实测的 [min_cnt, max_cnt] 做硬钳位，留至少 5° 余量不顶限位
   ★ 不能照抄 Yaw 的 ±90° 对称限幅，Pitch 两端不对称且总行程约 270°
2. 中位初始化：上电默认目标是 W1 测出的中位（不是 0°！Yaw 的 0° 是人为摆零，
   Pitch 的 0° 可能是机械端，直接回 0° 会顶死）
3. 上电/停机保持 EN 使能，禁止切电源（步进断电无保持力矩，Pitch 会下坠）
4. 单批脉冲 <= 25、硬上限、丢步检测（GIMBAL_LOST 锁死）沿用 Yaw 模式
5. 若触到钳位边界仍收到越界目标：钳位到边界并置状态/标志，不硬顶
```

### W4 — 双轴共存（必做）

```text
main.c 主循环里 Yaw 与 Pitch 的 Update() 都要非阻塞、交替调用：
- 任一轴 Update 单批耗时 <= 100ms，不得让另一个轴长时间饿死
- OLED 同时显示两轴（如两行 YAW: T/C/E/S，两行 PIT: T/C/E/S，或分页显示）
- 两轴目标角仍由代码常量给定（本单不接视觉、不做上位机）
```

### W5 — 实车验收（必做）

```text
1. 上电：Pitch 停在中位、Yaw 不动，OLED 显示两轴状态正常
2. Pitch 目标 = 中位 +30°：转到位停稳，记录偏差
3. Pitch 目标 = 中位 -30°：反向到位停稳，记录偏差
4. 越界测试：给一个超出限位的目标（如中位 +200°），确认被钳位而不顶死
5. Yaw 回归测试：给 Yaw +45°，确认双轴共存下 Yaw 闭环未受影响
```

## 8. 安全要求

```text
★ 接线/换线一律断电；Pitch 接 D36A 第 1 路，别接第 2 路
★ W1 机械限位实测前禁止大角度指令；全程不得让 Pitch 顶死在限位上反复发力
★ 上电目标 = 中位（不是 0°）；EN 保持使能，禁止断电（防重力下坠）
★ 软件钳位 [min_cnt, max_cnt] 留 >=5° 余量；丢步 GIMBAL_LOST 锁死
★ 不改 TIM8 / 16 位强转 / 主工程
```

## 9. 验收标准

1. Keil Build **0 Error / 0 Warning**（CubeMX 配 EXTI0/1 双边沿 + 重新 Add 手动 .c 后）。
2. W1 三项实测齐全：Pitch 相序、DIR 映射、机械限位两端角度/中位，已填实测记录 §4/§5/§6。
3. Pitch 目标 = 中位 ±30° 均到位停稳，偏差 ≤ 约 2°。
4. 越界目标被钳位，不顶机械限位；无 LOST 误报。
5. 双轴共存：Yaw +45° 复测正常，两轴不互相阻塞。
6. 上电 Pitch 停中位、Yaw 不动；EN 保持使能。
7. 禁改文件零触碰；16 位强转未动；`Gimbal_Step(800)` 未恢复。

## 10. 回传要求

```text
1. 修改文件清单 + CubeMX EXTI0/1 配置步骤（用户执行）
2. Keil 编译结果（Error/Warning、hex 时间）
3. 新增 Pitch 接口签名 + 换算链验算例子
4. W1 三项实测（相序、DIR 映射、机械限位两端角度与中位）
5. 安全参数：钳位范围、到位阈值、最大步数、丢步阈值及理由
6. 实车数据：中位 ±30° 偏差、越界钳位结果、Yaw 复测结果
7. 遗留问题与建议（是否进入 G04 视觉）
```

---

## 11. 可复制提示词（整段粘给反重力）

```
你是反重力。这是 RM 哨兵机器人云台专项【派单 G03：Pitch 轴驱动 + 反馈 + 机械限位钳位】。
若你是新对话，先读 D:\stm32\stm32f4\gimbal_bench\gimbal_bench\AI_COLLAB\README.md 和 AI_SYNC.md
建立上下文；项目全景与分工链：主工程 breathing 全程零改动，只在沙盒 gimbal_bench 做；
你带我写代码出效果，我（用户）亲手接线/CubeMX/编译下载实车验证，WorkBuddy 在另一对话派单收口。

【前置：G01 ✅ / G02 ✅ 已实车验收通过】
Yaw 闭环已在 gimbal.h/.c 实现并跑通（+45°/-45° 偏差 0.1°~0.3°）：
- 步进 3200 脉冲/圈 = 0.1125°/脉冲；编码器 ~4000 计数/圈 = 0.09°/计数；1 脉冲≈1.25 计数
- Yaw TIM8 PC6/PC7，(int16_t)(uint16_t) 16 位有符号读数 ★ 严禁改回无符号强转
- Yaw DIR 映射（俯视）：DIR=0 逆时针 cnt 增，DIR=1 顺时针 cnt 减
- Yaw 安全参数：±90° 限幅 / 20 cnt 到位 / 25 步每批 / 1600 步硬上限 / 100 cnt 丢步 LOST 锁死
- main.c 里 G02_TEST_TARGET_DEG=0.0f（上电不动），Gimbal_Step(800) 未恢复，别恢复

【★ 重大通道纠正（G02 实车确认，别接反）】
D36A 第 1 路(ST1/DIR1/EN1) = Pitch（顶部，夹视觉）；第 2 路(ST2/DIR2/EN2) = Yaw（底座）。
F407 侧 Yaw=PA2/PA3/PA4 接第 2 路（宏名不变）；Pitch=PC0/PC1/PC2 接第 1 路（本单要接）。

【★ 引脚硬约束：必须与主工程融合零冲突，严格沿用 V2 §10】
沙盒目的是调通后合并进主工程 breathing，所以不能只看沙盒板上物理空闲！
实测核对 breathing.ioc：PA0/PA1 = M3_1/M3_2 = TIM5_CH1/CH2(Locked=true, 底盘编码器)；
PA5=TIM2_CH1、PB3=TIM2_CH2(TIM2 也是底盘编码器) → PA0/PA1 和 TIM2/TIM5 一律禁用。
本单严格按 V2 §10 已核对过的主工程空闲脚位：
  Pitch 编码器 A/B → PB0/PB1 → EXTI0/EXTI1 双边沿软件正交解码
  Pitch 控制脚 PC0/PC1/PC2 → D36A 第 1 路
.ioc 由用户亲手点（PB0=GPIO_EXTI0、PB1=GPIO_EXTI1，Rising/Falling 双边沿，
NVIC 使能 EXTI0/1 且优先级低于 SysTick），你不改 .ioc。
★ EXTI 关键：A/B 两相都开双边沿才是 4 倍频 4000 计数/圈 = 0.09°/计数；
  只设单边沿会变成 1000 计数/圈 = 0.36°/计数。中断里读另一相判方向（标准正交解码）。
不许自行更换引脚或改用其他定时器，如需变更先回报 WorkBuddy 裁决。

【目标】让 Pitch 轴也能指到目标角并停稳，且绝不越过机械限位。本单不接视觉、不做上位机。
每一步先告诉我"看什么算通过"，我确认后再进下一步。

【W1 必做且第一项：接线 + 三项前置实测（没过不许写闭环）】
1. 断电接线：PC0→D36A ST1、PC1→DIR1、PC2→EN1（第 1 路 = Pitch）；
   Pitch 编码器 A/B→PB0/PB1，VCC→5V，GND→共地，Z/PWM 悬空。
   用户 CubeMX 配 PB0=GPIO_EXTI0、PB1=GPIO_EXTI1（Rising/Falling 双边沿），
   NVIC 使能 EXTI0/1（优先级低于 SysTick），重生成后重新 Add 手动 .c。
2. 手转 Pitch 轴，看软件解码 pitch_cnt 增减 → 定 A/B 相序；
   核对一圈约 4000 计数（若 ~1000 说明只开了单边沿中断）。
3. 测 PC1 DIR 映射：DIR=0 发 100 脉冲看 cnt 增减和转向，DIR=1 同样发 100 脉冲。
4. ★ 测机械限位两端角度：从人为中位缓慢发脉冲到一侧挡块，记相对中位的角度/计数；
   回中位再测另一侧；定安全钳位范围 [min_cnt, max_cnt] 和中位 CNT 基准。
   宁可保守，别把轴顶死反复发力。以上填进工程根《实测记录.md》§4/§5/§6。

【W2 Pitch 驱动与闭环】
gimbal.h/c 新增与 Yaw 对称的接口（ZeroInit/SetTargetDeg/Update/Get*，签名你定，回传列出）。
Pitch 编码器分辨率按 W1 实测确认（若不是 4000 改常量）；换算链代入具体例子验算。

【W3 机械限位钳位 + 重力安全（与 Yaw 最大差异）】
- 目标钳位用 W1 实测 [min_cnt, max_cnt]，留 >=5° 余量，不顶限位；不得照抄 Yaw 的 ±90° 对称限幅
- 上电默认目标 = W1 测出的中位（不是 0°！Pitch 的 0° 可能是机械端，回 0° 会顶死）
- 上电/停机保持 EN 使能，禁止切电源（步进断电无保持力矩，Pitch 会重力下坠）
- 单批 <=25 步、硬上限、GIMBAL_LOST 锁死沿用 Yaw 模式；越界目标钳位到边界，不硬顶

【W4 双轴共存】
main.c 主循环里 Yaw 与 Pitch 的 Update() 都非阻塞、交替调用，任一轴不得饿死另一个；
OLED 同时显示两轴状态；两轴目标仍由代码常量给定。

【W5 实车验收】
上电 Pitch 停中位、Yaw 不动 → 目标=中位+30° → 中位-30° → 越界目标（如中位+200°）确认钳位不顶死 →
Yaw +45° 复测确认双轴共存无影响。记录所有偏差。

【边界】
允许改：.ioc(仅用户亲手点配 PB0/PB1 EXTI0/1 双边沿 + NVIC)、CubeMX 重生成的 gpio.c 与
        stm32f4xx_it.c/.h、Core/Inc/gimbal.h、Core/Src/gimbal.c、Core/Src/main.c
禁止改：gpio.c/i2c.c/oled.c/main.h、TIM8 配置、Yaw 已验证逻辑与安全参数、
        主工程任何文件；禁止改回 16 位无符号强转、恢复 Gimbal_Step(800)、
        把 Pitch 接到 D36A 第 2 路、让 Pitch 越过机械限位。

【回传】改动文件清单、CubeMX 步骤、编译结果、Pitch 接口签名与换算验算、
W1 三项实测、安全参数及理由、中位±30°偏差与越界钳位结果、Yaw 复测、遗留问题。
```

---

**下一位提示**：本单完成二维云台双轴闭环。G03B（切 TIM6 定时中断发脉冲，解决 G02 遗留的轻微卡顿）单独排，不塞进 G03；G04 才接视觉 MaixCAM 做色块跟随。若 W1 机械限位测不出来或 Pitch 转向与 Yaw 冲突，先停在 W1 回报 WorkBuddy。

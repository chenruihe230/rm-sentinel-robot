# 派单 G05 — 双轴视觉色块跟随闭环

> 致 反重力：**你带用户写代码、出效果；用户装机、编译下载、实车验证。本单只做跟随，不接开火。**
> 派单人：WorkBuddy ｜ 时间：2026-12-23 21:40 ｜ 依据：作战地图 STAGE_02 第 2 单
> 前置：**G01 ✅ / G02 ✅ / G03 ✅ / G04 ✅ 全部实车验收通过**；主工程 `breathing` 全程零改动

---

## 0. 本单性质与分工

```text
你（反重力）执行：
  1. W1 出方向标定方法（色块在画面四方向 → 云台应朝目标收敛，你据实测定符号）
  2. 实现坐标→目标角映射 + 复用现有双轴闭环接口，处理视觉超时/无目标安全
  3. 出分步指南、核对验收、整理回传
用户执行：
  1. 把 MaixCAM Pro 正立安装到 Pitch 支架，预留线束余量（防 ±100° 扯线）
  2. 编译下载、实车验证、放行
边界：本单不接开火（G06）；不改 gimbal.c/.h（双轴闭环已验证，跟随只调接口）。
```

## 1. 已确定事实（不用再问）

```text
视觉链路（G04 ✅）：
  USART3 PC10/PC11 @115200 8N1，DMA1_Stream1_CH4 Circular + IDLE（优先级 3）
  12 字节帧 [0]=0xAA [1]=0x55 [2]=0x0C [3]=0x01 [4..5]=cx [6..7]=cy [8..9]=area [10]=XOR [11]=0x0D
  320×240，中心 (160,120)，约 30fps；无目标发 cx=cy=area=0（NO_TGT）
  >500ms 无合法帧 → VISION_STATE_TIMEOUT / valid=0
  ★ vision.c 三条硬件加固必须保留：PC11 内部上拉 + USART_CR3_ONEBIT + 清 EIE（禁错误中断强杀 DMA）
  MaixPy 脚本：maixcam_blob_uart.py（红色色块，阈值 [[22,65,32,65,2,35]] + 四重过滤/防抖）

双轴闭环（G02/G03 ✅，直接复用接口，不改实现）：
  Gimbal_Yaw_SetTargetDeg(deg)   / Gimbal_Yaw_Update()   / Gimbal_Yaw_GetState()
  Gimbal_Pitch_SetTargetDeg(deg) / Gimbal_Pitch_Update() / Gimbal_Pitch_GetState()
  ★ 这两个 SetTargetDeg 接收的是【相对 yaw_zero / pitch_zero 的角度 (deg)】，跟随直接下发即可
  Yaw：±90° 限幅、1600 步硬上限、20 cnt 到位、100 cnt 丢步 LOST；DIR=0 逆时针(cnt 增)
  Pitch：±100° 钳位(±1111 cnt，机械限位 -114.8°~+113.9°)、1800 步硬上限；DIR2=1 抬头(cnt 增)
  main.c 已双轴交替非阻塞 Update + 5 行 OLED（视觉 + 双轴同屏），上电目标 0/中位不动
```

## 2. ★ 硬件安装前置（用户执行，先做）

```text
1. 把 MaixCAM Pro 正立安装到 Pitch 支架（镜头朝前，与摄像头安装方向一致）
2. 预留足够线束余量：Pitch 可到 ±100°，线束不能绷紧、不能缠到云台或挡块
3. 断电装拆；上电先确认双轴不动、Pitch 不下坠、视觉仍 30fps 稳定
4. 视觉串口仍是 3.3V TTL，Pitch 编码器 PB0/PB1 仍是 3.3V（TTa 非 5V 容忍）
```

## 3. 坐标→目标角映射（初值定死，W1 实测标定方向符号）

```text
画面 320×240，中心 (160, 120)：
  dx = cx - 160    （右为正）
  dy = 120 - cy    （上为正）

★ 方向符号不能猜！相机正立装好后：
  - 色块在画面右侧(cx>160)，云台应向右转使其回到中心
  - 色块在画面上方(cy<120)，Pitch 应抬头使其回到中心
  - 但"向右/抬头"对应 Yaw/Pitch cnt 增还是减，取决于相机实际安装朝向
    → W1 必须实测：把色块分别放在画面右、左、上、下，看云台是否朝目标收敛；
      若发散，翻转对应轴的符号（只改符号常量，不改动闭环）

映射初值（W1 实测后可微调，回传说明依据）：
  FOLLOW_DEADZONE_PX  = 10    （|dx|<=10 且 |dy|<=10 时不下发新目标，防中心抖动）
  FOLLOW_KP_YAW       = 0.25f deg/px   （±160px → ±40°）
  FOLLOW_KP_PITCH     = 0.25f deg/px   （±120px → ±30°）
  FOLLOW_MAX_YAW_DEG  = 60.0f （跟随层保守限幅，比驱动层 ±90° 更保守）
  FOLLOW_MAX_PITCH_DEG= 60.0f （比驱动层 ±100° 更保守，防大幅甩动/扯线）
  FOLLOW_MAX_STEP_DEG = 3.0f  （每帧目标角相对上一帧最大变化，防视觉跳帧猛甩）

换算例子（dx=+80, dy=-40，方向符号已标定）：
  dx=80 > 死区 → yaw_target = +80 * 0.25 = +20.0°（按标定符号）
  dy=-40 → 注意 dy=120-cy，色块在下方 → pitch_target = -40 * 0.25 = -10.0°（低头）
  两目标经跟随限幅 + 限速后，调用 Gimbal_Yaw_SetTargetDeg / Gimbal_Pitch_SetTargetDeg
```

## 4. 安全要求（本单最重要）

```text
★ 视觉失效立即停跟随：
  vision_valid==0 或 state != VISION_STATE_OK（即 TIMEOUT / NO_TGT）时：
  不再下发新目标角，云台保持当前位置（★ 不回中位、不乱转、不甩）
  恢复 OK 后继续跟随；OLED 显示跟随状态（FOLLOW / HOLD / NO_TGT / TIMEOUT）

★ 目标角双重保护：先过跟随层 ±60° 限幅 + 3°/帧限速，再由 SetTargetDeg 自身
  ±90°/±100° 钳位兜底；Pitch 绝不顶机械挡块

★ 双轴 Update 仍在主循环非阻塞交替执行，任一轴不得饿死；IDLE 中断只置标志，
  解析与跟随计算全在主循环

★ 丢步 GIMBAL_LOST 锁死时，跟随不得强行补发（尊重闭环保护状态）

★ 不接开火、不改 gimbal.c/.h、不动 .ioc、不动主工程
```

## 5. 允许修改（仅限）

```text
Core/Src/main.c          ← 跟随逻辑（读 Vision_GetData → 算目标 → SetTargetDeg → Update）
Core/Inc/follow.h        ← 新建（可选，放跟随常量与状态）
Core/Src/follow.c        ← 新建（可选，若不想塞进 main.c）
Core/Inc/vision.h / Core/Src/vision.c ← 仅必要时追加只读状态字段，不改接收/加固逻辑
```

## 6. 禁止修改（硬边界）

```text
gimbal_bench.ioc / Core/Src/usart.c / dma.c / gpio.c / tim.c / i2c.c / oled.c / main.h
Core/Inc/gimbal.h / Core/Src/gimbal.c   ← 双轴闭环已验证，本单只调接口
vision.c 中 PC11 上拉 / ONEBIT / 清 EIE 三条硬件加固（必须保留）
maixcam_blob_uart.py 的帧格式（12 字节定长，已定死）
主工程 breathing\ 任何文件
AI_COLLAB\ 下文档（由 WorkBuddy 收口）
```

## 7. 具体工作项

### W1 — 装机 + 方向标定（必做，第一项，阻塞后续）

```text
1. 用户正立安装 MaixCAM 到 Pitch 支架 + 预留线束余量 + 上电核对视觉/双轴正常
2. 把色块依次放在画面 右 / 左 / 上 / 下 四个方向，观察云台转向：
   - 正确表现：云台朝色块方向转，色块向画面中心收敛
   - 发散则翻转对应轴的方向符号常量
3. 记录：cx 增 → Yaw 应往哪转（cnt 增/减）、cy 减 → Pitch 应往哪转（cnt 增/减）
4. 方向没标定清楚不许写完整跟随
```

### W2 — 跟随逻辑实现（必做）

```text
1. 主循环每轮（或按视觉新帧标志）：
   - Vision_GetData() 取 cx/cy/area/state/valid
   - 判失效 → HOLD（不下发新目标）
   - 判 NO_TGT / area==0 → HOLD
   - 判 OK → 算 dx/dy、死区、乘 KP、限幅 ±60°、3°/帧限速 → SetTargetDeg
2. 每轮仍调用 Gimbal_Yaw_Update() / Gimbal_Pitch_Update()（非阻塞）
3. OLED 显示跟随状态 + 当前目标 + 视觉坐标 + 双轴状态，与现有 5 行共存
```

### W3 — 实车验收（必做）

```text
1. 上电：双轴不动，视觉显示 30fps，跟随状态 HOLD/待命
2. 色块移至画面右侧 → Yaw 朝右转使其向中心收敛；移至左侧 → 反向；记录收敛时间/误差像素
3. 色块移至画面上方 → Pitch 抬头收敛；下方 → 低头收敛；记录
4. 遮挡色块（NO_TGT）→ 云台停在当前位不甩、不回中位
5. 停发 MaixPy 脚本 >500ms（TIMEOUT）→ 云台保持当前位；恢复发帧后自动恢复跟随
6. 大范围快速移动色块 → 确认限速生效、无猛甩、Pitch 不顶挡块
7. 实测视觉链路端到端总延迟（填实测记录 §7）
```

## 8. 验收标准

1. Keil Build **0 Error / 0 Warning**，下载运行稳定。
2. W1 方向标定明确：色块在四方向均能朝中心收敛，符号已记录。
3. 色块移动 → 双轴跟随收敛至画面中心附近（记录收敛后残余像素误差）。
4. NO_TGT / TIMEOUT → 云台保持当前位，不回中位、不乱转；恢复后自动续跟。
5. 跟随限幅 ±60°、3°/帧限速、死区生效；Pitch 未顶机械挡块；无 LOST 误触发。
6. 双轴闭环与视觉链路无回归：上电不动、Pitch 不下坠、30fps 稳定、五重帧校验正常。
7. 禁改文件零触碰；三条硬件加固保留；主工程零改动；未写开火逻辑。

## 9. 回传要求

```text
1. 修改文件清单 + 编译结果
2. W1 方向标定结果（cx/cy 变化 ↔ Yaw/Pitch 转向与 cnt 增减）
3. 跟随参数：死区、KP、跟随限幅、每帧限速，及取值理由
4. 实车数据：四方向收敛误差(px)/时间、NO_TGT/TIMEOUT 行为、快速移动防猛甩结果
5. 视觉链路端到端总延迟实测（填实测记录 §7）
6. 双轴与视觉回归核对
7. 遗留问题（是否表现平顺、是否需先做 G03B TIM6/7 中断平滑再复测）
```

---

## 11. 可复制提示词（整段粘给反重力）

```
你是反重力。这是 RM 哨兵机器人云台专项【派单 G05：双轴视觉色块跟随闭环】。
若你是新对话，先读 D:\stm32\stm32f4\gimbal_bench\gimbal_bench\AI_COLLAB\README.md 和 AI_SYNC.md
建立上下文；项目全景与分工链：主工程 breathing 全程零改动，沙盒调通后一次性融合；
你带我写代码出效果，我（用户）亲手装机/编译下载实车验证，WorkBuddy 在另一对话派单收口。

【前置：G01/G02/G03/G04 全部实车验收通过】
- 双轴闭环已稳定，直接调接口、不改实现：
  Gimbal_Yaw_SetTargetDeg(deg)/Update()、Gimbal_Pitch_SetTargetDeg(deg)/Update()
  ★ 这两个接口接收【相对 yaw_zero / pitch_zero 的角度 (deg)】
  Yaw ±90° 限幅 / 1600 步硬上限；Pitch ±100° 钳位(机械限位 -114.8°~+113.9°) / 1800 步硬上限
- 视觉链路已稳定（G04）：USART3 PC10/PC11 @115200 + DMA1_Stream1_CH4 Circular + IDLE(优先级3)
  12 字节帧 0xAA55+0x0C+0x01+cx/cy/area(uint16 LE)+XOR+0x0D；320×240 中心(160,120)，30fps
  vision.h：Vision_GetData() 返回 Vision_Data_t（cx/cy/area/state/valid/fps/err_cnt...）
  state：VISION_STATE_OK / NO_TGT / TIMEOUT（>500ms 无合法帧）；无目标发 area=0
  ★ vision.c 三条硬件加固必须保留：PC11 内部上拉 + USART_CR3_ONEBIT + 清 EIE
  中断优先级现状：SysTick=0 > EXTI0/1=2 > USART3 IDLE=3

【目标】色块移动 → 双轴跟随使其收敛到画面中心。★ 本单不接开火（G06），不改 gimbal.c/.h、.ioc。
每一步先告诉我"看什么算通过"，我确认后再进下一步。

【W1 必做且第一项：装机 + 方向标定（没过不许写完整跟随）】
1. 用户把 MaixCAM Pro 正立装到 Pitch 支架（镜头朝前），预留线束余量防 ±100° 扯线；
   上电确认双轴不动、Pitch 不下坠、视觉 30fps 稳定。
2. 方向标定（★ 不能猜，相机安装朝向决定符号）：
   色块依次放在画面 右/左/上/下，观察云台是否朝色块方向收敛；
   发散就翻转对应轴的方向符号常量。记录 cx/cy 变化 ↔ Yaw/Pitch 转向与 cnt 增减。

【W2 跟随逻辑】
dx = cx - 160（右为正），dy = 120 - cy（上为正）。映射初值（W1 后可微调并说明依据）：
  FOLLOW_DEADZONE_PX = 10（|dx|<=10 且 |dy|<=10 不下发新目标，防中心抖动）
  FOLLOW_KP_YAW = 0.25f deg/px；FOLLOW_KP_PITCH = 0.25f deg/px
  FOLLOW_MAX_YAW_DEG = 60.0f；FOLLOW_MAX_PITCH_DEG = 60.0f（比驱动层 ±90°/±100° 更保守）
  FOLLOW_MAX_STEP_DEG = 3.0f（每帧目标角最大变化，防视觉跳帧猛甩）
主循环每轮：Vision_GetData() → 判 state/valid → 算目标角 → 限幅+限速 →
  Gimbal_Yaw_SetTargetDeg / Gimbal_Pitch_SetTargetDeg → 仍调用两轴 Update()（非阻塞交替）。
★ OLED 显示跟随状态（FOLLOW/HOLD/NO_TGT/TIMEOUT）+ 坐标 + 双轴状态，与现有 5 行共存。

【W3 安全（本单最重要）】
- vision_valid==0 或 state != OK（NO_TGT / TIMEOUT）→ ★ 立即停止下发新目标，
  云台保持当前位置（不回中位、不乱转、不甩）；恢复 OK 后自动续跟
- 跟随层 ±60° 限幅 + 3°/帧限速，再由 SetTargetDeg 自身钳位兜底；Pitch 绝不顶挡块
- 丢步 GIMBAL_LOST 锁死时跟随不得强行补发
- IDLE 中断只置标志，解析与跟随计算全在主循环

【W4 实车验收】
上电不动 → 色块右/左/上/下各测收敛(记录残余像素误差与时间) →
遮挡(NO_TGT)确认保持当前位 → 停发脚本>500ms(TIMEOUT)确认保持、恢复后自动续跟 →
快速大范围移动确认限速无猛甩、Pitch 不顶挡块 → 实测视觉链路端到端总延迟填实测记录 §7。

【边界】
允许改：Core/Src/main.c、Core/Inc/follow.h 与 Core/Src/follow.c(可选新建)、
        vision.h/.c(仅必要时追加只读状态，不改接收与三条加固)
禁止改：.ioc、usart.c/dma.c/gpio.c/tim.c/i2c.c/oled.c/main.h、gimbal.c/.h、
        vision.c 三条硬件加固、maixcam_blob_uart.py 帧格式、主工程任何文件；
        禁止写开火逻辑

【回传】改动文件清单、编译结果、W1 方向标定结果、跟随参数及理由、
四方向收敛误差/时间、NO_TGT/TIMEOUT 行为、防猛甩结果、端到端总延迟实测、
双轴与视觉回归核对、遗留问题（是否需先做 G03B TIM6/7 中断平滑）。
```

---

**下一位提示**：本单完成二维云台视觉跟随。若实车反馈顿挫明显影响跟随精度，先插单 G03B（切 TIM6/7 定时中断发脉冲，消除主循环分批 + OLED 刷屏导致的顿挫）再复测 G05；G06 才做开火互锁与硬件安全（另立阶段，须独立供电/硬件互锁设计）。

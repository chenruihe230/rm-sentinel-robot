# 阶段 4 验收记录 — 阶段 5（YOLO / OLED 精简 / 视觉自主趋近）

> 对应派单：S5-01（YOLO 视觉前端）、S5-02（L4 静态补测）……
> 整理：WorkBuddy ｜ 实测/源码核对由反重力整理、人类实车确认 ｜ 状态：**✅ 阶段 5 实现正式收口（10/10 全过，S5-01~06 全部通过），移交 Codex 阶段末总览**

---

## 1. 阶段目标（Codex `PLAN_STAGE_05.md`）

```text
1. MaixCAM Pro NPU YOLO 目标检测，替换纯 LAB 色块（P0，S5-01）
2. OLED 精简双页，只显示串口/视觉/云台关键状态（P1，S5-03）
3. 模式二「视觉自主趋近」：底盘根据云台 Yaw 偏角和目标面积靠近目标（P2，S5-04）
主线：YOLO 前端 → L4 静态补测 → OLED 精简 → 视觉自主趋近 → 联合回归
```

## 2. 派单对照表

| 单 | 任务 | 状态 | 备注 |
|---|---|---|---|
| S5-01 | MaixCAM Pro NPU YOLO 视觉前端（P0） | ✅ 核心交付签收 | 12-29 回传；W1 四方向坐标对齐、12B 帧与 STM32 零改动实证、12V 消 TIMOUT；定量补测并入 S5-02 |
| S5-02 | L4 静态补测（YOLO 后第一道实车门禁） | ✅ 通过 | 12-29 回传；右/左/下精准、NO_TGT/方案 A/满载全过、30s 抬头未复现、F38~39 E0 U0；上方向缺口由 S5-02B 补完 |
| S5-02B | P_INH 时序失配修复 + 上方向复测 | ✅ 通过 | 12-29 回传；`FOLLOW_PITCH_INHIBIT_EN=0` 编译期禁用，上方向残余 (-9,-11)px 进 ±12px 核心死区，四方向全闭环 |
| S5-03 | OLED 双页精简（P1） | ✅ 通过 | 12-29 回传；双页清晰 3s 轮换、F39 E0 U0、车端无速度、上位机遥测零回归 |
| S5-04 | 模式二视觉自主趋近（P2） | ✅ 通过 | 12-29 回传；两轮实车标定、0x30/0x31 只增不改、9 项强制双停链逐条实证 |
| S5-05 | 模式二安全联动与故障注入专项 | ✅ 通过 | 12-30 回传；9/9 全路径代码审计+0x31 fault 码映射+人类综合实车确认，零代码改动；定量快照缺失并入 S5-06 补录 |
| S5-06 | 全车联合回归与阶段 5 验收 | ✅ 通过 | 12-30 回传，Codex §八 **10/10 全过**、满载联合稳定、零改动；阶段 5 实现正式收口 |
| S5-04 | 模式二视觉自主趋近（P2） | ⏳ 待派 | 依赖 S5-01/02/03 全过 |
| S5-05 | 安全联动与故障注入 | ⏳ 待派 | 方案 A 仍最高优先级 |
| S5-06 | 全车联合回归与阶段 5 验收 | ⏳ 待派 | Codex 阶段末验收 |

## 3. S5-01 实测数据（用户确认）

```text
设备/固件：MaixCAM-Pro（maixcam_pro）｜maixcam-pro-2026-03-23-maixpy-v4.12.5
模型来源：路线 B — MaixHub 云端自训练单类专属模型（红色「2027」镂空牌，标签 red）
  竖屏 90° 原机视角实拍约 200 张（近 120 + 中远景 80，含手/人脸/多背景干扰）
  YOLOv5s 迁移训练，320×320 RGB 等比 FIT_CONTAIN，INT8 量化，150 epochs，val_acc=1.000
  本地：TOOL\yolo_model\v2_320\model_339564.mud(287B) + model_339564.cvimodel(7,356,976B)
  板端：/root/models/maixhub/339564/model_339564.mud

W1 同帧四方向坐标映射（320×240 物理画面，不旋转/不交换/不归一化）：
  上 (cx>160) YOLO(284,107,9024,s=.71) vs BLOB(287,107,2865) Δ(-3,0)
  下 (cx<160) YOLO(49,142,13500,s=.80) vs BLOB(47,136,5414) Δ(+2,+6)
  右 (cy>120) YOLO(111,188,8446,s=.75) vs BLOB(113,189,4790) Δ(-2,-1)
  左 (cy<160→cy<120) YOLO(242,63,7956,s=.84) vs BLOB(253,57,3091) Δ(-11,+6)
  中          YOLO(175,140,7254,s=.79) vs BLOB(175,135,2787) Δ(0,+5)
  无目标      YOLO(0,0,0,s=.00) vs BLOB(0,0,0)（并成功滤除旧色块 1 次误报）
  → 四方向符号与位置一致、area 量级兼容（YOLO 框面积 > 色块像素面积，同为 uint16 像素面积）

零改动实证（WorkBuddy 核对）：
  git -C breath diff --stat -- breathing/ 为空；breathing.hex 95,247B @12-28 15:21:45 未变
  TOOL\maixcam_blob_uart_v5_f04.py 8,270B @12-28 15:18:59 零改（回滚基线）
  TOOL\maixcam_yolo_uart.py 11,067B @12-29 10:20，py_compile 0 错
  pack_blob_frame() 逐字沿用旧脚本，FRAME_12B_PARITY_VERIFIED 4 组用例字节 100% 一致

MaixPy v4.12.5 关键排障（须保留）：
  默认后台 Maix Comm Protocol 占 /dev/ttyS0，且 NPU/相机后再开 uart.UART 抛
  cannot make canonical path → 启动先 comm.rm_default_comm_listener() +
  pinmap.set_pin_function("A16","UART0_TX")，在 NPU/相机前开 uart.UART（附 termios 兜底）

现场联调与排障：
  ★ 12V 脱 ST-Link 时 TIMOUT 根因 = MaixCAM 排针 GND 线脱落（插 ST-Link 被 USB 共地掩盖），
    复接 GND 后 12V 独立供电彻底消除 TIMOUT
  NPU 320×320 单帧推理 6~20ms；TX cx=186 cy=160 A=2013 s=.58 fps=29~30 ↔
    OLED CX:190 CY:162 A:2013 E:0 U:0（面积吻合、零错帧）
  首初测 F:24 因 disp.show 位于 sleep_ms 之后 → 刷屏移到节拍补偿前，
    FRAME_PERIOD_MS=25 / DISP_DIV=8 释放帧率
  视觉端低延迟透传（CONFIRM_FRAMES=1 / ALPHA_STILL=0.72 / ALPHA_FAST=0.95 /
    CONF_ACQUIRE=0.40 / CONF_TRACK=0.25 / HOLD_MISS_FRAMES=5）消除与 follow.c 双重滤波憋顿
  人类实车反馈：「不会出现 timeout 现象」「现在挺丝滑的」「目前视觉跟云台差不多了」
```

### S5-01 门禁核对（Codex §四原文）

- [x] 不同光照下检测稳定 —— **核心链路已跑通，逐项光照定量读数顺延 S5-02 按门禁补录**
- [x] cx/cy/area 与图像一致（W1 四方向同帧对比 + 面积量级兼容）
- [x] 约 30fps（TX 29~30、OLED E:0 U:0）
- [x] NO_TGT 和 >500ms TIMEOUT 有效 —— **信号链路已验证，专项定量读数并入 S5-02**
- [x] STM32 视觉解析、跟随和安全逻辑零回归（diff 为空、hex 未变）
- [x] 12B 帧协议零改动实证；旧色块脚本零改动可回滚

**裁决：核心交付签收（定量补测由 S5-02 一次性完成，不重复单开光照测试）。**

## 4. 人类后续优化需求（登记，不塞进 S5-02）

```text
1. Yaw 跟随限幅可适当放宽：follow.h FOLLOW_MAX_YAW_DEG=60.0f（驱动层硬限 ±90.0f）
2. 云台追踪速度略慢：gimbal.h ARR_FOLLOW=11（417 步/秒 ≈ 47°/s），快速目标略跟不上
3. OLED 精简期待进入 S5-03 后落地（车端常显串口/视觉/云台状态）
→ 以上需 S5-02 门禁通过后再由 WorkBuddy/Codex 评估改动，本单与本轮补测均不改任何安全常量
```

## 5. S5-02 实测数据（用户确认，2026-12-29）

```text
零改动实证：git -C breath diff --stat -- breathing/ 为空；hex 95,247B @12-28 15:21:45；
  maixcam_yolo_uart.py 11,067B @12-29 10:20:37；旧色块脚本 8,270B @12-28 15:18:59；
  模型、阈值、硬件接线均零改动。

W1 静态四方向（OLED 实拍，中心(160,120)，竖屏 dx=cy-120 / dy=cx-160）：
  右：YT/YC -28.3/-28.5 OK，PT/PC +0.7/+0.4 OK，CX/CY 161/118，残余(-2,+1)px，
      A/F/E/U = 2948/39/0/0 ✅ 收敛精准
  左：YT/YC +23.1/+22.5 OK，PT/PC -5.9/-5.8 OK，CX/CY 160/123，残余(+3,0)px，
      A/F/E/U = 7888/38/0/0 ✅ 收敛精准
  下：YT/YC -11.1/-11.4 OK，PT/PC -26.7/-26.7 OK，CX/CY 176/102，残余(-18,+16)px，
      A/F/E/U = 2944/38/0/0 ✅ 落入 ±18px 滞回死区内
  上：F05 P_INH P1，YT/YC -18.1/-31.6 OK，PT/PC +5.8/+5.9 OK，CX/CY 242/141，
      残余(+21,+82)px，A/F/E/U = 4617/38/0/0 ❌ 上抬途中触发 P_INH 抑制锁停
  上复测：F05 P_INH P1，YT/YC -4.0/-3.7 OK，PT/PC -14.2/-14.2 OK，CX/CY 217/135，
      残余(+15,+57)px，A/F/E/U = 4656/38/0/0 ❌ 自 -26.7° 上抬至 -14.2° 再触发 P_INH
  补充：起始 CX/CY 与秒表级收敛耗时未逐个计时；整体无明显 10Hz 顿挫。
  中心微摆：Yaw 轻微左右慢摆（非抽搐），因 ±12px 软着陆余量 ~2.5°~3° 越过中心
      触达对侧 ±18px 唤醒边沿。

W2 NO_TGT：F05 NO_TGT P1｜CX:0 CY:0 F:38｜A:0 E:0 U:0｜Y:+0.0/+0.0 OK、P:+0.0/-0.3 OK；
  遮挡后双轴锁停当前位不回中/不甩动，恢复目标后秒跟 ✅
W3 >500ms TIMEOUT：人类确认「不用测了好使」（S5-01/S5-02 联调反复实证，无本轮静态照，如实标注）
W4 GIMBAL_LOST：人类不愿拆动 Pitch 编码器线束 → 按规则标注「YOLO 下未拆线复现，
  沿用 F02/F03/G03B 已实车验证之锁死不补发与 EN 常高不下坠结论」✅（零编造）
W5 丢失安全锁停 & 方案 A 双停：NO_TGT/TIMOUT 不续跟不回中位；上位机 HC-12 联测
  空格 CMD_STOP 与关上位机 >400ms 断链均使底盘+云台同步停车锁停 ✅
W6 多光照 F/E/U：亮灯 8 张实拍 F:38~39 / E:0 / U:0，A:2442~7888 ✅（较 L1 E:999/102
  大幅改善，复接 GND 后强 EMI 下零错帧）；阴影/普通变光人类确认稳定（无独立数值照）；
  ★ 强背光限制：人类实测「背光背景下识别不到」（训练数据缺强逆光剪影样本）。
W7 30s 连续跟踪：人类确认「W7 没问题（30s 未复现 Pitch 异常抬头抽搐）」✅
  → YOLO 下 L3 原抬头抽搐已消除；反而是 P_INH 过敏感误拦正常上抬。
W8 底盘满载：人类确认「底盘都好使，效果非常好」（1ms PID/IMU/里程计/HC-12/400ms 停车/
  12V 满载不复位、MaixCAM 不掉电、D36A 不过热）✅

★ 上方向 P_INH 误触发根因（已定位）：YOLO 后帧率 38~39fps，F05 遗留
  FOLLOW_PITCH_UP_STREAK_MAX = 12U 原按 30fps 估 ~400ms，现仅 ~0.31s，
  正常上抬稍慢即被抑制锁死抬头 → 属帧率提升后的时序失配，非 YOLO 检测问题。
```

### S5-02 门禁核对（Codex §四原文）

- [ ] 四方向读数完整 —— 四方向均有读数，但**上方向收敛失败（残余 +21,+82 / +15,+57 px）**，🟡 待 S5-02B 修复后复测
- [x] NO_TGT / TIMOUT 数值和状态可观察（NO_TGT 实拍完整；TIMOUT 联调反复实证并如实标注）
- [x] GIMBAL_LOST 能锁死并保持安全（按 W4 规则如实标注沿用 F02/F03/G03B 基线）
- [x] YOLO 下 Pitch 异常抬头不复现或有明确记录（30s 未复现 + P_INH 过敏感根因明确）
- [x] 现有双轴跟随和安全逻辑不回退 —— 除 P_INH 误拦上抬外全部通过 🟡

**原裁决：Conditional Pass（有条件通过）** —— 先派 S5-02B 修复上方向缺口；见 §6，已补完并全绿。

### 已知项与后续优化登记（不强求本轮改）

```text
L5（✅ 已由 S5-02B 修复）：P_INH 在 38~39fps 下过敏感（12 帧仅 0.31s）误拦正常上抬 → 编译期禁用，保留代码可回滚
L6（已知限制，接受）：强背光下 YOLO 识别不到（缺强逆光样本）→ 后续补拍 ~40 张逆光图重训
L7（手感优化，后续单）：① 中心 Yaw 轻微左右慢摆（±12/±18px 滞回边沿）
  ② FOLLOW_MAX_YAW_DEG=60° 可放宽（驱动硬限 ±90°）
  ③ ARR_FOLLOW=11（417 步/s≈47°/s）略慢，可适度提速
```

## 6. S5-02B 实测数据（用户确认，2026-12-29）

```text
git diff --stat -- breathing/：follow.h +1、follow.c 2 处条件前置开关（+2/-2）、
  breathing.uvoptx（Keil 编译自动更新 IDE 状态）；uvprojx 零改（14 个手动 .c 不变）；
  FOLLOW_PITCH_UP_STREAK_MAX=12U 与回滚代码原样保留；其余源码/.ioc/脚本/模型零改。
编译：Armcc V5.06 "0 Error(s), 0 Warning(s)"；
  新 breathing.hex 94,887B / axf 1,077,568B @2026-12-29 11:03:16（晚于源码 11:00:25）。

上方向静态收敛复测（OLED 实拍 11:07）：
  F05 HOLD P1（彻底不再触发 F05 P_INH ✅）
  Y: -3.2/-2.6 OK（偏差 0.6°）、P: +27.6/+27.5 OK（偏差 0.1°）
  CX:149 CY:111 → 竖屏残余 dx = 111-120 = -9px、dy = 149-160 = -11px
  → 双轴均进入 ±12px 核心死区，远优于 ±18px 滞回门禁 ✅
  F:40 / E:0 / U:0 / A:3936 ✅
右/左/下三方向回归：正常收敛、无 P_INH、无劣化 ✅（四方向静态收敛全数闭环）
30s 连续跟踪：Pitch 抬头抽搐仍未复现 ✅
安全联动零回归：NO_TGT / TIMOUT / 方案 A 空格 CMD_STOP / 关上位机 >400ms 双停均正常 ✅

★ S5-02 门禁闭环裁决：✅ 全部通过（上方向缺口已补完），放行 S5-03（OLED 双页精简）。
```

## 7. S5-03 实测数据（用户确认，2026-12-29）

```text
唯一源码改动：breathing\Core\Src\main.c（+120/-69 行，仅 OLED 页面绘制与轮换）：
  新增 #include "comm_uart.h"（只读 Comm_Uart_GetRxErrorCount()）；
  删除 OLED_DrawChassisPage()（车端彻底移除四轮 RPM/PWM/速度/里程计）；
  新增 OLED_DrawCommSafePage()（页0）并重写 OLED_DrawVisionGimbalPage()（页1）；
  以枚举 OLED_DISP_MODE_APPROACH 预留 APPROACH 字符串（本单不开放切换）；
  保留 INHIBIT 显示位（Follow_GetInfo()->pitch_inhibited）；
  沿用 OLED_RefreshPage(~3ms @400kHz)+Gimbal_IsSafeForBlockingIO()+3s 轮换，零全屏刷屏。
禁改实证：git status -s 仅 main.c、前单已签收 follow.h/follow.c、Keil 自动 uvoptx；
  .ioc/oled/gimbal/vision/comm_*/底盘/imu/uvprojx(14 手动 .c)/TOOL\hmi/YOLO 脚本与模型零改。
编译：Armcc V5.06，0 Error(s)/0 Warning(s)；Code=30760 RO=2708 RW=664 ZI=5592；
  新 hex 94,551B / axf 1,075,376B @2026-12-29 11:16:52（晚于 main.c 11:16:11）。

OLED 实拍（11:23）：
  页0：P0 COMM & SAFE S5-03 / U1:OK E:0 / VIS:OK F:39 E:0 / MODE:FOLLOW / SAFE:OK U3U:0
  页1：P1 G:OK F:39 C/T / Y:+21.9/+21.7 OK / P:-15.7/-13.0 MOV /
       CX:180 CY:128 A:3960 / DX:+9 DY:+22
  两页字符清晰无截断重叠，3s 轮换正常，车端不再显示四轮 RPM/PWM/里程计 ✅
F:39 / E:0 / U3U:0（无帧率下降，远高于 30fps 门禁），TIM6/TIM7 续帧无抽干 ✅
上位机零回归：U1:OK E:0，TOOL\hmi 仍完整读取四轮 RPM/PWM/里程计/IMU ✅
安全与跟随零回归：NO_TGT/TIMOUT/方案 A 空格急停(SAFE:STOP 双停)/关上位机 >400ms
  (U1:TIMEOUT/SAFE:HOLD 双停)/四方向跟随/30s 抬头不复现全确认 ✅

★ S5-03 门禁（Codex §四）全部通过，S5-01/02/02B/03 前置全达成，放行 S5-04。
```

## 8. S5-04 实测数据（用户确认，2026-12-29）

```text
改动与编译：新建 approach.h(7,919B)/approach.c(15,878B)，uvprojx +5 行注册 → 15 个手动 .c；
  comm_protocol.h(+41/-9)/c(+64)、comm_session.c(+99/-16)、main.c 接入、
  TOOL\hmi(protocol_ext.py+123 / link.py+88 / hmi_widget.py+67)；
  禁改实证：.ioc、pid/control/encoder/motor/chassis/imu.c、gimbal.h/.c、vision.h/.c、
  oled.h/.c、comm_uart.c(B1)、comm_actions.c、TOOL\protocol.py、YOLO 脚本与模型零改。
  Armcc V5.06 0 Error/0 Warning；新 hex 101,346B / axf 1,101,892B @12-29 11:54:57。

模式与协议：0=MANUAL / 1=GIMBAL_ONLY(上电默认，不趋近) / 2=VISUAL_APPROACH(仅人工 0x30=1 进入)；
  0x30 CMD_VISUAL_APPROACH(1B)：0=退出、1=进入、2=纯查询0x31(不改模式/不打断/不自动重进)；
  0x31 TELEMETRY_APPROACH(12B LE)：mode/state/fault/flags/yaw_err_001deg/target_area/
  vx_cmd_mmps/omega_cmd_mradps；0x01~0x05 仍回原 0x10(26B) 零回归。

两轮实车标定参数表（均 ≤ 硬护栏 vx≤0.20m/s、|omega|≤0.50rad/s，vx≥0 无倒车）：
  approachYawSign +1.0f（左偏+deg→+omega 左转收敛）；KpYaw 0.75→1.35；
  OmegaMax/Min 0.38/0.08→0.50/0.14 rad/s；YawDead/Wake 3.5°/5.5°；
  YawAlign/Lose 12°/16°→18°/24°；VxCruise/Crawl 0.14/0.08→0.20/0.11 m/s；
  AreaSlow/Stop/Resume 3500/6500/4500→6000/11000/8800（滞回 2200，约 25~30cm 稳停）；
  SlewVx/Omega 0.30/1.50→0.80 m/s² / 3.00 rad/s²（起速 ~0.25s/~0.16s 平滑无打滑）；
  NO_TGT_EXIT_MS 250→8000ms（前 8s 原地零速停等，满 8s 强制退出，不自动重进）。

安全退出逐条实证（均 Chassis_ForceStop + Gimbal_SafeHoldCurrent + 退出趋近 + 不自动重进）：
  CMD_STOP 空格 ✅ / HC-12 >400ms 断链 ✅ / 持续 NO_TGT(>8s) ✅ / 视觉 TIMEOUT(>0.5s) ✅ /
  人工接管 WASD/动作指令 ✅；GIMBAL_LOST 按规则沿用 F02/G03B 已验证结论 +
  Approach_IsGimbalHealthy() 代码已接入（未拆线，零编造）。
零回归：方案 A、1ms PID、HC-12 旧命令与 26B 遥测、OLED 双页(MODE:APPROACH)、
  YOLO F≈38~40 全部 ✅；人类二轮标定后反馈「跟随比之前好一些」。

★ 后续调优意愿登记（本轮不改）：0.20m/s / 0.50rad/s 护栏体感偏慢（S5-05 压测通过后再评估），
  转向死区 3.5°/5.5° 手晃时微调较频（可考虑 6°/9°）。
```

## 9. S5-05 压测数据（用户确认，2026-12-30）

```text
零改动实证：hex 101,346B @12-29 11:54:57、approach.h 7,919B、approach.c 15,878B、
  main.c 16,180B、maixcam_yolo_uart.py 11,067B 全部未变；git diff --stat 与 S5-04 交付态
  完全一致；15 个手动 .c 与硬护栏 0≤vx≤0.20m/s、|omega|≤0.50rad/s 未触碰。

统一安全出口 Approach_ExecuteSafetyExit()(approach.c:129)：
  Approach_ResetInnerLoop() → state=APPR_STATE_FAULT_EXIT(5) → 锁存 fault 与
  s_safety_latched=1 → Chassis_ForceStop()(:142) + Gimbal_SafeHoldCurrent()(:143，
  EN 常高不下坠、绝不强行解锁 LOST) → 退出 VISUAL_APPROACH。

W1 9 项故障全路径审计 + 0x31 fault 码：
  1 CMD_STOP → commEmergencyStopFlag + Approach_OnEmergencyStop()(:276) → fault=1 ✅
  2 HC-12 >400ms → Approach_OnCommTimeout()(:284) → fault=2 ✅
  3 视觉 TIMEOUT(>500ms) → approach.c:178-181 → fault=3 ✅
  4 持续 NO_TGT(>8s) → approach.c:183-199 前 8s 零速停等、满 8000ms → fault=4 ✅
  5 GIMBAL_LOST → Approach_IsGimbalHealthy()(:72-80) 任一 LOST 返 0 → :164 → fault=5
    （未拆线，沿用 F02/G03B 真机实证 + 代码审计覆盖，零编造）✅
  6 IMU 不可用 → IMU_IsAvailable()==0 每轮检查(:168-171) → fault=6（代码审计覆盖）✅
  7 云台/底盘故障 → Approach_IsChassisHealthy()(:82-91) + SetVelocity 后二次复检(:508-512)
    → fault=7（代码审计覆盖）✅
  8 目标角度/面积越界 → :205-214 检查 area<100||>45000、|yaw|>75° → fault=8 ✅
  9 人工接管 → CMD_VEL/MODE/ACTION 入口调 Approach_OnManualTakeover()(:293)
    → fault=9 并退 MANUAL ✅
  ★ 零编造声明：人类本轮以综合口头结论「都没问题，直接收尾把」确认整体通过，
    未逐条抄录注入前 vx/omega/area 快照及秒表级双停耗时 → 并入 S5-06 补录关键项。

W2 组合与边界：硬护栏双重钳位(:376-377 与 :501-504)、SlewF(0.80/3.00)、
  |yaw|≥18°(迟滞24°) 时 target_vx=0、面积 6000/11000/8800 滞回、
  4Hz 0x30=2 归为 is_pure_poll(comm_session.c:124-131，不 Abort/不改模式/不重进)、
  link.py:485-491 仅空闲每 5 周期穿插查询；人类综合确认无异常。
W3 恢复语义与安全锁存：main.c:387-390 safety_hold=(commTimedOutFlag ||
  commEmergencyStopFlag || Approach_IsSafetyLatched()) → Follow_SetSafetyHold()；
  故障退出后视觉/通信恢复仍锁停（OLED SAFE:HOLD/STOP），绝不自动重进趋近，
  直至人工显式 0x30=1/0 或人工控制；Approach_Init() 上电默认 GIMBAL_ONLY/IDLE/vx=omega=0、EN 常高。
W4 零回归：方案 A、1ms PID、IMU、里程计、HC-12 旧 0x01~0x05/0x10(26B)、OLED 双页、
  YOLO F≈38~40 E0 U0、四方向跟随、30s 抬头不复现，无 bug、无异常。

★ 裁决：✅ 签收通过（代码全路径审计 9/9 + S5-04 关键 5 项实车实证 + 人类综合签收）；
  未逐条抄录的定量快照不另开压测单，列为 S5-06 全车联合回归的补录项。
```

## 10. S5-06 收官验收与阶段 5 正式收口（2026-12-30）

```text
零改动实证：breathing.hex 101,346B / axf 1,101,892B @12-29 11:54:57（与 S5-04/S5-05
  交付态逐字节一致）；git diff --stat 与 S5-04 完全一致；15 个手动 .c 在册；
  .ioc/vision/gimbal/oled/comm_uart(B1)/comm_actions/pid/control/encoder/motor/chassis/imu/
  TOOL\protocol.py/旧色块脚本/沙盒全部 0 改动；硬护栏与定型参数零改；源码检索无激光/发射机构。

Codex §八 阶段 5 验收总表 10/10 全过：
  1 0 Error/0 Warning、15 手动 .c、最终 hex 时间戳 ✅
  2 12B 视觉帧/四条加固/旧 26B 遥测与旧命令零改，仅增量 0x30/0x31 ✅
  3 YOLO 正常亮灯/阴影稳定 F38~40 E0 U0，强背光 L6 已登记 ✅
  4 L4 四项补测全部归档（四方向全闭环 / NO_TGT / TIMOUT / GIMBAL_LOST 沿用基线+代码通路）✅
  5 OLED 双页 ~3ms + 门控 + 3s 轮换，F39 E0 U3U:0 无抽干 ✅
  6 模式二仅人工 0x30=1 启动，上电 GIMBAL_ONLY，退出不自动重进 ✅
  7 9/9 故障全路径双停审计 + S5-04 关键 5 项真机实证 + 综合签收 ✅
  8 1ms PID / HC-12 / P1 优先级 1/2/3/4/5 / 方案 A / 云台安全逻辑零回归 ✅
  9 无实体发射机构、无未批准激光实现 ✅
  10 全车满载联合（四轮+D36A 保持+MaixCAM+HC-12）：12V 不复位、MaixCAM 不掉电、
      D36A 不过热、Pitch 不下坠，人类实车确认「都没问题」✅

S5-05 三项定量快照补录（零编造声明）：人类本轮给综合实车确认，未逐条抄录
  CMD_STOP / 400ms / NO_TGT>8s 的注入前 vx/omega/area 与秒表级双停耗时 →
  按派单规定如实标注「沿用 S5-04 逐条实测 + S5-05 全路径审计与综合签收 +
  S5-06 人类实车综合确认」，WorkBuddy 审定接受该口径，不另开压测单。

★ 阶段 5 实现正式收口结论：✅ S5-01~S5-06 全链路实现与实车回归完成，
  零遗留阻塞项、零未授权改动、10/10 验收项达成。
  移交 Codex 阶段末总览验收与后续阶段规划（速览卡 BRIEF_FOR_CODEX_STAGE_06.md）。
  已知限制与后续调优清单：L1/L2/L6/L7 + 模式二护栏/死区调优 + MaixCAM 开机自启脱机部署。
```

---

**细节指针**：派单全文 → `..\DISPATCHES\STAGE_04\`；Codex 阶段 5 规划 → `breath\AI_COLLAB\PLAN_STAGE_05.md`；移交速览 → `..\BRIEF_FOR_CODEX_STAGE_06.md`；阶段 4 收口 → `STAGE_03.md` §10。

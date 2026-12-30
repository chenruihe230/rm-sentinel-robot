# 派单 S5-02B — P_INH 时序失配修复 + 上方向收敛复测（S5-02 门禁闭环）

> 派单：WorkBuddy ｜ 执行：反重力（带用户改 3~5 行 + 实车复测）｜ 2026-12-29 10:56
> 依据：`ACCEPTANCE\STAGE_04.md` §5（S5-02 Conditional Pass）
> 状态：**已派发（反重力持锁）**

---

## 1. 裁决与性质

```text
S5-02 主门禁通过（NO_TGT/TIMOUT/GIMBAL_LOST 沿用/30s 抬头未复现/方案 A 双停/满载零回归/
F38~39 E0 U0），但【上方向静态收敛失败】：残余 (+21,+82) / (+15,+57) px，
根因 = F05 遗留 FOLLOW_PITCH_UP_STREAK_MAX=12U 在 YOLO 38~39fps 下仅 ~0.31s，
误拦正常上抬 → 触发 F05 P_INH 锁停抬头。
按 Codex §四 S5-02「未通过不得进入 OLED 改版和模式二」，先派本单极小程序修正，
上方向复测通过即补完 S5-02 门禁、放行 S5-03（OLED 双页精简）。
```

## 2. 实现裁决（WorkBuddy 拍板，不许自定其他方案）

```text
★ YOLO 下 L3 原 Pitch 抬头抽搐 30s 未复现，P_INH 抑制已失去存在前提且会误伤正常上抬
  → 编译期禁用抑制逻辑，保留代码便于将来回滚（不删函数、不改算法参数）。

安全做法（★ 不要直接把 FOLLOW_PITCH_UP_STREAK_MAX 改成 0！）：
  直接设 0 会使 follow.c:374 的 `s_pitch_up_streak >= 0U` 在首帧即恒真误触发。
推荐 3~5 行实现：
  follow.h 新增：#define FOLLOW_PITCH_INHIBIT_EN   0   /* 0=禁用 F05 P_INH（YOLO 下已无抬头抽搐） */
  follow.c 第 343 行改为：
    if ((FOLLOW_PITCH_INHIBIT_EN != 0) && (s_pitch_inhibited != 0U) && (s_filt_dy > 0.0f))
  follow.c 第 358 行改为：
    if ((FOLLOW_PITCH_INHIBIT_EN != 0) && (moved_p != 0U) && (s_filt_dy > 0.0f))
  → 关闭时抑制分支永不进入，moved_p 始终走正常 Follow_UpdateAxis；
    FOLLOW_PITCH_UP_STREAK_MAX=12U 等原常量保持原样，便于未来按需恢复。
```

## 3. 允许 / 禁止

```text
允许改：breathing\Core\Inc\follow.h（仅新增 FOLLOW_PITCH_INHIBIT_EN 开关）
        breathing\Core\Src\follow.c（仅上述 2 处条件加开关，共约 3~5 行）
禁止改：.ioc、任何 .c/.h 其它行、gimbal.h/.c（含 ARR_FOLLOW=11、PITCH_ARRIVE_ERR_CNT=20）、
        vision.c/.h、oled.c/.h、main.c、maixcam_yolo_uart.py、旧色块脚本、YOLO 模型与阈值、
        P1 优先级 1/2/3/4/5、FOLLOW_MAX_YAW_DEG/FOLLOW_DEADZONE_*/KP/KD/MAX_STEP_DEG、
        任何硬件接线、沙盒任何文件
★ Yaw 限幅放宽、巡航提速、中心慢摆、强背光重训均不在本单，后续单另议
```

## 4. 验收（补完 S5-02 门禁的上方向缺口）

```text
1. Keil 0 Error / 0 Warning；hex 重新编出并记录时间戳；14 个手动 .c 不变
2. 上方向静态收敛：红色「2027」牌置画面上方，OLED 不再出现 F05 P_INH，
   到达 HOLD 且残余像素误差进入 ±18px 滞回死区内（记录 YT/YC、PT/PC、CX/CY、残余 dx/dy、F/E/U）
3. 右/左/下四方向快速回归：无 P_INH、收敛与 S5-02 一致（不劣化）
4. NO_TGT / TIMOUT / 方案 A CMD_STOP 与 400ms 双停联动零回归
5. 30s 连续跟踪：Pitch 抬头抽搐仍不复现
6. 禁改文件零触碰实证（git diff 仅限 follow.h/.c 上述行）
```

## 5. 可复制提示词（整段粘给反重力）

```
你是反重力。这是 RM 哨兵机器人项目【派单 S5-02B：P_INH 时序失配修复 + 上方向收敛复测】，
目的：补完 S5-02（L4 静态补测）门禁缺口后放行 S5-03（OLED 双页精简）。
项目全景：主工程 breathing（D:\stm32\stm32f4\breath\breathing）阶段 4 已正式收口，
阶段 5 已批准启动；S5-01（MaixCAM Pro NPU YOLO 自训练 red 模型）已核心交付签收；
S5-02 纯实测主门禁通过（NO_TGT/TIMOUT/GIMBAL_LOST 沿用/30s 抬头未复现/方案 A 双停/满载零回归/
F38~39 E0 U0），但上方向静态收敛失败。
分工：人类编译下载/实车签收；你按下面裁决改 3~5 行并带用户复测；WorkBuddy 收口派 S5-03；
      称呼统一「反重力」，不写 Argon。

【已定位根因（WorkBuddy 拍板）】
YOLO 后帧率 38~39fps，follow.c:24 的 FOLLOW_PITCH_UP_STREAK_MAX=12U 原按 30fps 估
~400ms，现仅 ~0.31s，正常上抬稍慢即触发 F05 P_INH 抑制锁停抬头
（实测上方向残余 +21,+82 / +15,+57 px，收敛失败）。
YOLO 下 L3 原抬头抽搐 30s 未复现 → P_INH 已无存在前提，编译期禁用并保留代码便于回滚。

【★ 实现裁决（不要自定其他方案）】
★ 千万不要把 FOLLOW_PITCH_UP_STREAK_MAX 直接改成 0：
  follow.c:374 的 `s_pitch_up_streak >= 0U` 会在首帧恒真误触发！
推荐 3~5 行：
  follow.h 新增：#define FOLLOW_PITCH_INHIBIT_EN   0
  follow.c:343 改为：if ((FOLLOW_PITCH_INHIBIT_EN != 0) && (s_pitch_inhibited != 0U) && (s_filt_dy > 0.0f))
  follow.c:358 改为：if ((FOLLOW_PITCH_INHIBIT_EN != 0) && (moved_p != 0U) && (s_filt_dy > 0.0f))
关闭时抑制分支永不进入，moved_p 始终走正常 Follow_UpdateAxis；原常量保持不动。

【允许改】breathing\Core\Inc\follow.h（仅新增开关）、follow.c（仅上述 2 处条件加开关）
【禁止改】.ioc、任何其它 .c/.h 行、gimbal.h/.c（含 ARR_FOLLOW=11、PITCH_ARRIVE_ERR_CNT=20）、
          vision.c/.h、oled.c/.h、main.c、maixcam_yolo_uart.py、旧色块脚本、YOLO 模型与阈值、
          P1 优先级 1/2/3/4/5、FOLLOW_MAX_YAW_DEG/FOLLOW_DEADZONE_*/KP/KD/MAX_STEP_DEG、
          任何硬件接线、沙盒任何文件
★ Yaw 限幅放宽、巡航提速、中心慢摆、强背光重训均不在本单

【验收】
1. Keil 0 Error/0 Warning；记录新 hex 时间戳；14 个手动 .c 不变
2. 上方向静态收敛：红牌置画面上方，OLED 不再出现 F05 P_INH，到 HOLD 且残余进入
   ±18px 滞回死区内（记录 YT/YC、PT/PC、CX/CY、残余 dx/dy、F/E/U）
3. 右/左/下快速回归：无 P_INH、收敛不劣化
4. NO_TGT / TIMOUT / 方案 A CMD_STOP 与 400ms 双停联动零回归
5. 30s 连续跟踪：Pitch 抬头抽搐仍不复现
6. git diff 实证仅 follow.h/.c 上述几行

【回传】改动行与 git diff、编译结果与 hex 时间戳、上方向复测数据、三方向回归、
安全联动与 30s 结果，明确结论 S5-02 门禁是否补完、是否可派 S5-03。
```

# 派单 S6-03 — L7 中心 Yaw 慢摆治理（P1，先稳定性）

> 派单：WorkBuddy ｜ 执行：反重力 + 人类实车验证 ｜ 2026-12-30 10:35
> 权威规划：`D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_06.md`（§五 S6-03）
> 前置：**S6-02 门禁全过** ｜ 状态：**门禁待放行**

---

## 1. 范围（先稳定性，不同时改限幅和速度）

```text
做：诊断并治理静止目标在画面中心时 Yaw 轻微左右慢摆；
    固定当前 Yaw 软件限幅（FOLLOW_MAX_YAW_DEG=60.0f）与 ARR_FOLLOW=11（417步/秒）；
    区分「中心慢摆 / 目标移动 / 编码器噪声」，只调整跟随死区、阻尼或软着陆参数。
不做：不改 Yaw 限幅与跟随速度（那是 S6-04）、不改模式二死区（S6-05）、
      不碰硬护栏、不改变 GIMBAL_LOST 与安全保持、不改 L1/L2 与 Pitch 安全常量。
```

## 2. 冻结基线与根因线索

```text
中心慢摆现象（S5-02 实测）：目标置中心时 Yaw 轻微左右连续慢摆（非抽搐），
  疑因 follow.c 的 ±12px 软着陆余量 ~2.5°~3° 越过中心触达对侧 ±18px 唤醒边沿。
当前参数：FOLLOW_DEADZONE_PX=12、FOLLOW_DEADZONE_OUT_PX=18、
  KP_YAW=KP_PITCH=0.16f、KD_YAW=KD_PITCH=0.08f、FOLLOW_MIN_DRIVE_DEG=1.95f、
  FOLLOW_MAX_STEP_DEG=3.3f、FOLLOW_MAX_YAW_DEG=FOLLOW_MAX_PITCH_DEG=60.0f、ARR_FOLLOW=11。
保护：GIMBAL_LOST / NO_TGT / TIMEOUT / 方案 A 双停、FOLLOW_PITCH_INHIBIT_EN=0、P1 优先级。
```

## 3. 工作项

```text
W1 证据先行：OLED/上位机记录中心慢摆的 YT/YC/CX/CY 波形与幅度（约值），
   区分目标静止慢摆 vs 目标移动 vs 编码器噪声；未定性前不许改参数
W2 小步单变量调整（仅限 follow.h/.c 的死区/阻尼/软着陆参数），每次记录改动与实车效果；
   ★ 严禁同时改 FOLLOW_MAX_YAW_DEG 与 ARR_FOLLOW
W3 实车复测：静止目标 30s 中心保持、四方向收敛残差、正常目标移动响应、
   GIMBAL_LOST/NO_TGT/TIMEOUT 零回归；所有改动可回退并记录回退值
```

## 4. 门禁（Codex §五 S6-03）

```text
- [ ] 静止目标中心慢摆幅度下降（前后对比有记录）
- [ ] 四方向收敛残差不回退
- [ ] 正常目标移动响应无明显变慢
- [ ] GIMBAL_LOST / NO_TGT / TIMEOUT 无回归
- [ ] 30s 保持测试无持续振荡
- [ ] Yaw 限幅与 ARR_FOLLOW 未改动（代码实证）
```

## 5. 允许 / 禁止

```text
允许改：breathing\Core\Inc\follow.h、Core\Src\follow.c（仅死区/阻尼/软着陆参数，单变量小步）
禁止改：FOLLOW_MAX_YAW_DEG、ARR_FOLLOW、gimbal.h/.c（含 ARR_FOLLOW=11、
        PITCH_ARRIVE_ERR_CNT=20）、approach.h/.c、vision.h/.c、oled.h/.c、main.c、.ioc、
        任何硬护栏、方案 A 与 9/9 故障退出、P1 优先级、硬件与模型
```

## 6. 可复制提示词（整段粘给反重力）

```
你是反重力。这是 RM 哨兵机器人项目【派单 S6-03：L7 中心 Yaw 慢摆治理（P1）】。
依据 D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_06.md §五 S6-03；S6-02 门禁须已通过。
原则：先解决稳定性，不同时改角度限幅和速度。称呼统一「反重力」，不写 Argon。

【冻结基线】
中心慢摆现象（S5-02 实测）：目标置中心时 Yaw 轻微左右慢摆，疑因 ±12px 软着陆余量
  ~2.5°~3° 越过中心触达对侧 ±18px 唤醒边沿。
当前 follow.h：DEADZONE=12 / DEADZONE_OUT=18 / KP=0.16 / KD=0.08 / MIN_DRIVE_DEG=1.95 /
  MAX_STEP_DEG=3.3 / MAX_YAW_DEG=MAX_PITCH_DEG=60.0；gimbal.h ARR_FOLLOW=11(417步/s)。
保护：GIMBAL_LOST / NO_TGT / TIMEOUT / 方案 A 双停、FOLLOW_PITCH_INHIBIT_EN=0、P1 优先级。
STM32 hex 101,346B @12-29 11:54:57。

【工作项】
W1 证据先行：记录中心慢摆 YT/YC/CX/CY 波形与幅度（约值），区分中心慢摆/目标移动/
  编码器噪声；未定性前不许改参数
W2 小步单变量调整（仅 follow.h/.c 的死区/阻尼/软着陆参数），每次记录改动与实车效果；
  ★ 严禁同时改 FOLLOW_MAX_YAW_DEG 与 ARR_FOLLOW
W3 复测：静止目标 30s 中心保持、四方向收敛残差、正常目标移动响应、
  GIMBAL_LOST/NO_TGT/TIMEOUT 零回归；所有改动可回退并记录回退值

【门禁（Codex §五 S6-03）】
中心慢摆幅度下降(前后对比) / 四方向收敛残差不回退 / 正常移动响应无明显变慢 /
GIMBAL_LOST·NO_TGT·TIMEOUT 无回归 / 30s 保持无持续振荡 /
FOLLOW_MAX_YAW_DEG 与 ARR_FOLLOW 未改动(代码实证)

【允许改】Core\Inc\follow.h、Core\Src\follow.c（仅死区/阻尼/软着陆，单变量小步）
【禁止改】FOLLOW_MAX_YAW_DEG、ARR_FOLLOW、gimbal.h/.c(含 PITCH_ARRIVE_ERR_CNT=20)、
          approach.h/.c、vision.h/.c、oled.h/.c、main.c、.ioc、硬护栏、方案 A 与 9/9
          故障退出、P1 优先级、硬件与模型

【回传】慢摆定性证据、逐次参数改动与回退值、编译与 hex 时间戳、30s 与四方向实测、
安全零回归、门禁是否全过、是否可进 S6-04。
```

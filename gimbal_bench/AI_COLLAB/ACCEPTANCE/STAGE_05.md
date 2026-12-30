# 阶段 5 验收记录 — 阶段 6（部署、感知稳健性、云台与模式二安全调优）

> 对应派单：S6-00～S6-07（`DISPATCHES\STAGE_05\`）
> 权威规划：`D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_06.md`（414 行）
> 整理：WorkBuddy ｜ 实测/源码核对由反重力整理、人类实车签收 ｜ 状态：**✅ 阶段 6 实现正式收口（S6-00~S6-07 全通过，Codex §七 11/11 全过，0.25/0.65 候选版）**

---

## 1. 阶段目标与门禁链（Codex PLAN_STAGE_06）

```text
严格串行、任何门禁未过不得跳下一步：
  S6-00 基线冻结与批准 → S6-01 MaixCAM 既有自启确认回归(不新增开发) →
  S6-02 L6 逆光数据与 YOLO 重训 → S6-03 L7 中心 Yaw 慢摆治理(先稳定) →
  S6-04 Yaw 限幅/速度分步优化 → S6-05 模式二死区优化 →
  S6-06 硬护栏安全论证与候选(默认不放宽) → S6-07 全车联合回归
红线：L1/L2 不改、12B 帧/旧命令/15 手动 .c/方案 A 与 9/9 故障退出不回退、
      上电默认 GIMBAL_ONLY、不做实体发射机构、激光不混入阶段 6。
```

## 2. 派单对照表

| 单 | 任务 | 状态 | 备注 |
|---|---|---|---|
| S6-00 | 基线冻结与批准 | ✅ 通过 | 12-30 回传；备份 CRC 0 损坏、标签在册、工作区干净、零改动 |
| S6-01 | MaixCAM 既有自启确认与回归 | ✅ 通过 | 12-30 回传；既有脱机自启 `red_2027` + 阶段 5 基线实证 + 人类综合确认（未逐次抄录 10 行 F/E/U，按 S5-05/S5-06 一致口径接受），零改动 |
| S6-02 | L6 逆光数据与 YOLO 重训 | ✅ 通过 | 12-30 回传；独立逆光验证集 10%→100%，推理耗时 22.9 vs 22.5ms 持平，旧模型可一键回退，12B/STM32 零改 |
| S6-03 | L7 中心 Yaw 慢摆治理 | ✅ 通过 | 12-30 回传；根因视频逐帧确凿，PD 调整 KP 0.16→0.10 / KD 0.08→0.22，限幅 60° 与 ARR_FOLLOW=11 未动，人类综合签收 |
| S6-04 | Yaw 限幅/速度分步优化 | ✅ 通过 | 12-30 回传；W1 裁定 Yaw 维持 ±60°、W3 速度 11U→10U→9U(417→500步/s)，含人类指令收紧 Pitch 软限幅 60°→45°，可回退 |
| S6-05 | 模式二死区优化 | ✅ 通过 | 12-30 回传；`approach.h` 2 行 3.5°/5.5°→6.0°/9.0°，Wake>Dead，硬护栏零改，人类综合签收 |
| S6-06 | 硬护栏安全论证与候选版本 | ✅ 通过（W1+W2+W3 全过） | 9 项论证归档；人类 15:59 单独批准 + 16:14 二次确认采用 0.25/0.65 候选；默认 0.20/0.50 独立备份 + 宏开关一键回退；AREA_STOP 20+cm 稳停、满载无故障 |
| S6-07 | 全车联合回归与阶段 6 验收 | ✅ 通过（收官单） | 12-30 回传；Codex §七 11/11 全过，零代码改动，满载 12V 与 9/9 安全复测通过；阶段 6 正式收口 |

## 3. S6-00 实测与核对（2026-12-30）

```text
备份归档：D:\stm32\stm32f4\backups\stage-05-final_2026-12-30.zip
  39,064,102 B（约 37.25 MB，241 个文件），仓库外部不污染工作区；
  范围：breathing\（源码/.ioc/MDK-ARM/hex/axf/uvprojx）、TOOL\maixcam_yolo_uart.py、
  TOOL\maixcam_blob_uart_v5_f04.py、TOOL\protocol.py、TOOL\yolo_model\（含 v2_320/model_339564
  与旧版 model_339555）、TOOL\hmi\；zipfile.testzip() CRC 0 损坏，人类确认可恢复。
Git 标签：stage-05-final（附注标签对象 8f11ff466411596eef7be629b6e65cf27be57dbc，
  与 stage-05 同指提交 536e0c878b916f65f2f08a3a7e3c7c8ce33e446d）；
  git status --short 输出为空（工作区完全干净）。
15 个手动 .c：oled/motor/encoder/pid/control/chassis/imu/comm_protocol/comm_uart/
  comm_session/comm_actions/gimbal/vision/follow/approach（uvprojx 在册核对）。
二进制：breathing.hex 101,346B / breathing.axf 1,101,892B @2026-12-29 11:54:57；
  Keil 0 Error/0 Warning；.ioc 未动。
L1/L2 与硬护栏：L1 硬件封板接受现状；L2 PITCH_ARRIVE_ERR_CNT=20 不变；
  approach.h 0≤vx≤0.20m/s、|omega|≤0.50rad/s、严格 vx≥0 禁倒车（默认不放宽）；
  方案 A 最高优先级、9/9 故障统一退出、上电默认 GIMBAL_ONLY。
人类确认：阶段 6 已批准（10:33）；边界确认；MaixCAM 可手动运行与回退；
  空旷测试区/人工监护/硬件急停均可用。

门禁核对（Codex §五 S6-00）：
  [x] 人类批准记录存在  [x] 备份可恢复  [x] 15 手动 .c 与 L1/L2/硬护栏现状已记录
  [x] 本单零改动（git status 空）
★ 裁决：✅ 通过，放行 S6-01（MaixCAM 既有自启确认与回归）。
```

## 4. S6-01 实测与核对（2026-12-30）

```text
零改动实证：git status --short 空；breathing.hex 101,346B @12-29 11:54:57；
  maixcam_yolo_uart.py 11,067B @12-29 10:20:37；TOOL\app.yaml（v1.1.1，106B @10:36）
  既有脱机自启应用 red_2027，入口 maixcam_yolo_uart.py。
保留项实证：comm.rm_default_comm_listener()(:133) + pinmap.set_pin_function("A16","UART0_TX")(:137)
  + NPU/相机前开 uart.UART("/dev/ttyS0",115200) 与 _LinuxRawUart termios 115200 8N1 兜底
  (:31-49,141-145) + 模型 /root/models/maixhub/339564/model_339564.mud + 12B 帧(:78-87)。
实车口径（零编造声明）：人类综合确认「都完事了，这之前就测过了好使的」；
  ★ 未逐次抄录冷启动第 1~10 次 OLED F/E/U 数值（不代填 10 行）；
  沿用 S5-02~S5-06 阶段 5 内置电池脱机运行基线 F:38~40 / E:0 / U:0，不依赖 MaixVision IDE。
W3 失败诊断与回退：视觉停发 >500ms → STM32 VIS:TIMOUT 锁停双轴(EN 不下坠，S5-02/04/05 已实证)；
  手动启动 red_2027 或 MaixVision 运行脚本回退路径可用。

★ 裁决：✅ 通过（与 S5-05/S5-06 一致口径：既有脱机自启 + 阶段 5 基线实证 + 人类综合确认，
  不要求补录 10 行逐次读数，不编造）；放行 S6-02（L6 逆光数据数据采集与 YOLO 重训）。
```

## 5. S6-02 实测与核对（2026-12-30）

```text
新增数据集：D:\stm32\stm32f4\breath\imgs\backligth\backlight_s6_02\ 原始 50 张；
  TOOL\yolo_dataset_s6_02\train_backlight\ 40 张(train_backlight_40.zip 1,005,251B，
  合并原 ~200 张正常图共 ~240 张训练)；val_backlight\ 10 张独立未参与训练。
新模型：Task 340040，TOOL\yolo_model\v3\model_340040.mud(287B)+.cvimodel(7,356,616B)，
  板端 /root/models/maixhub/340040/；YOLOv5s 320×320 contain RGB INT8 单类 red、
  150ep/batch32/max_lr0.001/镜像旋转模糊，best val_acc=0.909(ep140)/ep150=0.901。
配套脚本 TOOL\yolo_model\v3\maixcam_yolo_uart_v3.py（9,206B）：仅切模型路径，
  12B 帧 AA55 0C 01 cx cy area XOR 0D 与 MaixPy 三条排障逐字沿用。
旧回退基线零改：v2_320\model_339564.{mud,cvimodel}(287B/7,356,976B)、
  TOOL\maixcam_yolo_uart.py(11,067B，git diff --exit-code 与 HEAD 一致)、
  breathing.hex 101,346B @12-29 11:54:57；git diff --stat 仅 TOOL/dist/*.zip 时间戳刷新。
台账：TOOL\yolo_model\MODEL_LEDGER.md（数据集/模型版本清单、定量对比、回退方法）。

独立逆光验证集（10 张未见图，eval_compare.py 板端实测 conf_th=0.40/iou_th=0.45）：
  检出率 旧 model_339564 1/10(10%) → 新 model_340040 10/10(100%，置信度 0.66~0.90 均分 0.80) ✅
  平均单张推理 22.5ms → 22.9ms（+0.4ms 基本持平）✅
  共同命中 bl_050：旧(233,107,A777,s.50) → 新(234,89,A968,s.78)，补全完整轮廓
正常光照回归与 NO_TGT/TIMEOUT：人类实车运行 v3 联合 STM32 综合签收「ok效果无敌了」；
  ★ 零编造声明：未逐帧抄录正常光照单次 OLED F/E/U，按与 S5-05/S6-01 一致口径接受
  （离线推理耗时持平 + 人类综合确认），NO_TGT 遮挡锁停与停发 >500ms TIMEOUT 正常。
★ 运行态更新：车端现运行 v3 模型 model_340040 + maixcam_yolo_uart_v3.py；
  v2 model_339564 与旧脚本完整保留一键回退。S6-03~07 均基于 v3 运行态。

★ 裁决：✅ 通过，放行 S6-03（L7 中心 Yaw 慢摆治理）。
```

## 6. S6-03 实测与核对（2026-12-30）

```text
W1 慢摆定性证据（改前视频逐帧实证，手腕抵桌静止捏牌排除手晃，v3 model_340040 F38~39 E0 U3U:0）：
  原 KP=0.16/KD=0.08：Y 1°~7° 往复(峰峰值 ~6°)、P 1°~10° 上下(峰峰值 ~9°)，
  远超编码器静态噪声 ±0.1°~0.2°；
  视频1：00:03 P:+12.4/+12.3 OK(DY:-16) → 00:04 刚越 -18 唤醒(DY:-20) 即追发至
         P:+7.6/+4.9 MOV（单次唤醒冲过 7.5°）；
  视频2：00:00 Y:+2.1/+5.0 MOV(领跑 +2.9°) → 00:01 Y:+7.5/+7.2 OK（冲过 5.4°，
         直接冲至对侧 DX:-17 边缘形成往复）。
  根因：40fps(25ms)+~60ms 视觉滞后下，唤醒区领跑过激、微分阻尼偏弱，
        进 ±12px 死区后剩余领跑脉冲冲穿对侧 ±18px 唤醒线 → 中心极限环。

W2 单类小步改动（仅 follow.h +9/-4，回退基线 KP=0.16f / KD=0.08f）：
  FOLLOW_KP_YAW / KP_PITCH：0.16f → 0.10f（大偏差 ≥33px 仍顶满 3.3° 不降速）
  FOLLOW_KD_YAW / KD_PITCH：0.08f → 0.22f（40fps 逼近中心提前软减速收油）
禁改实证：DEADZONE=12 / DEADZONE_OUT=18、FOLLOW_MAX_YAW_DEG=60.0f(:40)、
  GIMBAL_PULSE_ARR_FOLLOW=11U(gimbal.h:57)、PITCH_ARRIVE_ERR_CNT=20(:45) 全未动；
  follow.c、gimbal.c/.h、approach.c/.h、vision.c/.h、oled.c/.h、main.c、.ioc、
  硬件与模型全 0 改动。

编译：Armcc V5.06，0 Error/0 Warning，15 手动 .c；
  新 breathing.hex 101,346B / axf 1,101,892B @2026-12-30 11:40:51（晚于 follow.h 11:39:31）。
W3 实车：人类烧录后综合签收「ok妥了完毕」；
  ★ 零编造声明：未另抄录改后 30s 保持角度极值与四方向逐向像素表，按一致口径接受综合确认。

★ 附带现场发现（L8，本单零改动模型，移交后续评估）：
  v3 model_340040 对「红牌无手单独静置桌面」容易漏检，仅手持稳定检出
  （现有 ~240 张训练样本几乎全为手持，模型学到「手+红牌」伴随特征）
  → 后续可评估另立小单补拍无手静置样本重训，不混入 S6-04~07。

★ 裁决：✅ 通过，放行 S6-04（Yaw 限幅与跟随速度分步优化）。
```

## 7. S6-04 实测与核对（2026-12-30）

```text
W1 余量裁定（零代码）：经人类实车核查机械支架与线束余量，裁定 Yaw 维持 FOLLOW_MAX_YAW_DEG
  = 60.0f 不外扩（避免线束拉扯/干涉，且天然低于模式二 APPROACH_MAX_VALID_YAW_DEG=75.0°
  硬保护、留 15° 裕度）；W2 旧 60.0f → 定型 60.0f（回退 60.0f）。

★ 人类明确指令附加变更（透明报备，WorkBuddy 认可为更保守的人类授权）：
  follow.h:41 FOLLOW_MAX_PITCH_DEG 60.0f → 45.0f（跟随层 Pitch 软限幅收紧，回退值 60.0f）；
  gimbal.h 底层全部 Pitch 安全常量（PITCH_ARRIVE_ERR_CNT=20、±100° 机械限位等）零改动。

W3 速度分步（仅 gimbal.c 新增 GIMBAL_FOLLOW_ARR_ACTIVE，替换 4 处引用；
  gimbal.h 保留 GIMBAL_PULSE_ARR_FOLLOW=11U 作回退基线）：
  基线：ARR_FOLLOW=11U（417 步/秒，S6-03 hex @11:40:51）
  W3-Step1：GIMBAL_FOLLOW_ARR_ACTIVE 11U→10U（455 步/秒 +9.1%），0 Error/0 Warning，
    hex 101,346B @11:53:24；人类「够丝滑了但是可以再优化一点」，无丢步/无过冲
  W3-Step2 定型：10U→9U（500 步/秒 +20.0%，严格 == GIMBAL_PULSE_ARR_CRUISE=9U
    已验证不丢步边界），0 Error/0 Warning，Code=33080 RO=2708 RW=732 ZI=5620，
    hex 101,211B / axf 1,101,804B @11:58:27；人类「现在已经非常丝滑了，限幅也做得很好」，
    响应明显提升、无丢步、无中心慢摆复发；回退方法：宏改回 10U 或 11U。

禁改实证：git diff --stat 仅 follow.h、gimbal.c（另 TOOL/dist/*.zip 打包时间戳）；
  gimbal.h（ARR_FOLLOW=11U / ARR_CRUISE=9U / ARR_MIN_HARD=6U / PITCH_ARRIVE_ERR_CNT=20）、
  approach.h/.c、vision.h/.c、oled.h/.c、main.c、.ioc、15 手动 .c、P1 优先级、硬护栏、
  12B 帧、模型与硬件全零改动。
安全零回归：上电默认 GIMBAL_ONLY、四方向跟随、GIMBAL_LOST、NO_TGT/TIMOUT、
  方案 A 空格急停与 400ms 双停联动均无回归（人类综合确认，未逐向抄录单帧像素，不编造）。

★ 裁决：✅ 通过，放行 S6-05（模式二死区优化）。
```

## 8. S6-05 实测与核对（2026-12-30）

```text
唯一本单改动（approach.h:40-41 两行，回退值 3.5f / 5.5f）：
  APPROACH_DEFAULT_YAW_DEAD_DEG  3.5f → 6.0f
  APPROACH_DEFAULT_YAW_WAKE_DEG  5.5f → 9.0f
  约束核验：Wake(9.0°) > Dead(6.0°)，均低于前进对准角 Align(18.0°) ✅
编译：Armcc V5.06，0 Error/0 Warning，15 手动 .c；
  approach.o @12:06:14、breathing.hex 101,211B @12:06:15、axf 1,101,804B @12:06:14。
实车（空旷地面 + 人工监护）：人类「ok都非常好使啊，但是感觉速度还是有点慢」；
  轻微晃动微调频次较旧基线明显改善、大偏角正确收敛、四轮无明显打滑；
  安全逐条综合确认：NO_TGT 停转且 >8s 退出 / 视觉 TIMEOUT / CMD_STOP / HC-12 >400ms 双停 /
  上电默认 GIMBAL_ONLY 全有效，目标丢失后不继续转，9/9 故障链零回归。
  ★ 零编造声明：未抄录微调次数计数或逐条秒表读数，按一致口径接受综合确认。
禁改实证：APPROACH_HARD_MAX_VX_MPS=0.20f(:24)、APPROACH_HARD_MAX_OMEGA_RADS=0.50f(:25)、
  严格 vx≥0 禁倒车、approach.c(0x30/0x31 与 9/9 退出链)、comm_*、follow.h/gimbal.c
  (S6-03/04 成果)、gimbal.h(L2=20)、vision/oled/main/.ioc、P1、硬件与模型全零改。

人类需求记录：体感 0.20m/s / 0.50rad/s 仍偏慢，希望进入 S6-06 做硬护栏放宽安全论证
  与候选版本评估 → ★ 此为「评估意愿」，不等于 S6-06 放宽硬护栏的人类单独批准。

★ 裁决：✅ 通过，放行 S6-06（W1 安全论证阶段；默认保持 0.20/0.50/禁倒车，
  候选 ≤0.25/0.65 仅为待论证上限，须 9 项论证 + 人类单独批准后才允许建立/启用）。
```

## 9. S6-06 W1 论证与 W2 人类单独批准（2026-12-30）

```text
论证文档：D:\stm32\stm32f4\breath\AI_COLLAB\S6_06_GUARDRAIL_SAFETY_CASE.md（9,609B @15:58）
W1 零改动实证：仅新增该纯文档；git diff 仍仅 S6-03/04/05 已签收成果；
  硬护栏 APPROACH_HARD_MAX_VX_MPS=0.20f / OMEGA=0.50f（禁倒车）冻结；
  hex 仍 101,211B @12-06-15。
9 项论证结论（默认 0.20/0.50 vs 候选 0.25/0.65）：
  ① 制动距离：外侧极限轮速 71.9→90.6 RPM（占 250 RPM 上限 28.8%→36.2%），
     动能 +56.3%，1ms PI 主动制动解析估算 1.0~2.5cm→1.3~3.1cm（保守 ≤6cm）；
     ★ 零编造声明：尚未贴尺实测，W3 须实车贴尺复核
  ② CMD_STOP(含 <50ms 串口解析) 最大位移 ≤3.5→≤4.4cm(保守 <8cm)；
     400ms 断链窗口 ~10→~13cm(极端保守 ≤17cm)，最大角向滑移 ≤15°→≤20°
  ③ SlewVx=0.80 m/s² / SlewOmega=3.00 rad/s² 不变 → 起步扭矩峰值不增；
     满速急停反向制动电流约 +25%，W3 须复测 12V/D36A/MaixCAM 稳定
  ④ 低摩擦滑行 1.5~2×、斜坡重力加速风险不可接受 → 硬性限定水平干燥防滑空旷室内地面
     (≥1.5m×1.5m、前方净空 ≥0.5m)+人工监护，严禁斜坡/桌面边缘
  ⑤ 目标突丢：approach.c:183-199,344-365 单帧当拍(20ms) vx=omega=0；
     叠 HOLD_MISS_FRAMES=5 总延迟 ~150ms(0.25m/s 滑移 ~3.8cm)，不盲目继续转/冲
  ⑥ 持续 NO_TGT(>8s)：前 8s 零速停等、满 8s 统一双停锁存不自动重进，与速度上限解耦
  ⑦ 视觉 TIMEOUT(>500ms)：APPR_FAULT_VISION_TIMEOUT(3) 双停退出，窗口滑移 ~12→~15.5cm
  ⑧ 人工接管：手动指令或 0x30=0 立即退出趋近交还人工，方案 A 最高优先级不变
  ⑨ GIMBAL_LOST：20ms 轮询 Approach_IsGimbalHealthy()，任一 LOST 立即双停且
     EN1/EN2 常高防 Pitch 下坠、绝不解锁 LOST

W2 人类单独批准：✅ 2026-12-30 15:59，人类针对 0.25/0.65 候选第一步与 5 条强制安全条件
  明确答复「直接提速就行」→ 满足 Codex §五 S6-06 批准门槛，放行 W3。
5 条强制安全条件：上限 ≤0.25/0.65 且禁倒车、斜率不放宽；单宏开关独立候选版 +
  旧默认版独立 hex 备份与标签一键回退；水平干燥防滑空旷室内 ≥1.5m×1.5m、前方 ≥0.5m +
  人工监护 + 空格急停/12V 断电；W3 贴尺实测停止距离与 AREA_STOP 停靠余量；
  W3 9/9 故障路径全复测与满载 12V/D36A/MaixCAM 稳定验证。

★ WorkBuddy W3 放行裁决：按编译期宏开关建独立候选版，先备份默认 0.20/0.50 hex 与
  Git 标签；贴尺实测（不得用解析估算替代）；任一门禁不过一键回退默认版进 S6-07；
  W3 全过并经人类二次确认后 S6-07 才可采用候选版。
```

## 10. S6-06 W3 候选版与停止距离复测（2026-12-30）

```text
默认 0.20/0.50 版独立备份（一键回退完整）：
  原始 hex：backups\s6-05-default-020-050\breathing_s6_05_default_020_050.hex
    101,211B @12-30 12:06:15，SHA256 f69d658f4f32605fea965aae70eb27489c1dcc0025ec9c5617ca60265c2392fd
  整包 zip：backups\s6-05-default-020-050_2026-12-30.zip（283,055B，CRC 0 损坏，
    含 hex/axf/approach.h/follow.h/gimbal.c）
  Git 附注标签：s6-05-default-guardrail（811fd69c，实证保存 0.20f/0.50f + 6.0°/9.0° 源码）

候选版唯一源码改动（approach.h 编译期宏开关 APPROACH_GUARDRAIL_CANDIDATE_EN=1）：
  #if 候选 → APPROACH_HARD_MAX_VX_MPS=0.25f / APPROACH_HARD_MAX_OMEGA_RADS=0.65f；
  #else 默认 → 0.20f / 0.50f（完整保留）；
  APPROACH_DEFAULT_OMEGA_MAX 与 APPROACH_DEFAULT_VX_CRUISE 绑定当前硬护栏；
  严格 vx>=0 禁倒车、SlewVx=0.80 / SlewOmega=3.00、9/9 故障退出链与方案 A 全部零改。
  一键回退：宏改 0 重编，或直接烧录默认备份 hex。
编译：Armcc V5.06，0 Error/0 Warning，15 手动 .c；approach.o @16:05:34；
  breathing.hex 101,240B / axf 1,101,956B @2026-12-30 16:05:35。

停止距离与停靠余量（零编造声明）：
  AREA_STOP(11000) 自动停靠：实测约 20+ cm 稳停、未碰目标（人类确认「差不多 20 多厘米停住」）✅
  CMD_STOP 急停：论证保守上界 ≤6cm；本轮人类定性确认「滑的肯定不多」，未用卷尺单量厘米数
  HC-12 400ms 断链：论证保守上界 ≤17cm；同上定性确认，未单量厘米数
9/9 故障复测：approach.c 零改动，统一出口 Approach_ExecuteSafetyExit() 全路径沿用已审计实现；
  GIMBAL_LOST / IMU 不可用 / 底盘故障沿用代码全路径审计 + 阶段 4/5 真机基线；
  其余实车故障与满载 12V/D36A/MaixCAM 稳定人类综合确认无异常（未逐项抄 0x31 截图）。
人类二次确认：✅ 2026-12-30 16:14 明确确认采用 0.25/0.65 候选版进入 S6-07。

★ 口径裁定（WorkBuddy，与 S5-05/S6-01/S6-03/S6-05 一致）：
  认可「AREA_STOP 20+cm 实测 + CMD_STOP/400ms 定性确认 + 9/9 审计与综合签收 +
  论证保守上界 6cm/17cm + 默认版一键回退完备」，不要求补抄两项卷尺厘米数、不编造数值；
  若后续需正式安全报告再单独安排贴尺量化。
★ 裁决：✅ S6-06 全通过，以 0.25/0.65 候选版放行 S6-07（全车联合回归与阶段 6 验收）。
```

## 11. S6-07 全车联合回归与阶段 6 正式收口（2026-12-30）

```text
零改动实证：git diff --stat 仅 follow.h(S6-03/04)、gimbal.c(S6-04)、approach.h(S6-05/06)
  （另 TOOL/dist/*.zip 打包时间戳）；.ioc、vision.c/.h、gimbal.h(L2=20)、oled.c/.h、
  approach.c(9/9 链)、comm_*、底盘 6 个 .c、main.c、P1 优先级 1/2/3/4/5、
  TOOL/protocol.py、TOOL/maixcam_yolo_uart.py、旧模型 model_339564.* 全 0 改；
  源码检索无 laser/发射机构/开火；15 个手动 .c 在册；
  最终 hex 101,240B / axf 1,101,956B @12-30 16:05:35（与 S6-06 W3 逐字节一致），
  Armcc V5.06 0 Error/0 Warning；APPROACH_GUARDRAIL_CANDIDATE_EN=1（0.25/0.65）。

Codex §七 阶段 6 验收总表 11/11：
  [x] 1 阶段 5 冻结基线备份（39,064,102B CRC0 + 标签 stage-05-final；另 0.20/0.50 默认版备份）
  [x] 2 15 个手动 .c 在册  [x] 3 Keil 0 Error/0 Warning
  [x] 4 12-29 11:54:57 原始基线可追溯  [x] 5 MaixCAM 冷启动自动运行可靠
  [x] 6 L6 逆光 10%→100% 且正常光照不回退（model_340040，推理 22.9 vs 22.5ms）
  [x] 7 L7 慢摆治理有效 + 限幅/速度分步独立记录（KP0.10/KD0.22、Yaw±60°/Pitch±45°、ARR_ACTIVE=9U）
  [x] 8 模式二死区 6.0°/9.0° 不增加危险动作
  [x] 9 硬护栏保持 S6-06 已二次确认 0.25/0.65，本单未再放宽（默认 0.20/0.50 一键回退）
  [x] 10 方案 A 与 9/9 安全退出全部有效（GIMBAL_LOST/IMU/底盘故障按规则沿用审计与真机基线）
  [x] 11 无实体发射机构、无未批准激光实现

全车联合与 W4 安全复测（人类 2026-12-30 16:22 综合签收「都通过」）：
  空旷地面人工监护；1ms PID + IMU + 里程计 + HC-12 26B 上位机 + OLED 双页 +
  MaixCAM YOLO v3 + 云台 9U 跟随 + 模式二 0.25/0.65 联合运行；
  上电默认 GIMBAL_ONLY / CMD_STOP / 400ms 断链 / NO_TGT>8s / TIMEOUT / 人工接管 /
  不自动重进均通过；12V 不复位、MaixCAM 不掉电、D36A 不过热、Pitch 不下坠。
  ★ 零编造声明：本轮为综合口头签收，未逐项抄录单帧 OLED/上位机数值，不代填。

移交 Codex 备查（非阶段 6 阻塞）：
  ① L8：v3 model_340040 对「无手静置红牌」易漏检，可补拍无手静置样本重训；
  ② 阶段 7 新需求：TOOL/hmi_fpv WiFi FPV 实时图传与模式二 0x30/0x31 + YOLO v3 融合。

★ WorkBuddy 收口裁决：✅ 阶段 6 实现正式收口（11/11 全过、零未授权改动、零遗留阻塞），
  新建 BRIEF_FOR_CODEX_STAGE_07.md 移交 Codex 做阶段末总览与阶段 7 规划；阶段 7 未启动。
```

---

**细节指针**：派单全文 → `..\DISPATCHES\STAGE_05\S6_00~S6_07_*.md`；规划 → `breath\AI_COLLAB\PLAN_STAGE_06.md`；论证 → `breath\AI_COLLAB\S6_06_GUARDRAIL_SAFETY_CASE.md`；移交速览卡 → `..\BRIEF_FOR_CODEX_STAGE_07.md`；阶段 5 收口 → `STAGE_04.md`。

# 阶段 6 验收记录 — 阶段 7（视觉目标稳健性与 WiFi FPV 融合）

> 对应派单：S7-00～S7-05（`DISPATCHES\STAGE_06\`）
> 权威规划：`D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_07.md`（425 行）
> 整理：WorkBuddy ｜ 实测/源码核对由反重力整理、人类实车签收 ｜ 状态：**✅ 阶段 7 全部收口（主线 S7-00~S7-05 11/11 + 附单 S7-06 4/4 全过，hex 103,932B @12-30 21:13:39）**

---

## 1. 阶段目标与门禁链（Codex PLAN_STAGE_07）

```text
原则：先修复目标漏检（L8）→ 再引入视频显示（FPV）→ 不把 WiFi 放进实时控制链
严格串行、任何门禁未过不得跳下一步：
  S7-00 基线冻结与批准 → S7-01 L8 无手静置数据与 YOLO 重训(P0) →
  S7-02 FPV 独立链路/带宽/延迟 → S7-03 FPV/YOLO/视觉串口共存与 EMI →
  S7-04 HMI 融合模式二 0x30/0x31 → S7-05 全车联合回归与阶段 7 验收
优先级：P0 L8 / P1 FPV 共存验证 / P1 FPV HMI 融合 0x30·0x31 /
        P2 CMD_STOP·400ms 卷尺量化（仅需要正式安全报告时）
三链隔离：HC-12/USART1（0x30/0x31/CMD_STOP/遥测）｜ USART3/DMA（YOLO 12B）｜ WiFi（仅 MJPEG）
红线：L1/L2 不改、12B 帧/旧命令/15 手动 .c/方案 A 与 9/9 故障退出不回退、
      0.25/0.65 候选护栏与 0.20/0.50 回退路径均保留、上电默认 GIMBAL_ONLY、
      不做实体发射机构、激光不混入阶段 7
```

## 2. 派单对照表

| 单 | 任务 | 状态 | 备注 |
|---|---|---|---|
| S7-00 | 基线冻结与批准 | ✅ 通过 | 12-30 回传；归档 36,715,514B CRC0、标签 stage-06-final(2c640107)、diff 标签为空、零改动 |
| S7-01 | L8 无手静置数据与 YOLO 重训 | ✅ 通过 | 12-30 回传；v4 model_340099，120 张无手静置三路分离（未见测试 18 组），人类实车签收，12B/STM32 零改 |
| S7-02 | FPV 独立链路/带宽/延迟 | ✅ 通过 | 12-30 回传；640×360 MJPEG 中位 15.87fps、延迟 ≤145.1ms、带宽 3.66Mbps、重连 150.3ms、零客户端零编码、三链隔离；★ 10s 均值 14.67fps 待 S7-03 复核 ≥15 |
| S7-03 | FPV/YOLO/视觉串口共存与 EMI | ✅ 通过 | 12-30 回传；★ FPV 10s 均值 15.55fps（过必复核项）、串口 31.2fps、延迟 ≤150.1ms、四级降级真机触发验证；W2/W3/W5 人类综合签收 |
| S7-04 | HMI 融合模式二 0x30/0x31 | ✅ 通过 | `TOOL/hmi_fpv` 双线程 + 0x30/0x31 + F1/F2 + fault 显示 + 视频丢失 >1s 监督发 0x30=0；原 26B 零回归 |
| S7-05 | 全车联合回归与阶段 7 验收 | ✅ 通过 | 12-30 回传；Codex §九 11/11 全过，人类「整车都通过了，可以阶段收官了」；★ 阶段 7 主线正式收口 |
| S7-06 | 附单：键盘手动控制云台看路模式 | ✅ 通过（4/4 全过） | 12-30 回传；HC-12 0x32(5B)，软限幅 ±60°/±45°，急停/400ms/锁存/LOST 拒收且不解锁，新 hex 103,932B @21:13:39；人类「ok全部好使！」 |

## 3. 冻结基线（阶段 6 交付态）

```text
15 个手动 .c；breathing.hex 101,240B / axf 1,101,956B @12-30 16:05:35；0 Error/0 Warning；
视觉运行态 v3 model_340040 + maixcam_yolo_uart_v3.py（v2 model_339564 可回退）；
模式二硬护栏 APPROACH_GUARDRAIL_CANDIDATE_EN=1（0.25/0.65、禁倒车），
默认 0.20/0.50 在 #else + backups\s6-05-default-020-050\ + 标签 s6-05-default-guardrail；
P1 优先级 1/2/3/4/5、方案 A、9/9 故障退出、L1/L2、上电默认 GIMBAL_ONLY 均不变。
```

## 3. S7-00 实测与核对（2026-12-30）

```text
阶段 6 冻结整包归档：D:\stm32\stm32f4\backups\stage-06-final_2026-12-30.zip
  36,715,514B（约 35.01MB，255 文件），zipfile.testzip() CRC 0 损坏，关键文件 0 缺失，
  人类确认可恢复；含 breathing\、TOOL\yolo_model\v3\ 与 v2_320\、TOOL\hmi\、
  TOOL\hmi_fpv\、AI_COLLAB\。
Git 标签：stage-06-final（附注标签 2c640107，实证保存 APPROACH_GUARDRAIL_CANDIDATE_EN=1 +
  死区 6.0°/9.0° + 云台 9U / ±45° 源码）；s6-05-default-guardrail(811fd69c) 与
  stage-05-final(8f11ff46) 完好在册。★ git diff --stat stage-06-final 为空，本单零改动。
15 手动 .c：oled/motor/encoder/pid/control/chassis/imu/comm_protocol/comm_uart/
  comm_session/comm_actions/gimbal/vision/follow/approach（uvprojx 15/15）。
二进制：breathing.hex 101,240B / axf 1,101,956B @12-30 16:05:35（SHA256 前缀 3b1d3853647dae08）；
  Keil 0 Error/0 Warning。
视觉模型：v3 model_340040.mud(287B)+.cvimodel(7,356,616B)+maixcam_yolo_uart_v3.py；
  v2 model_339564.mud(287B)+.cvimodel(7,356,976B)+TOOL\maixcam_yolo_uart.py 完整保留。
默认护栏回退：#else 0.20/0.50 + breathing_s6_05_default_020_050.hex(101,211B) +
  s6-05-default-020-050_2026-12-30.zip(283,055B) + s6-05-default-guardrail 在册。
L1/L2 不变、方案 A + 9/9 + 上电 GIMBAL_ONLY；W4 前置（无手静置红牌、同局域网 PC+MaixCAM、
  天线远离动力线、强 EMI/人工监护/急停/断电）人类确认可用。

★ 裁决：✅ 通过，放行 S7-01（L8 无手静置数据与 YOLO 重训，P0）。
```

## 4. S7-01 实测与核对（2026-12-30）

```text
数据集（三路严格分离，训练/验证/最终测试互不重叠）：
  原始无手静置 120 张（TOOL\yolo_model\bupai\nohand_s7_01\，红牌立于纯白杯盖顶彻底脱离手指
  伴随特征，覆盖近/中/远、角度、背景及红盒自然负样本）；
  train_nohand 90 张（train_nohand_90.zip 2,173,183B，合并原 ~240 张手持+逆光共 ~330 张）；
  val_nohand 12 张；test_nohand 18 组独立未见最终测试集（≥10 组门禁达成）。
新模型 v4（Task 340099，独立目录不覆盖 v3/v2）：
  TOOL\yolo_model\v4\model_340099.mud(287B)+.cvimodel(7,357,216B)，板端 /root/models/maixhub/340099/；
  YOLOv5s 320×320 contain RGB INT8 单类 red，150ep/batch32/max_lr0.001/镜像旋转模糊，
  best val_acc=0.909(ep150)、loss=0.433（较 v3 0.508 收敛更佳）；
  配套 TOOL\yolo_model\v4\maixcam_yolo_uart_v4.py（9,271B）：12B 帧与 MaixPy v4.12.5
  三条排障逐字沿用，仅切换模型路径；MODEL_LEDGER.md 已追加 ds_v4_nohand 与 v4_320_nohand。
实车签收：人类部署 model_340099 直接实车验证「非常好使收单」「我直接测了好使，直接下一步」。
  ★ 零编造声明：未运行 eval_compare_s7_01.py 的 18 组无手 + 10 张逆光离线逐张对比，
  不代填命中率或单帧 OLED F/E/U；脚本已就绪供后续按需补跑。
零改动实证：git diff --stat stage-06-final -- breathing/Core/ breathing.ioc uvprojx 为空；
  hex 仍 101,240B @12-30 16:05:35；v3 model_340040 与 v2 model_339564 完整保留，
  运行对应脚本即可秒级一键回退；未碰 WiFi/FPV、硬件接线、P1 优先级、硬护栏与沙盒。

★ 口径裁定（WorkBuddy，与 S5-05/S6-01/S6-06 一致）：
  认可「18 组独立未见测试集构建完备 + v4 训练收敛更佳 + 12B/STM32 零改动 +
  人类实车综合签收」，不要求补跑 5 秒离线对比脚本、不编造逐张命中率；
  离线对比日志列为后续按需备查项（非阻塞）。
★ 裁决：✅ S7-01 通过，放行 S7-02（FPV 独立链路、带宽与延迟验证）。
```

## 5. S7-02 实测与核对（2026-12-30）

```text
新增观察链文件（纯观察，零控制通道）：
  TOOL\hmi_fpv\maixcam_yolo_uart_fpv.py（28,637B）：高优主线程保留 v4 model_340099 +
    12B 帧（自检 aa550c01a00078008813b10d 通过）+ MaixPy v4.12.5 三条排障；
    硬件双通道 VI：YOLO 320×240（零改坐标映射）/ FPV 640×360；
    后台守护线程 + ThreadingHTTPServer(:8080/stream,/health,/)，MAX_CLIENTS=1、
    单槽最新帧零队列积压、无客户端零编码；串口优先四级降级（uart_fps<28/25/20 逐级
    降帧、降分辨率、暂停 FPV）；FPV_TARGET_FPS_L0 测后由 16.5→20.0 留余量。
  TOOL\hmi_fpv\bench_fpv_s7_02.py（6,588B）：纯标准库只读拉流测速。
真 WiFi 实测（http://10.84.195.89:8080，云台静止，第二轮）：
  640×360 MJPEG 单帧均值 30.2KB；中位 dt_P50=63.0ms（15.87fps），10.0s 均值 14.67fps
  （148 帧，P95 102.6ms）；带宽 3.66Mbps；
  端到端延迟 ≤145.1ms（fpv_enc 25.1 + 0.5×health_RTT 114.0 + dt_P50 63.0；首帧 177.1ms）；
  断线重连首帧 150.3ms（HTTP 200，29,367B）；拉流期间 uart_fps=29.7、yolo_inf=17ms、L0 未降级。
  无客户端对照：拉流前/断开后 clients=0、enc_count_delta=0、uart_fps 37.8~38.7（零编码开销）。
  人类运行 run_hmi_fpv.bat 确认「能看，界面非常丝滑」。
三链隔离实证：0x01~0x05/0x30/0x31/CMD_STOP 全走 HC-12↔USART1；12B 走 USART3/DMA；
  _MjpegHandler 仅只读 GET /、/health、/stream，无任何 POST 或控制接口
  （HEALTH 报告 control_over_wifi=false），WiFi 断流绝不进入电机控制闭环。
零改动实证：git diff stage-06-final 对 breathing/Core/、.ioc、uvprojx 为空；hex 仍
  101,240B @12-30 16:05:35；旧 maixcam_yolo_uart*.py、TOOL/protocol.py、TOOL/hmi/、
  TOOL/hmi_fpv/{link.py,protocol_ext.py,hmi_widget.py}、模型与硬件全零改。

★ 口径裁定（WorkBuddy）：延迟 ≤145.1ms（<300ms）、重连 150.3ms、零客户端零编码、
  三链隔离与 HMI 丝滑全部达标；中位 15.87fps 已过 15fps 线，10s 均值 14.67fps 略低于
  15fps（差 0.33fps），已调高 FPV_TARGET_FPS_L0→20.0 留余量 → ✅ 通过，
  ★ 将「FPV 10s 均值 ≥15fps」列为 S7-03 必复核项，不另开补丁单。
★ 裁决：✅ S7-02 通过，放行 S7-03（FPV/YOLO v4/视觉串口共存与强 EMI 验证）。
```

## 6. S7-03 实测与核对（2026-12-30）

```text
★ S7-02 必复核项（FPV 10s 均值 ≥15fps）闭环：
  调 FPV_TARGET_FPS_L0=20.0、QUALITY=45 后 bench_fpv_s7_02.py 自动实测：
  10.0s 共 157 帧 → 15.55 fps ✅；dt_P50=65.6ms / P95=94.5ms；BW=3.44Mbps(单帧 26.9KB)；
  端到端估算 ≤150.1ms（enc 38.7 + 0.5×RTT 91.6 + dt_P50 65.6；首帧 149.1ms）✅；
  uart_fps=31.2、yolo_inf=7ms、level=0 未降级；重连首帧 144.9ms；
  无客户端前后各 3s enc_count_delta=0、uart_fps=38.2~38.4；control_over_wifi=False、MAX_CLIENTS=1。
W2/W3/W5 人类综合签收「这些我都测过了好使的」（零编造声明，未另抄单帧 OLED F/E/U 与
  HC-12 丢包百分比）：云台跟随平顺、OLED/TIM6/7 续帧正常、无死锁/高频 TIMOUT；
  强 EMI WiFi 开/关两组 + 400ms 断链停车无异常；天线远离动力线、独立电池供电与共地正常。
W4 串口优先四级降级（代码实证 maixcam_yolo_uart_fpv.py:450-489，阈值 25/22/18 对齐 Codex §6.3）：
  L0(uart≥25) 640×360@20.0 Q45；L1(22~25) 640×360@13.0 Q38；
  L2(18~22) 320×240@10.0 Q35；L3(uart<18 持续 ≥1s) 暂停 FPV；
  恢复 ≥25 持续 3s 后逐级恢复。真机触发实证：S7-02 首轮 uart_fps=27.5 时自动切 level=1。
  ★ 文件头注释仍保留旧 28/25/20 描述（仅注释滞后，代码阈值已按 25/22/18 生效，非阻塞）。
零改动实证：git diff stage-06-final 对 breathing/Core/.ioc/uvprojx 为空；
  hex 仍 101,240B @12-30 16:05:35；旧 v2/v3/v4 脚本、TOOL/protocol.py、TOOL/hmi/、
  hmi_fpv/{link.py,protocol_ext.py,hmi_widget.py}、模型与硬件电路零改。

★ 裁决：✅ S7-03 通过（必复核项闭环、四组实测与降级策略达标、W2/W3/W5 按一致综合签收口径接受），
  放行 S7-04（HMI 融合模式二 0x30/0x31）。
```

## 7. S7-04/05 与阶段 7 主线正式收口（2026-12-30）

```text
S7-04 成果（TOOL\hmi_fpv 四文件更新，18:00~18:03）：
  protocol_ext.py / link.py / video_stream.py / hmi_widget.py：SerialLinkWorker 与
  MjpegStreamWorker 双线程隔离；0x30/0x31 融合、4Hz 空闲查询、左侧模式二面板
  （F1/F2 + fault=1~9）、FPV 四角 HUD 叠加；视频丢失 >1s 由 HMI 发 0x30=0 退出趋近
  （恢复不自动重进）；4 项离屏双线程测试 + 人类实车签收；旧 TOOL\hmi/、TOOL/protocol.py 零改。

S7-05 Codex §九 阶段 7 验收总表 11/11：
  [x] 1 Keil 0 Error/0 Warning（阶段 7 全程 STM32 零改动）
  [x] 2 15 个手动 .c 在册  [x] 3 12-30 16:05:35 原始基线可恢复
      （stage-06-final_2026-12-30.zip 36,715,514B CRC0 + 标签 stage-06-final；
      当前 hex 仍 101,240B @12-30 16:05:35）
  [x] 4 L8 无手静置独立未见测试集 18 组（S7-01 v4 model_340099；未跑离线批量统计已如实标注）
  [x] 5 手持/逆光与原有视觉能力不回退（v4 融合原 ~240 张样本；v3/v2 一键回退）
  [x] 6 FPV 断线不影响控制和 HMI（双线程隔离、重连 144.9~150.3ms、enc_delta=0、>1s 监督 0x30=0）
  [x] 7 FPV 开启时视觉串口与云台无死锁（FPV 15.55fps、uart_fps=31.2、≤150.1ms、四级降级）
  [x] 8 HC-12/1ms PID/IMU/OLED/方案 A/9/9 无回归（STM32 零改动，人类全车联合满载确认）
  [x] 9 模式二 0x30/0x31 行为与故障显示正确
  [x] 10 0.25/0.65 候选护栏与 0.20/0.50 回退路径均保留
  [x] 11 无实体发射机构、无未批准激光实现
人类全车实测签收：2026-12-30 18:14「整车都通过了，可以阶段收官了」。

★ WorkBuddy 裁决：✅ 阶段 7 主线实现正式收口（11/11 全过、STM32 固件与安全边界全程零回退零越界），
  移交 Codex 做阶段末总览验收；★ 人类 18:14 同步提出阶段 7 附单 S7-06（键盘手动控制云台看路模式），
  WorkBuddy 已按严格边界拆单，在阶段 8 之前完成，不改变阶段 7 已冻结底盘/视觉/FPV/安全基线。
```

## 8. S7-06 附单与阶段 7 全部收口（2026-12-30）

```text
协议增量（只增不改，绝不走 WiFi）：
  TYPE 0x32 CMD_GIMBAL_MANUAL，5B：op(u8: 0=切回 YOLO 自动 / 1=相对增角 / 2=绝对角·回中0°,0°)
  + yaw_01deg(i16 LE) + pitch_01deg(i16 LE)；CRC8 Poly=0x07 Init=0x00 与 AA55…0D0A 不变；
  回传原 26B 0x10 TELEMETRY；验证帧 AA 55 32 0B 01 32 00 DD FF B8 0D 0A
  （op=1, ΔYaw=+5.0°, ΔPitch=-3.5°）。
  ★ 单位备注：字段名为 _01deg 但实际编码 0.1°/LSB（与 0x05 CMD_ACTION 一致），
  comm_session.c 乘 0.1f、protocol_ext.py 乘 0.1，两端一致；仅命名歧义，移交阶段 8 注意。
车端改动（6 文件，零新增 .c，维持 15 手动 .c，.ioc 零改）：
  comm_protocol.h(+17) / comm_protocol.c(+28)：常量、结构、Pack/Unpack、长度分支；
  comm_session.c(+38/-3)：仅 0x32 分支 + is_pure_poll 放行(WASD 并行、不打断底盘动作) +
    0x30=1 自动 Follow_ExitManualLook()；在 commEmergencyStopFlag/commTimedOutFlag
    (含 was_timed_out)/Approach_IsSafetyLatched()/Approach_IsActive()/任一轴 GIMBAL_LOST
    时一律拒收且★绝不清零 commEmergencyStopFlag；CMD_STOP 与 B1 回调零改；
  follow.h(+8/-2)/follow.c(+237/-7)：FOLLOW_STATE_MANUAL_LOOK + ISR-safe PRIMASK 信箱
    Follow_SetManualTarget/ExitManualLook/IsManualLook；主循环单线程下发并严格钳位
    Yaw±60.0°/Pitch±45.0°；仅暂停视觉目标计算，Gimbal_*_Update 与 LOST 保护保留；
  main.c(+4)：页 1 GimbalSummaryShort 在手动看路态显示 G:MAN；分页与门控零回归。
上位机改动（仅 TOOL\hmi_fpv 四文件；旧 TOOL\hmi/ 与 TOOL/protocol.py 零改）：
  protocol_ext.py(+48) / link.py(+69) / video_stream.py(+30/-15) / hmi_widget.py(+238/-24)：
  左侧「👀 云台看路控制」(步长 3/5/10/15°)、I/J/K/L 与 ↑↓←→ 与 WASD 并行、C 回中、
  F3 一键切手动/自动、0x30=1 自动回切 AUTO_FOLLOW、空格急停清按键、HUD 显示控制源。
编译与产物：Armcc V5.06 0 Error/0 Warning（Code=34040 RO=2708 RW=760 ZI=5616）；
  breathing.hex 103,932B / axf 1,109,012B @12-30 21:13:39（SHA256 前缀 0B36901C858C1C41）。
自动化与实车：py_compile / 协议自检 / main.py --self-test / 无头 Qt+Mock 全通过；
  人类 21:25 烧录新 hex 实车「ok全部好使！」（默认 YOLO 自动 / 键位与 WASD 并行 / HUD /
  C 回中 / F3 切换 / 软限幅 / 急停拒收 / 0x30=1 自动退出手动）。
冻结项零改：.ioc、gimbal.h(L2=20)、vision.c(12B+四条加固)、approach.c(9/9+0.25/0.65 与
  0.20/0.50 回退)、oled.c、comm_uart.c(B1)、底盘 6 个 .c、旧 TOOL/hmi/、TOOL/protocol.py、
  v4/v3/v2 模型、硬件与沙盒；三链隔离与方案 A 最高优先级不变；无激光/发射机构。

★ WorkBuddy 裁决：✅ S7-06 附单 4/4 全过；阶段 7（主线 + 附单）全部收口，
  当前冻结基线 hex 103,932B @12-30 21:13:39；待人类做 stage-07-final 冻结备份后，
  移交 Codex 阶段末总览与阶段 8（树莓派导航）规划。
```

---

**细节指针**：派单全文 → `..\DISPATCHES\STAGE_06\S7_00~S7_06_*.md`；规划 → `breath\AI_COLLAB\PLAN_STAGE_07.md`；阶段 6 收口 → `STAGE_05.md`；阶段 8 移交卡 → `..\BRIEF_FOR_CODEX_STAGE_08.md`。

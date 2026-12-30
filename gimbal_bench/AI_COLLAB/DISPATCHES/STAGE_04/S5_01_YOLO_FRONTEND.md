# 派单 S5-01 — MaixCAM Pro NPU YOLO 视觉前端（P0）

> 派单：WorkBuddy ｜ 执行：反重力（带用户实现）｜ 批准：人类 2026-12-28 15:58
> 权威规划：`D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_05.md`（§四 S5-01、§九 启动前置条件）
> 状态：**已派发（反重力持锁）**

---

## 1. 分工与边界

```text
人类：确认 MaixCAM Pro 型号/固件/YOLO 模型来源、备份阶段 4 最终基线与 12-28 15:21:45 hex、
      实车运行与验收签收；不写视觉脚本
反重力：带用户写 MaixCAM 侧 YOLO 脚本、现场调参、判断现象；不改 STM32 任何文件
WorkBuddy：出派单、核对回传、收口并派 S5-02（L4 静态补测）
Codex 接 MiMo：阶段末总览与验收
★ 称呼统一「反重力」，不写 Argon / Argon4
```

## 2. 已确定事实（不要推翻）

```text
阶段 4 已正式收口：Closed with Known Limitations（12-28 F05 v2 交付）
冻结基线（14 个手动 .c、hex 12-28 15:21:45）严禁改动：
  - 12B 定长帧：AA 55 0C 01 cx(u16 LE) cy(u16 LE) area(u16 LE) XOR([0..9]) 0D
  - 无目标发 cx=0, cy=0, area=0（area==0 区分 NO_TGT 与 >500ms TIMEOUT）
  - 视觉链路：USART3 PC10/PC11 @115200 + DMA1_Stream1_CH4 Circular + IDLE(优先级4)
    + 四条加固（PC11 上拉 / ONEBIT / 清 CR3.EIE / 清 CR1.PEIE）+ B1 统一错误回调
  - 接线：单向 IO13(MaixCAM TX)→PC11(F407 RX) + GND 双绞，IO12 悬空，独立 5V 供电共地
  - 跟随：follow.c 竖屏 90° 安装（FOLLOW_MOUNT_VERTICAL=1）
    dx = cy - 120（右为正）、dy = cx - 160（上为正），YAW_SIGN=-1 / PITCH_SIGN=+1
  - 安全：Yaw ±90°/1600 步、Pitch ±100°/1800 步、PITCH_ARRIVE_ERR_CNT=20 cnt、
    100 cnt LOST 锁死、EN 常高、方案 A CMD_STOP/400ms 双停联动、P1 优先级 1/2/3/4/5
  - 已知限制 L1（强 EMI 错帧 E 偏高）与 L2（20 cnt 死区）冻结不改
```

## 3. 本单范围（严格按 Codex §四 S5-01）

```text
做：MaixCAM Pro NPU 运行 YOLO 目标检测，替换纯 LAB 色块；
    输出 cx、cy、area 和目标有效状态；
    ★ 保持 12B 串口帧完全不变；★ STM32 vision.c 与通信层零改动。
不做：不派/不做 L4 静态补测（S5-02 的活，本单只保证 YOLO 侧可切换）；
      不改 OLED（S5-03）；不写模式二视觉自主趋近（S5-04）；
      不改任何安全常量、不改 STM32 源码/.ioc/hex、不碰激光/发射机构。
```

## 4. 启动前置（人类动手前逐项确认，Codex §九）

```text
1. 人类明确批准启动阶段 5  ✅ 已满足（2026-12-28 15:58）
2. 备份阶段 4 最终基线与 12-28 15:21:45 hex  ← 人类确认
3. 确认 MaixCAM Pro 型号、固件版本与 YOLO 模型来源（内置/自训练/官方例程）
   ← 人类确认；模型未到位不得上手改代码，先回报
4. 确认 YOLO 输出 cx/cy/area 映射与现有 12B 帧一致 ← W1 核对
5. 空旷测试区域、人工监护、硬件急停 ← S5-04 才开放实车趋近，本单先登记
6. 冻结 L1/L2 与全部安全常量 ✅ 已满足
```

## 5. 工作项

### W1 — 坐标系与字段映射核对（阻塞项，没过不许写发帧代码）

```text
★ 最易踩坑：MaixCAM 竖屏 90° 安装，但 STM32 follow.c 已按现有物理画面坐标系标定：
    dx = cy - 120（右为正）、dy = cx - 160（上为正）
  → YOLO 输出的 cx/cy 必须与现有 maixcam_blob_uart_v5_f04.py 一致，
    即 320×240 物理画面坐标（不要因竖屏旋转交换 x/y、不要旋转坐标、不要归一化到 0~1）。
  → 若 YOLO 框出归一化坐标，须乘回 320/240 并取整；area 用目标框像素面积
    （uint16 钳位 0~65535；0 仅用于无目标），与现有色块面积量级兼容
    （旧脚本 AREA_THRESHOLD=650 / PIXELS_THRESHOLD=450）。
  → 无目标仍发 cx=0, cy=0, area=0；帧间隔 >=2ms（约 30fps 按帧发，IDLE 才能分帧）。
核对方式：同一目标放画面右/左/上/下，对比旧色块脚本与新 YOLO 脚本发出的 cx/cy/area，
          四方向符号与量级一致才算通过。
```

### W2 — 新脚本与模型落地

```text
新建 TOOL\maixcam_yolo_uart.py（与旧脚本并存，★ 严禁修改旧脚本
TOOL\maixcam_blob_uart_v5_f04.py，保留 A/B 对照与一键回滚基线）；
模型文件放 TOOL\ 下并在回传里写明相对路径与来源。
12B 帧打包函数逐字沿用旧脚本 pack_blob_frame()（AA55 0C 01 + struct.pack("<BBBBHHH")
+ XOR + 0x0D），不得增删字段、不得改类型字节 0x01、不得改波特率 115200。
UART1 /dev/ttyS0，IO13(TX)→PC11，IO12 悬空，独立 5V 供电共地。
```

### W3 — 现场调参（不同光照下稳定）

```text
在不同光照/色温/背景（室内顶灯、自然光、阴影）下测同一目标：
  - YOLO 检测稳定，不出现纯 LAB 那种光照一变就漏检
  - cx/cy/area 与画面中目标位置一致（四方向核对 + 面积随距离单调变化）
  - 约 30fps 稳定发帧；无目标发 area=0 → OLED 显示 NO_TGT
  - 停发脚本 >500ms → OLED 显示 TIMOUT，恢复后自动恢复 OK
  - 全程双轴跟随方向正确，不出现 Pitch 持续抬头（L3 验证项，记录现象）
```

## 6. 允许 / 禁止修改

```text
允许写：D:\stm32\stm32f4\breath\TOOL\maixcam_yolo_uart.py（新建）
        D:\stm32\stm32f4\breath\TOOL\ 下的 YOLO 模型文件（新建）
禁止改：TOOL\maixcam_blob_uart_v5_f04.py（旧脚本作回滚基线，零改动）
        breathing\ 全部源码、.ioc、hex（vision.c / follow.c / gimbal.c / main.c / oled.c 等）
        12B 帧协议、波特率、接线、P1 优先级、全部安全常量（含 PITCH_ARRIVE_ERR_CNT=20）
        沙盒 gimbal_bench 任何文件、OLED 页面（S5-03）、模式二（S5-04）、激光/发射机构
```

## 7. 验收门禁（Codex §四 S5-01 原文）

```text
- [ ] 不同光照下检测稳定
- [ ] cx/cy/area 与图像一致（四方向 + 面积量级核对通过）
- [ ] 约 30fps
- [ ] NO_TGT 和 >500ms TIMEOUT 有效
- [ ] STM32 视觉解析、跟随和安全逻辑零回归（vision.c/.h 零改动实证）
- [ ] 12B 帧协议零改动实证；旧色块脚本零改动可回滚
```

★ 本单**不**替代 S5-02 的 L4 四项静态补测（Yaw/Pitch 四方向收敛残差与时间、NO_TGT 专项、
>500ms TIMEOUT 专项、GIMBAL_LOST 专项）。S5-01 门禁全过后立即派 S5-02 补齐并作为第一道实车门禁。

## 8. 回传要求

```text
1. MaixCAM Pro 型号/固件/YOLO 模型来源与路径
2. W1 四方向坐标映射对比（旧色块 vs 新 YOLO 的 cx/cy/area）
3. 改动/新增文件清单 + 旧脚本与 STM32 零改动实证（git status）
4. 不同光照下检测表现、实测帧率、NO_TGT / TIMOUT 实测
5. Pitch 抬头是否复现、L1 错帧 E 观感（只记录，不整改）
6. 明确结论：S5-01 门禁是否全过、是否可派 S5-02
```

## 9. 可复制提示词（整段粘给反重力）

```
你是反重力。这是 RM 哨兵机器人项目【派单 S5-01：MaixCAM Pro NPU YOLO 视觉前端（P0）】。
若你是新对话，先读 D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_05.md（§四 S5-01、§九）
与 D:\stm32\stm32f4\gimbal_bench\gimbal_bench\AI_COLLAB\AI_SYNC.md 建立上下文。
项目全景：主工程 breathing（D:\stm32\stm32f4\breath\breathing）四轮底盘，阶段 4 已正式融合收口
（Closed with Known Limitations，14 个手动 .c、hex 12-28 15:21:45）。人类已于 2026-12-28 15:58
明确批准启动阶段 5。分工：人类确认模型/备份/实车签收；你带我写视觉脚本与现场调参；
WorkBuddy 派单收口；称呼统一「反重力」，不写 Argon。

【★ 本单硬边界】
只做 MaixCAM Pro 侧 NPU YOLO 目标检测，替换纯 LAB 色块。
★ 12B 串口帧完全不变；★ STM32 vision.c 与通信层零改动；不碰任何 STM32 源码/.ioc/hex。
不做 L4 静态补测（S5-02）、不改 OLED（S5-03）、不写模式二（S5-04）、不碰激光/发射机构。

【前置（人类确认，未到位先回报不要上手）】
1. 备份阶段 4 最终基线与 12-28 15:21:45 hex
2. 确认 MaixCAM Pro 型号、固件版本与 YOLO 模型来源（内置/自训练/官方例程）
3. L1（强 EMI 错帧 E 偏高接受现状）与 L2（PITCH_ARRIVE_ERR_CNT=20）冻结不改

【冻结基线（不要推翻）】
12B 帧：AA 55 0C 01 cx(u16 LE) cy(u16 LE) area(u16 LE) XOR([0..9]) 0D；
        无目标发 cx=0, cy=0, area=0（area==0 区分 NO_TGT 与 >500ms TIMEOUT）。
视觉链路：USART3 PC10/PC11 @115200 + DMA1_Stream1_CH4 Circular + IDLE(4) +
        四条加固（PC11 上拉 / ONEBIT / 清 CR3.EIE / 清 CR1.PEIE）+ B1 统一错误回调。
接线：单向 IO13(MaixCAM TX)→PC11(F407 RX) + GND 双绞，IO12 悬空，独立 5V 供电共地。
跟随：follow.c 竖屏 90°（FOLLOW_MOUNT_VERTICAL=1），dx=cy-120、dy=cx-160，
      YAW_SIGN=-1 / PITCH_SIGN=+1；PD 软着陆 KP=0.16/KD=0.08、MAX_STEP_DEG=3.3、
      ±12/18px 滞回、F05 抬头抑制；安全参数与方案 A 急停/400ms 双停联动全冻结。

【W1 阻塞项：坐标与字段映射核对（没过不许写发帧代码）】
★ 最易踩坑：MaixCAM 竖屏 90° 安装，但 STM32 follow.c 已按现有物理画面坐标标定，
  YOLO 输出 cx/cy 必须与旧脚本 maixcam_blob_uart_v5_f04.py 一致（320×240 物理画面坐标，
  不交换 x/y、不旋转、不归一化到 0~1）。若 YOLO 输出归一化坐标须乘回 320/240 取整。
  area 用目标框像素面积（uint16 钳位 0~65535，0 仅用于无目标），与旧色块面积量级兼容
  （旧 AREA_THRESHOLD=650 / PIXELS_THRESHOLD=450）。无目标仍发 cx=0,cy=0,area=0；
  帧间隔 >=2ms（约 30fps 按帧发，IDLE 才能分帧）。
核对：同一目标放画面右/左/上/下，对比旧色块脚本与新 YOLO 的 cx/cy/area，四方向符号与量级一致。

【W2 落地】
新建 TOOL\maixcam_yolo_uart.py（与旧脚本并存），模型文件放 TOOL\ 并回传路径与来源。
12B 帧打包逐字沿用旧脚本 pack_blob_frame()（AA55 0C 01 + struct.pack("<BBBBHHH") +
XOR + 0x0D），不得增删字段、改类型字节 0x01 或波特率 115200。
UART1 /dev/ttyS0，IO13(TX)→PC11，IO12 悬空。

【W3 现场验证】
不同光照/色温/背景（室内顶灯、自然光、阴影）下测同一目标：检测稳定、cx/cy/area 与画面一致、
约 30fps 稳定发帧；遮挡/无目标发 area=0 → OLED NO_TGT；停发 >500ms → TIMOUT 且恢复自动续跟；
双轴跟随方向正确、记录 Pitch 抬头是否复现（只记录不整改）。

【允许改】D:\stm32\stm32f4\breath\TOOL\maixcam_yolo_uart.py（新建）、TOOL\ 下 YOLO 模型文件（新建）
【禁止改】TOOL\maixcam_blob_uart_v5_f04.py（旧脚本作回滚基线，零改动）、breathing\ 全部源码
          /.ioc/hex、12B 帧协议、P1 优先级、全部安全常量、沙盒 gimbal_bench、
          OLED 页面、模式二、激光/发射机构

【验收门禁（Codex S5-01 原文）】
不同光照下检测稳定 / cx/cy/area 与图像一致 / 约 30fps / NO_TGT 和 >500ms TIMEOUT 有效 /
STM32 视觉解析、跟随和安全逻辑零回归（vision.c/.h 零改动实证）/ 12B 帧与旧脚本零改动实证

【回传】MaixCAM Pro 型号固件与模型来源路径、W1 四方向对比（旧 vs 新 cx/cy/area）、
改动清单与 git status 零改动实证、光照表现与帧率、NO_TGT/TIMOUT 实测、
Pitch 抬头是否复现、结论（S5-01 门禁是否全过、是否可派 S5-02）。
```

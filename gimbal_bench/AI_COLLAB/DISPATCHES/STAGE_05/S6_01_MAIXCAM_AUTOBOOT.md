# 派单 S6-01 — MaixCAM 既有自启确认与回归（P0，不新增自启开发）

> 派单：WorkBuddy ｜ 执行：反重力 + 人类实车验证 ｜ 2026-12-30 10:35
> 权威规划：`D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_06.md`（§五 S6-01）
> 前置：**S6-00 门禁全过** ｜ 状态：**门禁待放行**

---

## 1. 范围（严格按 Codex §五 S6-01）

```text
★ 已知事实：MaixCAM 内置电池脱机自启已存在，此前一直为开机自启。
★ 本单不新增自启开发、不改自启实现、不新增脚本功能；只做确认与回归：
  冷启动、串口恢复、模型加载、FPS、手动回退验证。
```

## 2. 保留项（不得改动）

```text
MaixPy v4.12.5 三条排障：rm_default_comm_listener() + pinmap.set_pin_function("A16","UART0_TX")
  + NPU/相机前开 uart.UART（附 termios 115200 8N1 兜底）
开机自动加载当前 red 模型（model_339564.mud/.cvimodel）
自动启动 12B UART 帧输出（AA55 0C 01 cx cy area XOR 0D）
手动启动作为回退；启动失败可诊断；失败时 STM32 因视觉 TIMEOUT 进入安全状态
STM32 全部源码/.ioc/hex（101,346B @11:54:57）零改动；上电默认 GIMBAL_ONLY
```

## 3. 工作项

```text
W1 脱机条件确认：断开 MaixVision IDE、仅内置电池供电，确认不依赖 IDE 在线运行
W2 连续冷启动 10 次：每次记录是否自动加载模型、自动发 12B 帧、STM32 OLED F/E/U、
   是否有持续 TIMOUT；断电重启后串口自动恢复
W3 失败诊断与回退：人为模拟一次启动失败（如暂不拔线/不改脚本，仅记录观测），
   确认 STM32 视觉 TIMEOUT 进入安全锁停；确认手动启动脚本仍可回退恢复
W4 记录 10 次冷启动表（序号/模型加载/FPS/E/U/串口恢复/是否 TIMOUT）
```

## 4. 门禁（Codex §五 S6-01）

```text
- [ ] 连续冷启动 10 次应用全部自动运行
- [ ] 模型加载成功，FPS 约 30（正常光照实车 F≈38~40）
- [ ] 12B 帧格式不变、E/U 稳定、无持续 TIMOUT
- [ ] 断电重启后串口自动恢复
- [ ] STM32 上电默认 GIMBAL_ONLY
- [ ] 不依赖 MaixVision IDE 在线运行；手动启动回退可用
```

## 5. 允许 / 禁止

```text
允许：MaixCAM 断电/上电实车操作与观测记录
禁止：新增自启开发或修改 maixcam_yolo_uart.py / 模型 / STM32 任何源码 / .ioc / 参数
```

## 6. 可复制提示词（整段粘给反重力）

```
你是反重力。这是 RM 哨兵机器人项目【派单 S6-01：MaixCAM 既有自启确认与回归（P0）】。
依据 D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_06.md §五 S6-01；S6-00 基线备份门禁须已通过。
★ 已知事实：MaixCAM 内置电池脱机自启已存在，此前一直为开机自启。
★ 本单不新增自启开发、不改自启实现、不新增脚本功能，只做冷启动/串口恢复/模型加载/
  FPS/手动回退验证。称呼统一「反重力」，不写 Argon。

【保留项（不得改动）】
MaixPy v4.12.5 三条排障：rm_default_comm_listener() + pinmap A16=UART0_TX +
  NPU/相机前开 uart.UART（termios 115200 8N1 兜底）；
开机自动加载当前 red 模型（TOOL\yolo_model\v2_320\model_339564.mud/.cvimodel）；
自动发 12B 帧 AA55 0C 01 cx cy area XOR 0D；手动启动作为回退；
启动失败可诊断且 STM32 因视觉 TIMEOUT 进入安全锁停；
STM32 全部源码/.ioc/hex(101,346B @12-29 11:54:57) 零改动，上电默认 GIMBAL_ONLY。

【工作项】
W1 断开 MaixVision IDE、仅内置电池供电，确认不依赖 IDE 在线运行
W2 连续冷启动 10 次，逐次记录：自动加载模型 / 自动发帧 / OLED F/E/U / 无持续 TIMOUT /
   断电重启后串口自动恢复
W3 启动失败可诊断性验证（观测，不改脚本）：确认视觉 TIMEOUT 时 STM32 安全锁停；
   确认手动启动脚本仍可回退恢复
W4 整理 10 次冷启动实测表

【门禁（Codex §五 S6-01）】
连续冷启动 10 次全部自动运行 / 模型加载成功 FPS≈30(实车正常 F38~40) /
12B 帧不变 E/U 稳定无持续 TIMOUT / 断电重启串口自动恢复 /
STM32 上电默认 GIMBAL_ONLY / 不依赖 MaixVision IDE / 手动回退可用

【允许改】无（仅实车操作与观测记录）
【禁止改】新增自启开发、maixcam_yolo_uart.py、模型、STM32 任何源码/.ioc/参数

【回传】10 次冷启动逐次表、失败诊断与手动回退验证、门禁是否全过、是否可进 S6-02。
```

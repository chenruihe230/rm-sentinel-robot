# gimbal_bench — 云台 + 视觉沙盒工程

> 第二块 STM32F407VET6，独立于主工程 `breathing`。主工程全程零改动。
> 实物：WHEELTEC 步进云台，**只有 D36A 双路驱动 + 步进电机，没有 C12H 主控板** → F407 GPIO 直发 STEP/DIR/EN，不走串口、不走 7B 帧。

## 文档在哪（两类，别混）

**① 协作过程文档（派单/流水/同步/验收）→ 本工程 `AI_COLLAB\`**：

```text
gimbal_bench\AI_COLLAB\
├── README.md               ← 协作文档索引（先读这个）
├── AI_SYNC.md              ← 状态同步板（第一入口）
├── AI_WORKLOG_WORKBUDDY.md ← WorkBuddy 工作流水
├── CHANGELOG.md            ← 改动历史
├── DISPATCHES\STAGE_01\    ← 派单（含可复制提示词）
└── ACCEPTANCE\             ← 验收记录
```

**② 方案权威文档（引脚/视觉/硬件定夺）→ 主工程**：

```text
D:\stm32\stm32f4\breath\AI_COLLAB\
```

查方案去那个目录找下面这些文件。**本目录不复制方案文档**——副本会过期，反而制造混乱。

### 当前有效

| 文件 | 内容 |
|---|---|
| `GIMBAL_PIN_PLAN_V2.md` | ★ 引脚方案权威版：两轴 6 脚、编码器 TIM8+EXTI、视觉串口、融合路径、§10.1 视觉整合 |
| `VISION_MAIXCAM_INTERFACE.md` | ★ MaixCAM Pro 接口：硬件事实、接线、协议、§8 定夺（DMA/色块）、§9 定夺（优先级/零位/钳位/时序/相位） |
| `GIMBAL_HARDWARE_FACTS.md` | 硬件参数部分有效（ magnets 编码器规格、电源范围）；**核心结论部分已作废** |
| `GIMBAL_BENCH_PROJECT_PLAN.md` | 沙盒工程的创建初衷与三阶段路线（部分内容基于旧假设，看 V2 为准） |
| `GIMBAL_BENCH_TEST.md` | 最初的台架熟悉清单（USB-TTL 直连那套，已不适用本实物，留档参考） |

### 已作废（别照着做）

| 文件 | 作废原因 |
|---|---|
| `GIMBAL_PIN_PLAN.md` | 基于旧假设"智能云台 + 7B 串口帧"，与实物不符 |
| `GIMBAL_HANDOFF.md` | 接手包已过期（11-30 的版本） |

## 本目录的文件

```text
README.md          ← 本文件（工程导航）
AI_COLLAB\         ← 协作过程文档（派单/流水/同步/验收，见 §文档在哪）
实测记录.md        ← 沙盒第一手实测数据（A/B 相序、零点、安全角等）
gimbal_bench.ioc   ← CubeMX 配置（用户亲手操作，模型不改）
Core/Src/gimbal.c  ← 云台驱动模块
Core/Src/main.c    ← 主程序，USER CODE 区放业务代码
```

## 当前进度（2026-12-28）

```text
✓ 沙盒阶段 4 核心功能全部闭环（G01~G05 + G03B，双轴闭环 + 视觉跟随 + TIM6/7 异步丝滑驱动）
✓ F01 融合前清点 + Codex 正式规划（breath\AI_COLLAB\PLAN_STAGE_04.md，B1/B2/B3 已拍板）
✓ 正式融合 F02(Step1 双轴) / F03(Step2 视觉+强 EMI) / F04(Step3 跟随+满载，有条件通过)
✓ F05 v2 软件侧轻量收口交付 → 阶段 4 ✅ 带已知限制正式收口（Closed with Known Limitations）
  主工程 breathing 已交付 14 个手动 .c，最新 hex 12-28 15:21:45；当前无派单、无文件锁
→ 已知限制 L1~L4 移交阶段 5；Codex 规划已定稿（breath\AI_COLLAB\PLAN_STAGE_05.md）
→ 阶段 5 ✅ 已批准（12-28 15:58）：S5-01 MaixCAM NPU YOLO ✅核心交付签收（12B 帧与 STM32 零改）
→ S5-02 L4 静态补测 ✅ 通过、S5-02B P_INH 修复 ✅ 通过（四方向全闭环，残余 -9,-11px 进 ±12px 核心死区）
→ S5-03 OLED 双页精简 ✅ 通过（F39 E0 U0、上位机遥测零回归）
→ S5-04 模式二视觉自主趋近 ✅ 通过（两轮实车标定 + 9 项强制双停链实证）
→ S5-05 安全联动与故障注入专项 ✅ 通过（9/9 全路径审计 + 人类综合签收，零代码改动）
→ 阶段 5 ✅ 实现正式收口（S5-01~06 全过，Codex §八 10/10，15 个手动 .c，hex 101,346B @12-29 11:54:57）
→ 阶段 6 ✅ 已批准启动（12-30 10:33），按 PLAN_STAGE_06.md 拆 S6-00~07 严格串行
→ S6-00 基线冻结与备份 ✅ 通过（39MB CRC0 损坏、标签 stage-05-final、工作区干净）
→ S6-01 MaixCAM 既有自启确认回归 ✅ 通过（red_2027 脱机自启 + 阶段 5 基线 + 综合确认，零改动）
→ S6-02 L6 逆光重训 ✅ 通过（独立逆光验证集 10%→100%，v3 model_340040 运行态，v2 可回退）
→ S6-03 L7 中心 Yaw 慢摆治理 ✅ 通过（KP 0.16→0.10 / KD 0.08→0.22，限幅 60° 与 ARR_FOLLOW=11 未动）
→ S6-04 Yaw 限幅/速度分步优化 ✅ 通过（Yaw 维持 ±60°、ARR_ACTIVE=9U/500步/s、Pitch 软限 45°）
→ S6-05 模式二死区优化 ✅ 通过（6.0°/9.0°，Wake>Dead，硬护栏零改）
→ S6-06 硬护栏安全论证 + 候选版 ✅ 通过（人类 15:59 单独批准 + 16:14 二次确认 0.25/0.65；默认 0.20/0.50 一键回退）
→ S6-07 全车联合回归与阶段 6 验收 ✅ 通过（Codex §七 11/11 全过，hex 101,240B @12-30 16:05:35）
★ 阶段 6 ✅ 实现正式收口；阶段 7 ✅ 已批准启动（16:35），拆 S7-00~S7-05 严格串行
→ S7-00 基线冻结与批准 ✅ 通过（归档 36,715,514B CRC0 + 标签 stage-06-final，零改动）
→ S7-01 L8 无手静置重训 ✅ 通过（v4 model_340099，120 张三路分离 / 未见 test 18 组，v3/v2 秒级回退）
→ S7-02 FPV 独立链路 ✅ 通过（中位 15.87fps、延迟 ≤145.1ms、3.66Mbps、三链隔离，均值 14.67fps 待 S7-03 复核）
→ S7-03 共存与强 EMI ✅ 通过（★ FPV 10s 均值 15.55fps、串口 31.2fps、四级降级真机验证）
→ S7-04 HMI 融合模式二 ✅ 通过（双线程 + 视频丢失 >1s 监督发 0x30=0）
→ S7-05 全车联合回归 ✅ 通过（Codex §九 11/11 全过，阶段 7 全程 STM32 零改动）
→ S7-06 附单 ✅ 通过（HC-12 0x32 键盘手动云台看路，急停拒收，hex 103,932B @21:13:39）
★ 阶段 7（主线 11/11 + 附单 4/4）✅ 全部收口；当前无派单、无锁
  待人类 stage-07-final 冻结备份 → Codex 阶段末总览与阶段 8（树莓派导航）规划
  原则：先 L8 后 FPV，WiFi 只传图像不进实时控制链
  速览卡：AI_COLLAB\BRIEF_FOR_CODEX_STAGE_08.md；派单/验收：AI_COLLAB\DISPATCHES\STAGE_06\、ACCEPTANCE\STAGE_06.md
→ 不做实体发射机构；激光指示（1 GPIO）后续可选
```

## 关键事实速查

```text
芯片：STM32F407VET6 / 168MHz（当前 HSI → PLL，将来融合按主工程统一）
驱动：D36A，ATD5984×2，12V 独立供电，必须共地
细分：MS1/2/3 全 OFF = 1/16 = 3200 脉冲/圈 = 0.1125°/脉冲
EN：高电平使能（板上 MOS 反相，与 ATD5984 芯片引脚的低有效相反）
编码器：6 针口（GND/VCC/A/B/Z/PWM），Z/PWM 悬空，A/B 接 F407 定时器
★ 通道对应：Yaw = D36A 第 2 路(ST2/DIR2/EN2)；Pitch = 第 1 路(ST1/DIR1/EN1)
Yaw：PA2/PA3/PA4，360° 无限位，碰停归零不成立 → 人为摆零或加原点开关(PC3)
Pitch：PC0/PC1/PC2，PB0/PB1 EXTI 双边沿软件编码器（★ VCC=3.3V，非 5V 容忍）；
      机械限位实测 228.7°（-114.8°~+113.9°），软件钳位 ±100°，上电目标=中位、EN 不切
视觉：MaixCAM Pro，USART3 PC10(TX)/PC11(RX) @115200，DMA1_Stream1_CH4 Circular + IDLE(优先级3)，
      12B 帧 AA55 0C 01 cx cy area XOR 0D，30fps；
      ★ 四条加固必留：PC11 上拉 + ONEBIT + 清 CR3.EIE + 清 CR1.PEIE（防 EMI 死锁）
```

## 规矩

```text
1. 主工程 breathing 零改动 —— 所有实验在本沙盒
2. CubeMX 由用户亲手操作，模型只出步骤、不改 .ioc
3. 重新 GENERATE CODE 后，重新 Add 手动 .c（gimbal.c 等）
4. 实车结论以用户实测为准，仿真/推算不写成实测
5. 每次改动追加 CHANGELOG（在 AI_COLLAB）
```

---

实测数据填 `实测记录.md`；方案变更改 AI_COLLAB 的权威文档，别在本目录复制副本。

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

## 当前进度（2026-12-23）

```text
✓ CubeMX 最小工程建好，168MHz（期间用户换了新 F407VET6 核心板，全链路验证完好）
✓ GPIO 发 STEP 跑通、3200 脉冲/圈标定（拨码 MS1/2/3 全 OFF = 1/16）
✓ TIM8 编码器（PC6/PC7）+ OLED 显示；16 位有符号读数修正
✓ G01 编码器验证（~4002 计数/圈）✓ G02 Yaw 闭环（偏差 0.1°~0.3°）
✓ G03 Pitch 轴 + EXTI 软件编码器 + 限位钳位（±100°）+ 双轴共存实车通过
✓ G04 视觉 MaixCAM 链路打通 + 色块坐标上屏（30fps，12B 帧，NO_TGT/TIMEOUT）
✓ G05 双轴视觉色块跟随闭环（竖屏 90° 装机，KP=0.22，NO_TGT/TIMEOUT 锁停）
✓ G03B TIM6/TIM7 异步脉冲 + 梯形变速（丝滑度用户确认达标）
★ 沙盒阶段 4 核心功能全部闭环（G01~G05 + G03B）
✓ F01 融合前清点完成（硬件零冲突；阻塞 B1 回调重定义 / B2 OLED 90ms / B3 优先级 / B4 硬件整改）
★ 正式融合未启动：待人类硬件整改+拍板、Codex 定夺 B1~B3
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

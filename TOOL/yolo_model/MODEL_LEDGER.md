# MaixCAM Pro YOLO 模型与数据集版本台账（S6-02 / S7-01）

> 维护：反重力 ｜ 更新日期：2026-12-30 ｜ 目标类别：单类 `red`（红色「2027」镂空牌）
> 冻结协议：12B 二进制帧 `AA 55 0C 01 cx(u16 LE) cy(u16 LE) area(u16 LE) XOR([0..9]) 0D`（STM32 零改动）

---

## 1. 数据集版本清单

| 版本 | 路径 | 样本构成与切分 | 分辨率 | 说明 |
| :--- | :--- | :--- | :---: | :--- |
| `ds_v1_near` | `D:\stm32\stm32f4\breath\imgs` | ~113 张近中景正常光照 | `320×240` | S5-01 初版（`model_339555`） |
| `ds_v2_far` | MaixHub 云端数据集（合并近中远 ~200 张） | 近/中/远正常光照 ~200 张 | `320×240` | S5-01 定型基线（`model_339564`） |
| **`ds_v3_backlight`（S6-02）** | `D:\stm32\stm32f4\breath\TOOL\yolo_dataset_s6_02\` | 原始逆光 50 张（`imgs\backligth\backlight_s6_02`）严格分离：<br>• `train_backlight/`：**40 张**（打包 `train_backlight_40.zip`, `1,005,251 B`）追加合并至 `ds_v2_far` 训练（总计 ~240 张）<br>• `val_backlight/`：**10 张独立逆光验证集**（`bl_005~bl_050`，**未参与训练**） | `320×240` | 覆盖强窗光泛白剪影、侧逆光、近/中/远距离及桌面红瓶盖自然负样本 |
| **`ds_v4_nohand`（S7-01）** | `D:\stm32\stm32f4\breath\TOOL\yolo_dataset_s7_01\` | 原始无手静置 120 张（`TOOL\yolo_model\bupai\nohand_s7_01`）严格三路分离：<br>• `train_nohand/`：**90 张**（打包 `train_nohand_90.zip`, `2,173,183 B`）追加合并至 `ds_v3_backlight` 训练（总计 ~330 张，保留全部手持与逆光样本）<br>• `val_nohand/`：**12 张独立验证集**（未参与训练）<br>• `test_nohand/`：**18 组独立未见最终测试集**（`nh_005, 012, 019, ..., 119.jpg`，未参与训练） | `320×240` | 红牌立于纯白杯盖顶彻底脱离手指伴随特征，覆盖近/中/远、正偏角与自然红盒负样本 |

---

## 2. 模型版本清单

| 版本 | Task ID | 本地路径（零覆盖保留） | 板端路径 | 文件大小 | 训练配置与指标 | 状态 |
| :--- | :---: | :--- | :--- | :--- | :--- | :--- |
| `v1_224` | `339555` | `TOOL\yolo_model\model_339555.{mud,cvimodel}` | `/root/models/maixhub/339555/` | `287 B` / `7,271,088 B` | YOLOv5s `224×224` RGB INT8, 100ep | 历史归档 |
| **`v2_320`（阶段 5 冻结回退基线）** | **`339564`** | `TOOL\yolo_model\v2_320\model_339564.{mud,cvimodel}` | `/root/models/maixhub/339564/` | `287 B` / `7,356,976 B` | YOLOv5s `320×320` contain RGB INT8, 150ep, `val_acc=1.000` | **保留作一键回退（零改动）** |
| **`v3_320_backlight`（阶段 6 冻结回退基线）** | **`340040`** | `TOOL\yolo_model\v3\model_340040.{mud,cvimodel}` | `/root/models/maixhub/340040/` | `287 B` / `7,356,616 B` | YOLOv5s `320×320` contain RGB INT8, 150ep, `best val_acc=0.909 (ep140)` / `loss=0.508` | **保留作一键回退（零改动）** |
| **`v4_320_nohand`（S7-01 新版）** | **`340099`** | `TOOL\yolo_model\v4\model_340099.{mud,cvimodel}` | `/root/models/maixhub/340099/` | `287 B` / `7,357,216 B` | YOLOv5s `320×320` contain RGB INT8, 150ep, `batch=32`, `max_lr=0.001`, 镜像+旋转+模糊, `best val_acc=0.909 (ep150)` / `loss=0.433` | **S7-01 人类实车综合签收（离线对比脚本 `eval_compare_s7_01.py` 已就绪待按需补跑）** |

---

## 3. 独立逆光验证集定量对比（10 张未参与训练图，`conf_th=0.40, iou_th=0.45, dual_buff=False`）

对比脚本：`TOOL\yolo_dataset_s6_02\eval_compare.py`（2026-12-30 MaixCAM Pro 实测）

| 图像 | 旧模型 `model_339564` | 新模型 `model_340040` | 共同命中差值 (`NEW - OLD`) |
| :--- | :--- | :--- | :--- |
| `bl_005.jpg` | MISS (`s=0.00`, 23ms) | **HIT** `cx=263 cy=104 A=1092 s=0.75` (23ms) | — |
| `bl_010.jpg` | MISS (`s=0.00`, 23ms) | **HIT** `cx=249 cy=78 A=1175 s=0.76` (23ms) | — |
| `bl_015.jpg` | MISS (`s=0.00`, 22ms) | **HIT** `cx=240 cy=85 A=1104 s=0.66` (23ms) | — |
| `bl_020.jpg` | MISS (`s=0.00`, 22ms) | **HIT** `cx=244 cy=78 A=3096 s=0.89` (23ms) | — |
| `bl_025.jpg` | MISS (`s=0.00`, 22ms) | **HIT** `cx=263 cy=78 A=4895 s=0.90` (23ms) | — |
| `bl_030.jpg` | MISS (`s=0.00`, 22ms) | **HIT** `cx=251 cy=68 A=4900 s=0.77` (23ms) | — |
| `bl_035.jpg` | MISS (`s=0.00`, 23ms) | **HIT** `cx=275 cy=96 A=4067 s=0.84` (23ms) | — |
| `bl_040.jpg` | MISS (`s=0.00`, 22ms) | **HIT** `cx=229 cy=104 A=1740 s=0.80` (23ms) | — |
| `bl_045.jpg` | MISS (`s=0.00`, 23ms) | **HIT** `cx=243 cy=112 A=1815 s=0.80` (23ms) | — |
| `bl_050.jpg` | **HIT** `cx=233 cy=107 A=777 s=0.50` (22ms) | **HIT** `cx=234 cy=89 A=968 s=0.78` (22ms) | `dcx=+1, dcy=-18, dA=+191, ds=+0.28` |
| **汇总** | **1 / 10 (10%)** ｜ 平均推理 **22.5 ms** | **10 / 10 (100%, +90%)** ｜ 平均推理 **22.9 ms** ｜ 平均置信度 **0.80** | 无系统性坐标/面积偏移，单张推理耗时持平（`+0.4 ms`） |

---

## 4. 一键回退方法

- **模型层回退**：
  - v3（`model_340040.{mud,cvimodel}`）与 v2（`model_339564.{mud,cvimodel}`）完整保留在本地 `TOOL\yolo_model\{v3,v2_320}\` 与板端 `/root/models/maixhub/{340040,339564}/`，未被覆盖。
- **脚本层回退**：
  - v4：`TOOL\yolo_model\v4\maixcam_yolo_uart_v4.py`（指向 `340099`，12B 帧与三条排障逐字一致）；
  - v3：`TOOL\yolo_model\v3\maixcam_yolo_uart_v3.py`（指向 `340040`，零改动）；
  - v2：`TOOL\maixcam_yolo_uart.py`（指向 `339564`，零改动）与板端原开机自启 App `red_2027`；
  - 任何时候只需运行对应版本脚本即可秒级一键回退。

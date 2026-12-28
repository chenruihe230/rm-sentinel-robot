# RM Sentry 四驱底盘「FPV 实时图传 + 车端闭环遥控」可视化上位机 (`TOOL/hmi_fpv`)

本目录在不修改任何现有固件、协议与旧版上位机 (`TOOL/hmi/`) 的前提下，完整继承 **S3-DEMO v3 + 五档 WASD** 全部车端闭环控制与遥测能力，并新增 **MaixCAM Pro WiFi 实时第一视角图传 (FPV)** 与配套的 **30fps 串口优先 + 后台防阻塞 HTTP MJPEG 推流脚本**。

---

## 1. 目录文件清单与双线程安全架构

| 文件 | 作用说明 |
| :--- | :--- |
| `main.py` | 上位机启动入口、CLI 参数解析、协议与双线程全链路自动化自检 (`--self-test`) |
| `hmi_widget.py` | 暗色科技风驾驶舱主界面（支持**驾驶分屏**与 **FPV 大屏专注模式**一键切换） |
| `video_stream.py` | **新增**：`MjpegStreamWorker(QThread)` WiFi MJPEG 独立拉流/自动重连/单槽丢旧帧线程 + `FpvVideoPanel` 旋转镜像/四角 HUD/PNG 截图组件（纯标准库 + `QImage.fromData`，**零 OpenCV 依赖**） |
| `maixcam_blob_uart_stream.py` | **新增**：部署到 MaixCAM Pro 的副本脚本（100% 保持原 30fps 12B 串口色块跟踪协议，后台守护线程提供 `:8080/stream` MJPEG 推流，无客户端时零编码开销） |
| `link.py` | `SerialLinkWorker(QThread)` 半双工 HC-12 串口通信线程 (`9600 8N1` + `400ms` 心跳) 与内置 STM32 闭环仿真器 |
| `protocol_ext.py` | 只读复用上级 `../protocol.py`，扩展 `TYPE 0x05 CMD_ACTION`（含 `0x06` 里程计归零）与原始帧拆解 |
| `actions.py` | 动作进度跟踪器、双击地图演示级指点导航解算 (`~5cm` 量级)、剧本编排引擎与两层打断机制 |
| `plots.py` | X-Y 平面轨迹图（金色车头朝向射线 + 双击导航）、IMU/Odom 双航向曲线、四轮 RPM 实时曲线 |
| `raw_tool.py` | 「🛠 原始帧工具」标签页（手动十六进制组帧、CRC8 实时预览、26B 遥测拆解） |
| `run_hmi_fpv.bat` | Windows 双击一键启动脚本 |
| `requirements.txt` | Python 依赖清单（仅 `PySide6` + `pyqtgraph` + `pyserial`，无需安装 OpenCV） |

> **安全红线保证（双路彻底隔离）**：
> - `SerialLinkWorker`（HC-12 遥控链路）与 `MjpegStreamWorker`（WiFi 图传链路）运行在两个完全独立的 `QThread` 中；
> - WiFi 断线、IP 填错、网络拥塞或摄像头掉电时，**绝不会卡顿 GUI 主界面，也绝不会影响 `WASD` 松手即停和 `Space` 空格键全局急停**。

---

## 2. MaixCAM Pro 联网与推流脚本部署步骤

### 第一步：让 MaixCAM Pro 与电脑连入同一局域网 WiFi
任选以下一种网络环境（推荐手机热点或电脑移动热点，场地适应性最强）：
1. **触屏配网（最直观）**：在 MaixCAM Pro 自带屏幕上退出当前应用 → 打开系统 **`Settings (设置)` -> `Wi-Fi`** → 开启 Wi-Fi 并连接与 PC 相同的路由器或热点。
2. **MaixVision 配网**：USB Type-C 连接电脑 → 打开 **MaixVision** → 左下角连接设备 → 在设备设置中配置 Wi-Fi SSID 与密码。

### 第二步：如何查看 MaixCAM Pro 的 WiFi IP 地址
你有 **3 种方式** 直接获取 IP：
1. **直接看 MaixCAM 本机屏幕角标（最方便）**：运行 `maixcam_blob_uart_stream.py` 后，屏幕前 5 秒会用绿字醒目显示 `FPV-> http://<IP>:8080/stream`，之后**屏幕左下角常驻显示 `<IP>:8080/stream [客户端数]`**。
2. **看 MaixVision 终端输出**：脚本启动时会在终端打印：
   ```text
   [FPV Stream] PC HMI Stream URL : http://192.168.x.x:8080/stream
   [FPV Stream] Browser Preview   : http://192.168.x.x:8080/
   ```
3. **系统信息查看**：在 MaixCAM 系统 `Settings -> Wi-Fi` 或 `Device Info` 中查看分配到的 IPv4 地址。

### 第三步：运行或固化 `maixcam_blob_uart_stream.py` 到 MaixCAM Pro
- **方式 A（MaixVision 在线调试运行）**：
  1. 用 MaixVision 打开本目录下的 `TOOL\hmi_fpv\maixcam_blob_uart_stream.py`；
  2. 点击左下角连接 MaixCAM Pro，点击运行按钮即可同时开始 `/dev/ttyS0 @ 115200 30fps` 串口发帧与 `:8080/stream` WiFi 推流。
- **方式 B（脱机上车自启 —— 实车推荐）**：
  1. 在 MaixVision 中打开 `maixcam_blob_uart_stream.py`；
  2. 点击右上角 **「打包应用 / 安装到设备」**（可将应用 ID 设为 `fpv_blob_uart`，勾选安装后设为**开机自启**）；
  3. 拔掉 USB 线，小车上电后 MaixCAM Pro 自动连 WiFi、自动向云台 STM32 发送 30fps 12B 色块帧（`AA 55 0C 01 cx cy area XOR 0D`），同时等待上位机随时接入拉流（无上位机连接时**零 JPEG 编码开销**）。
- **浏览器快速验流（可选）**：在电脑浏览器打开 `http://<MaixCAM_IP>:8080/` 可直接查看内置暗色预览页。

---

## 3. 上位机启动与 FPV 驾驶操作指南

### 3.1 启动上位机
- **双击一键启动（已按实机校准：默认 `http://10.34.114.1:8080/stream` + `270°` 竖装正像 + 自动连图传）**：
  双击 **`run_hmi_fpv.bat`**。
- **命令行自定义参数启动**：
  ```bash
  cd D:\stm32\stm32f4\breath\TOOL\hmi_fpv
  # 实车指定串口、WiFi IP 与竖装 270° 旋转：
  python main.py --port COM6 --stream-url 192.168.43.88 --rotate 270 --auto-stream

  # 无硬件离线双仿真体验（内置 STM32 闭环仿真 + Mock 移动红球 FPV 图传）：
  python main.py --mock
  ```

### 3.2 连接车端与 FPV 图传
1. **连接车端遥控**：在顶栏选择 HC-12 对应的端口（如 `COM6`），点击 **「连接车端」**（离线体验可勾选 `仿真车端 (Mock)`）。
2. **连接 USB / WiFi 图传**：
   - **一键自动发现（推荐）**：直接点击右侧 FPV 控制栏的 **`🔍 搜设备`**，后台将在 `<1s` 内自动扫描本机 USB 网卡（如 `10.34.114.1` / `10.34.113.1`）与局域网在线的 MaixCAM Pro 并自动接入；
   - **手动输入**：在 `MaixCAM流:` 输入框中**可直接输入裸 IP**（例如 `10.34.114.1` 或 `192.168.43.88`，程序会自动补全为 `http://<IP>:8080/stream`），再点击 **「▶ 连接图传」**（默认勾选 `自动重连`）。
3. **适配云台安装方向与战术 HUD**：
   - **实机已校准默认 `270°`**：已按实车 MaixCAM 竖屏装机实拍画面将默认旋转设为 **`270° (竖装逆时针)`**（水平/垂直镜像均为关），如需微调可直接在 `旋转:` 下拉框切换；
   - **HUD 叠加**：勾选 **`HUD叠加`** 后，画面中心显示战术准星，四角半透明实时叠加 **图传 FPS/分辨率**、**HC-12 往返 RTT/频率**、**底盘 X/Y/Yaw 位姿** 以及 **当前 WASD 档位与按键/动作状态**；
   - **视角切换**：点击 **`📺 驾驶分屏(FPV+曲线)`** 可同屏查看 FPV 画面与右侧 X-Y 轨迹地图/曲线；点击 **`🖥 FPV大屏专注`**（或顶栏同名按钮）可将右侧全幅放大为大屏第一视角驾驶舱；
   - **一键截图**：点击 **`📷 截图PNG`** 即可无弹窗不抢焦点地将当前画面（含旋转与 HUD）保存至 `TOOL\hmi_fpv\snapshots\` 目录。

### 3.3 边看画面边控车快捷方式
- **`WASD` 五档赛车**：勾选左侧 `开启 WASD 键盘驾驶`，按数字键 **`1~5`** 切换五档速度（`0.15 / 0.30 / 0.60 / 0.75 / 0.85 m/s`），按住 `W/A/S/D` 八向差速行驶，**松手自动发送零速刹停**（若刚改完 IP 输入框，鼠标点一下 FPV 画面即可恢复键盘驾驶焦点）。
- **参数化闭环动作 & 剧本 & 双击导航**：完整保留 `0x01` 梯形直行、`0x02` 定点转向、`0x03` 动作停车、`0x04` 掉头 180°、`0x06` 里程计归零、三大预设剧本以及双击 X-Y 轨迹图「演示级指点导航 (`~5cm`)」。
- **全局最高优先级急停**：任何时刻按下键盘 **`Space`（空格键）** 或点击顶栏红色 **`🛑 紧急停车 E-STOP (Space)`**，立即清空所有队列并向车端下发 `CMD_STOP`。

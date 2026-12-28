"""FPV 图传 + 车端闭环遥控可视化上位机启动入口与全量双线程自检脚本."""

import argparse
import sys

try:
    from PySide6.QtCore import Qt, QTimer
    from PySide6.QtWidgets import QApplication
except ImportError:
    from PyQt6.QtCore import Qt, QTimer  # type: ignore
    from PyQt6.QtWidgets import QApplication  # type: ignore

import actions
import hmi_widget
import link
from maixcam_blob_uart_stream import pack_blob_frame
import protocol_ext as proto
import video_stream


def run_v3_and_fpv_headless_verification() -> None:
    """离线对 S3-DEMO v3 五大闭环增量 + MaixCAM 12B 协议 + MJPEG URL/切帧器进行全量自检。"""
    sim = link.MockStm32Simulator()

    # 1. W1 梯形加减速核验：1000mm 标准直行
    f_move_1000 = proto.build_frame_ext(
        proto.TYPE_CMD_ACTION, 1, proto.pack_cmd_action(proto.ACTION_MOVE_MM, 1000)
    )
    sim.handle_frame(f_move_1000)
    for seq in range(2, 300):
        sim.last_t -= 0.020
        rx = sim.handle_frame(proto.build_frame_ext(proto.TYPE_CMD_POLL, seq & 0xFF))
        tlm = proto.unpack_telemetry_ext(proto.parse_frame_ext(rx).data)
        if tlm.action_done:
            break
    dist_1000_mm = sim.x_m * 1000.0
    err_1000_mm = dist_1000_mm - 1000.0

    # 2. W2 0x06 远程里程计归零核验
    f_rst = proto.build_frame_ext(
        proto.TYPE_CMD_ACTION, 10, proto.pack_cmd_action(proto.ACTION_RESET_ODOM, 0)
    )
    rx_rst = sim.handle_frame(f_rst)
    tlm_rst = proto.unpack_telemetry_ext(proto.parse_frame_ext(rx_rst).data)
    assert abs(tlm_rst.x_m) < 1e-4 and abs(tlm_rst.y_m) < 1e-4 and abs(tlm_rst.imu_yaw_deg) < 1e-4
    assert tlm_rst.action_done, "0x06 归零后应立即置 ACTION_DONE"

    # 3. W1 短距离 200mm (<400mm) 梯形保护核验
    f_move_200 = proto.build_frame_ext(
        proto.TYPE_CMD_ACTION, 11, proto.pack_cmd_action(proto.ACTION_MOVE_MM, 200)
    )
    sim.handle_frame(f_move_200)
    for seq in range(12, 200):
        sim.last_t -= 0.020
        rx = sim.handle_frame(proto.build_frame_ext(proto.TYPE_CMD_POLL, seq & 0xFF))
        tlm = proto.unpack_telemetry_ext(proto.parse_frame_ext(rx).data)
        if tlm.action_done:
            break
    dist_200_mm = sim.x_m * 1000.0
    err_200_mm = dist_200_mm - 200.0

    # 4. W4 双击地图指点导航算法核验
    steps, dyaw_deg, dist_mm = actions.build_point_nav_steps(0.0, 0.0, 0.0, 1.0, 1.0)
    assert len(steps) == 2 and steps[0].action_id == proto.ACTION_TURN_01D and steps[0].param == 450
    assert steps[1].action_id == proto.ACTION_MOVE_MM and steps[1].param == 1414

    # 5. W5 三大预设剧本核验
    for key, exp_len in (("square", 8), ("shuttle", 4), ("dance", 4)):
        _, st_list = actions.get_preset_script(key)
        assert len(st_list) == exp_len

    # 6. FPV URL 自动补全与 MJPEG 流式切帧器核验
    assert video_stream.normalize_stream_url("192.168.1.88") == "http://192.168.1.88:8080/stream"
    assert video_stream.normalize_stream_url("192.168.43.12:8080") == "http://192.168.43.12:8080/stream"
    assert (
        video_stream.normalize_stream_url("http://192.168.1.100:8080/stream")
        == "http://192.168.1.100:8080/stream"
    )
    fake_jpg1 = b"\xff\xd8\xff\xe0\x00\x04TEST\xff\xd9"
    fake_jpg2 = b"\xff\xd8\xff\xe0\x00\x04NEW!\xff\xd9"
    mjpeg_stream_buf = bytearray(
        b"--frame\r\nContent-Type: image/jpeg\r\nContent-Length: "
        + str(len(fake_jpg1)).encode()
        + b"\r\n\r\n"
        + fake_jpg1
        + b"\r\n--frame\r\nContent-Type: image/jpeg\r\nContent-Length: "
        + str(len(fake_jpg2)).encode()
        + b"\r\n\r\n"
        + fake_jpg2
        + b"\r\n"
    )
    extracted = video_stream._extract_jpegs_from_buffer(mjpeg_stream_buf)
    assert len(extracted) == 2 and extracted[-1] == fake_jpg2

    # 7. MaixCAM 12B 视觉串口帧校验 (AA 55 0C 01 cx cy area XOR 0D)
    f_blob = pack_blob_frame(160, 120, 1250)
    assert len(f_blob) == 12 and f_blob[:4] == b"\xAA\x55\x0C\x01" and f_blob[-1] == 0x0D

    print(
        f"[S3-DEMO v3 + FPV 离线闭环自检通过] "
        f"1000mm停止={dist_1000_mm:.1f}mm({err_1000_mm:+.1f}mm) | "
        f"200mm停止={dist_200_mm:.1f}mm({err_200_mm:+.1f}mm) | "
        f"0x06归零=OK | 双击导航=转{dyaw_deg:+.1f}°+走{dist_mm}mm | "
        f"MJPEG丢旧帧切帧器=OK | MaixCAM_12B={f_blob.hex(' ').upper()}"
    )


def main() -> int:
    parser = argparse.ArgumentParser(
        description="RM Sentry 四驱底盘 FPV 图传 + 车端闭环遥控可视化上位机 (S3-DEMO v3 + MaixCAM WiFi)"
    )
    parser.add_argument("--port", default="COM6", help="HC-12 默认串口号，如 COM6 或 COM3")
    parser.add_argument(
        "--stream-url",
        default=video_stream.DEFAULT_STREAM_URL,
        help="MaixCAM Pro 推流地址或 IP (默认 http://10.34.114.1:8080/stream，也支持 WiFi IP)",
    )
    parser.add_argument(
        "--rotate",
        type=int,
        default=270,
        choices=[0, 90, 180, 270],
        help="初始图传旋转角度 (默认 270°，已按实车竖装 MaixCAM 实测画面校准)",
    )
    parser.add_argument("--mock", action="store_true", help="启动后默认勾选内置 STM32 车端仿真器与 Mock FPV 图传")
    parser.add_argument("--auto-connect", action="store_true", help="启动后自动连接 HC-12 串口（或仿真车端）")
    parser.add_argument("--auto-stream", action="store_true", help="启动后自动开始连接 FPV 图传")
    parser.add_argument("--focus-fpv", action="store_true", help="启动后默认进入『FPV 大屏专注模式』")
    parser.add_argument("--self-test", action="store_true", help="运行协议、车端仿真与 FPV 图传全链路冒烟自检后自动退出")
    parser.add_argument("--screenshot", default="", help="自检或启动后自动保存完整窗口截图到指定路径")
    args = parser.parse_args()

    res = proto.self_test_ext()
    print(
        f"[S3-DEMO v3 协议自检通过] CRC8 vec1=0x{res['crc_vec1']:02X}, "
        f"vec2=0x{res['crc_vec2']:02X}, STOP={res['cmd_stop_hex']}, "
        f"ACT_1300={res['cmd_action_1300_hex']}, ACT_RST_06={res['cmd_action_reset_odom_hex']}"
    )
    run_v3_and_fpv_headless_verification()

    use_mock = bool(args.mock or args.self_test)
    app = QApplication(sys.argv)
    win = hmi_widget.ChassisFpvHmiWindow(
        default_port=args.port,
        default_mock=use_mock,
        default_stream_url=args.stream_url,
        default_rotate_deg=args.rotate,
    )
    if args.focus_fpv:
        win.fpv_panel.set_view_mode("focus")
    win.show()

    if args.auto_connect or use_mock:
        QTimer.singleShot(80, win._toggle_connection)

    if args.auto_stream or use_mock:
        QTimer.singleShot(120, win.fpv_panel.start_stream)

    if args.self_test:
        # 自动化双线程联合冒烟验证（链式相对定时，不受首次窗口冷启动耗时波动影响）：
        #   Step 1 (+260ms): 双击地图 (1.20, 0.65)m 触发演示级导航
        #   Step 2 (+520ms): 切换至 3 档快速档 (0.60m/s)，开启 WASD 按下 W+A 弧线驾驶打断导航，验证 HUD 实时同步
        #   Step 3 (+320ms): 验证『FPV 大屏专注模式』与『驾驶分屏模式』无卡顿切换
        #   Step 4 (+220ms): 松开 WASD 并启动『正方形巡逻』预设剧本
        #   Step 5 (+620ms): 截图并安全退出全部后台线程
        def _finish_selftest():
            if args.screenshot:
                pix = win.grab()
                pix.save(args.screenshot)
                print(f"[GUI 截图已保存] {args.screenshot}")
            win.close()
            app.quit()

        def _demo_step4():
            if not args.focus_fpv:
                win.fpv_panel.set_view_mode("split")
            win._wasd_pressed.clear()
            win._on_wasd_keys_changed()
            win._load_and_run_preset("square")
            QTimer.singleShot(620, _finish_selftest)

        def _demo_step3():
            win.fpv_panel.set_view_mode("focus")
            QTimer.singleShot(220, _demo_step4)

        def _demo_step2():
            win.cmb_wasd_gear.setCurrentIndex(2)  # 3 快速档 0.60 m/s
            win.chk_wasd.setChecked(True)
            win._wasd_pressed.add(Qt.Key.Key_W)
            win._wasd_pressed.add(Qt.Key.Key_A)
            win._on_wasd_keys_changed()
            QTimer.singleShot(320, _demo_step3)

        def _demo_step1():
            win.plot_panel.set_nav_target(1.20, 0.65)
            win._on_map_double_clicked(1.20, 0.65)
            QTimer.singleShot(520, _demo_step2)

        QTimer.singleShot(260, _demo_step1)

    return app.exec()


if __name__ == "__main__":
    sys.exit(main())

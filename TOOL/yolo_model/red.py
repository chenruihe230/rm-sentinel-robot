from maix import camera, display, image, nn, time, app

MODEL = "/root/models/maixhub/339555/model_339555.mud"
detector = nn.YOLOv5(model=MODEL, dual_buff=True)
cam = camera.Camera(320, 240, detector.input_format())
disp = display.Display()

BLOB_TH = [[18, 85, 42, 127, 22, 85]]
last_print = 0

print("W1 Check Ready! input=", detector.input_width(), "x", detector.input_height(), "labels=", detector.labels)

while not app.need_exit():
    t0 = time.ticks_ms()
    img = cam.read()

    t_y0 = time.ticks_ms()
    objs = detector.detect(img, conf_th=0.45, iou_th=0.45)
    t_yolo = time.ticks_ms() - t_y0

    # 选置信度最高的 YOLO 目标（320x240 物理坐标）
    y_cx, y_cy, y_area, y_sc = 0, 0, 0, 0.0
    best_obj = max(objs, key=lambda o: o.score) if objs else None
    if best_obj is not None:
        y_cx = max(0, min(319, int(best_obj.x + best_obj.w / 2)))
        y_cy = max(0, min(239, int(best_obj.y + best_obj.h / 2)))
        y_area = max(1, min(65535, int(best_obj.w * best_obj.h)))
        y_sc = best_obj.score

    # 同帧跑旧色块对照（不画字前测）
    blobs = img.find_blobs(BLOB_TH, pixels_threshold=450, area_threshold=650, merge=True)
    b_cx, b_cy, b_area = 0, 0, 0
    if blobs:
        b = max(blobs, key=lambda x: x.pixels())
        b_cx, b_cy, b_area = b.cx(), b.cy(), min(65535, b.pixels())
        img.draw_rect(b.x(), b.y(), b.w(), b.h(), color=image.COLOR_BLUE, thickness=2)

    if best_obj is not None:
        img.draw_rect(best_obj.x, best_obj.y, best_obj.w, best_obj.h, color=image.COLOR_GREEN, thickness=2)
        img.draw_cross(y_cx, y_cy, color=image.COLOR_RED, size=6, thickness=2)

    img.draw_cross(160, 120, color=image.COLOR_YELLOW, size=5, thickness=1)
    img.draw_string(4, 4, f"Y:{y_cx},{y_cy} A:{y_area} s:{y_sc:.2f} {t_yolo}ms", color=image.COLOR_GREEN, scale=1.0)
    img.draw_string(4, 20, f"B:{b_cx},{b_cy} A:{b_area}", color=image.COLOR_BLUE, scale=1.0)
    disp.show(img)

    now = time.ticks_ms()
    if now - last_print >= 500:
        last_print = now
        print(f"YOLO(cx={y_cx:3d}, cy={y_cy:3d}, A={y_area:5d}, s={y_sc:.2f}, {t_yolo:2d}ms) | BLOB(cx={b_cx:3d}, cy={b_cy:3d}, A={b_area:5d})")
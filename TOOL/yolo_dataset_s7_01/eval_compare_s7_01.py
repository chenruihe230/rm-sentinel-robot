"""
S7-01 双料离线定量对比脚本（纯只读测试，不发串口、不改任何车端文件）
在 MaixVision 打开本文件点击「运行 ▶」即可一次性输出：
  1. 18 组未见无手静置图：旧 v3 (model_340040) vs 新 v4 (model_340099) 检出率、置信度、耗时与坐标偏移
  2. 10 张独立强背光图（S6-02 回归）：旧 v3 (model_340040) vs 新 v4 (model_340099) 检出率不回退验证
"""

import os
from maix import image, nn, time

V3_CANDIDATES = [
    "/root/models/maixhub/340040/model_340040.mud",
    "/maixapp/apps/detector_340040/model_340040.mud",
]
V4_CANDIDATES = [
    "/root/models/maixhub/340099/model_340099.mud",
    "/maixapp/apps/detector_340099/model_340099.mud",
    "/root/models/model_340099.mud",
]

NOHAND_DIR = "/root/nohand_s7_01"
NOHAND_TEST_NAMES = [
    "nh_005.jpg", "nh_012.jpg", "nh_019.jpg",
    "nh_025.jpg", "nh_032.jpg", "nh_039.jpg",
    "nh_045.jpg", "nh_052.jpg", "nh_059.jpg",
    "nh_065.jpg", "nh_072.jpg", "nh_079.jpg",
    "nh_085.jpg", "nh_092.jpg", "nh_099.jpg",
    "nh_105.jpg", "nh_112.jpg", "nh_119.jpg",
]

BACKLIGHT_DIR = "/root/backlight_s6_02"
BACKLIGHT_NAMES = [f"bl_{i:03d}.jpg" for i in range(5, 55, 5)]

CONF_TH = 0.40  # 与实车脚本 CONF_ACQUIRE=0.40 完全一致
IOU_TH = 0.45


def find_existing(candidates, tag):
    for p in candidates:
        if os.path.exists(p):
            return p
    raise FileNotFoundError(f"{tag} model not found! Tried: {candidates}")


def eval_set(det, tag, img_dir, names):
    res = {}
    hits = 0
    total_ms = 0
    score_sum = 0.0
    for name in names:
        p = os.path.join(img_dir, name)
        if not os.path.exists(p):
            raise FileNotFoundError(f"Missing image: {p}")
        img = image.load(p)
        t0 = time.ticks_ms()
        objs = det.detect(img, conf_th=CONF_TH, iou_th=IOU_TH)
        dt = time.ticks_ms() - t0
        total_ms += dt
        if objs:
            o = max(objs, key=lambda x: x.score)
            cx = int(o.x + o.w * 0.5)
            cy = int(o.y + o.h * 0.5)
            area = int(o.w * o.h)
            hits += 1
            score_sum += o.score
            res[name] = (True, cx, cy, area, round(o.score, 2), dt)
        else:
            res[name] = (False, 0, 0, 0, 0.0, dt)
    avg_sc = (score_sum / hits) if hits > 0 else 0.0
    print(
        f"\n=== {tag} === Hits: {hits}/{len(names)} ({hits * 100 // len(names)}%) "
        f"| AvgScore: {avg_sc:.2f} | AvgInf: {total_ms / len(names):.1f} ms"
    )
    for name in names:
        ok, cx, cy, area, sc, dt = res[name]
        print(f"  {name}: {'HIT ' if ok else 'MISS'} cx={cx:3d} cy={cy:3d} A={area:5d} s={sc:.2f} {dt}ms")
    return res


def main():
    v3_path = find_existing(V3_CANDIDATES, "V3_340040")
    v4_path = find_existing(V4_CANDIDATES, "V4_340099")

    det_v3 = nn.YOLOv5(model=v3_path, dual_buff=False)
    v3_nh = eval_set(det_v3, "V3_340040 on NOHAND_18", NOHAND_DIR, NOHAND_TEST_NAMES)
    v3_bl = eval_set(det_v3, "V3_340040 on BACKLIGHT_10", BACKLIGHT_DIR, BACKLIGHT_NAMES)
    del det_v3

    det_v4 = nn.YOLOv5(model=v4_path, dual_buff=False)
    v4_nh = eval_set(det_v4, "V4_340099 on NOHAND_18", NOHAND_DIR, NOHAND_TEST_NAMES)
    v4_bl = eval_set(det_v4, "V4_340099 on BACKLIGHT_10", BACKLIGHT_DIR, BACKLIGHT_NAMES)

    print("\n=== NOHAND_18 DIFF (V4 - V3 on common hits) ===")
    common = 0
    for name in NOHAND_TEST_NAMES:
        o, n = v3_nh[name], v4_nh[name]
        if o[0] and n[0]:
            common += 1
            print(f"  {name}: dcx={n[1]-o[1]:+d}, dcy={n[2]-o[2]:+d}, dA={n[3]-o[3]:+d}, ds={n[4]-o[4]:+.2f}")
    if common == 0:
        print("  (No common hits)")
    print("\nS7-01 COMPARE DONE!")


if __name__ == "__main__":
    main()

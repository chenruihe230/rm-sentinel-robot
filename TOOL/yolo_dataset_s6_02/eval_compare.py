"""
S6-02 离线逆光定量对比脚本（纯只读测试，不发串口、不改任何车端文件）
在 MaixVision 打开本文件点击「运行 ▶」即可一次性输出：
  - 旧模型 model_339564 vs 新模型 model_340040 在 10 张独立逆光验证图上的检出率、置信度与推理耗时
  - 共同检出图上的 cx / cy / area 差值（验证无系统性偏移）
"""

import os
from maix import image, nn, time

OLD_CANDIDATES = [
    "/root/models/maixhub/339564/model_339564.mud",
    "/maixapp/apps/detector_339564/model_339564.mud",
]
NEW_CANDIDATES = [
    "/root/models/maixhub/340040/model_340040.mud",
    "/maixapp/apps/detector_340040/model_340040.mud",
    "/root/models/model_340040.mud",
]
IMG_DIR = "/root/backlight_s6_02"
VAL_NAMES = [f"bl_{i:03d}.jpg" for i in range(5, 55, 5)]
CONF_TH = 0.40  # 与实车脚本 CONF_ACQUIRE=0.40 一致
IOU_TH = 0.45


def find_existing(candidates, tag):
    for p in candidates:
        if os.path.exists(p):
            return p
    raise FileNotFoundError(f"{tag} model not found! Tried: {candidates}")


def eval_model(tag, model_path):
    det = nn.YOLOv5(model=model_path, dual_buff=False)
    res = {}
    hits = 0
    total_ms = 0
    for name in VAL_NAMES:
        p = os.path.join(IMG_DIR, name)
        if not os.path.exists(p):
            raise FileNotFoundError(f"Missing val image: {p}")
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
            res[name] = (True, cx, cy, area, round(o.score, 2), dt)
        else:
            res[name] = (False, 0, 0, 0, 0.0, dt)
    print(f"\n=== {tag} ({model_path}) ===")
    print(f"Hits: {hits}/{len(VAL_NAMES)} ({hits * 100 // len(VAL_NAMES)}%) | Avg inf: {total_ms / len(VAL_NAMES):.1f} ms")
    for name in VAL_NAMES:
        ok, cx, cy, area, sc, dt = res[name]
        print(f"  {name}: {'HIT ' if ok else 'MISS'} cx={cx:3d} cy={cy:3d} A={area:5d} s={sc:.2f} {dt}ms")
    return res


def main():
    old_model = find_existing(OLD_CANDIDATES, "OLD_339564")
    new_model = find_existing(NEW_CANDIDATES, "NEW_340040")
    old_res = eval_model("OLD_339564", old_model)
    new_res = eval_model("NEW_340040", new_model)

    print("\n=== DIFF (NEW - OLD on common hits) ===")
    common = 0
    for name in VAL_NAMES:
        o, n = old_res[name], new_res[name]
        if o[0] and n[0]:
            common += 1
            print(f"  {name}: dcx={n[1]-o[1]:+d}, dcy={n[2]-o[2]:+d}, dA={n[3]-o[3]:+d}, ds={n[4]-o[4]:+.2f}")
    if common == 0:
        print("  (No common hits — old model missed all backlight images)")
    print("\nCOMPARE DONE!")


if __name__ == "__main__":
    main()

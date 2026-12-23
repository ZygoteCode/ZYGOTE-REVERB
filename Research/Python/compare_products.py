"""Like-for-like comparison of reverb plug-ins through zygote_reverb_bench (see zr/bench.py).

    python compare_products.py --config ../Bench/local/products.json --out ../Measurements/generated/bench/run
           [--zygote "path/to/ZYGOTE REVERB.vst3"] [--only id,id] [--scenarios hall,plate,room,ambience]
           [--workers 3] [--no-clicks] [--no-cpu] [--cpu-runs 3]
    python compare_products.py --rescore --out ../Measurements/generated/bench/run

For every product and scenario the decay setting is tuned until the measured T30 is within 3 % of the
target (2 s for hall and plate, 1 s for room and ambience) with modulation off; the same setting is then
measured with the product's default modulation. Clicks: parameter jumps on a 1 kHz tone (hall setting,
default modulation). CPU: pink noise, block 256, best and median of several runs, one product at a time.
The wet impulse responses are kept as WAV files next to results.json (local only). --rescore measures these
again with the metrics of today, without starting a plug-in.
"""
from __future__ import annotations

import argparse
import json
import pathlib
import statistics
import sys
import time
from concurrent.futures import ThreadPoolExecutor

import numpy as np
from scipy.io import wavfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from zr import bench  # noqa: E402

TARGETS = {"hall": 2.0, "plate": 2.0, "room": 1.0, "ambience": 1.0}
DEFAULT_ZYGOTE = bench.ROOT / "build/release/Source/ZygoteReverb_artefacts/Release/VST3/ZYGOTE REVERB.vst3"


def resolve(product, zygote):
    p = dict(product)
    p["path"] = str(zygote) if p["file"] == "@zygote" else str(bench.VST3_DIR / p["file"])
    return p


def pairs(d, key):
    return [tuple(x) for x in (d or {}).get(key, [])]


def measure_scenario(product, scenario, out_dir, log):
    spec = product["scenarios"][scenario]
    target = TARGETS[scenario]
    render_s = 0.05 + max(4.0 * target, 3.0) + 1.0
    base_t, base_s = pairs(product.get("base"), "texts"), pairs(product.get("base"), "sets")
    off_t, off_s = pairs(product.get("modOff"), "texts"), pairs(product.get("modOff"), "sets")
    sc_t, sc_s = pairs(spec, "texts"), pairs(spec, "sets")
    t0 = time.time()
    texts, sets, y_off, info, t30 = bench.calibrate(product, base_t + sc_t + off_t, base_s + sc_s + off_s,
                                                    spec["decay"], target, render_s, log)
    # The tuned decay setting, without the modulation-off overrides.
    decay_t = [t for t in texts if t[0] in spec["decay"]["params"]]
    decay_s = [s for s in sets if s[0] in spec["decay"]["params"]]
    y_mod, _ = bench.run(product["path"], bench.impulse(render_s), product.get("name", ""),
                         sets=base_s + sc_s + decay_s, texts=base_t + sc_t + decay_t)
    for tag, y in (("modoff", y_off), ("mod", y_mod)):
        wavfile.write(str(out_dir / f"{product['id']}_{scenario}_{tag}.wav"), bench.FS, y.astype(np.float32))
    result = {
        "product": product["id"], "label": product["label"], "version": info.get("version"),
        "scenario": scenario, "target": target, "decay_setting": decay_t + decay_s,
        "latency": info.get("latency"), "modoff": bench.impulse_metrics(y_off), "mod": bench.impulse_metrics(y_mod),
        "settings": info.get("set"), "seconds": round(time.time() - t0, 1),
    }
    log(f"  done {product['id']} {scenario}: T30 {t30:.3f} s, spread {result['modoff']['spread']:.2f} dB "
        f"({result['seconds']} s)")
    return result


def measure_clicks(product, hall, log):
    out = []
    decay_t = [tuple(t) for t in hall["decay_setting"] if isinstance(t[1], str) and t[1].endswith(" s")]
    decay_s = [tuple(s) for s in hall["decay_setting"] if not (isinstance(s[1], str) and s[1].endswith(" s"))]
    spec = product["scenarios"]["hall" if "hall" in product["scenarios"] else hall["scenario"]]
    texts = pairs(product.get("base"), "texts") + pairs(spec, "texts") + decay_t
    sets = pairs(product.get("base"), "sets") + pairs(spec, "sets") + decay_s
    x = bench.tone(1000.0, 5.0)
    for jump in product.get("jumps", []):
        s = list(sets)
        if "from" in jump:
            s = [v for v in s if v[0] != jump["param"]] + [(jump["param"], f"{jump['from']}")]
        try:
            y, _ = bench.run(product["path"], x, product.get("name", ""), sets=s, texts=texts,
                             ats=[(f"2.5:{jump['param']}", f"{jump['to']}")])
            around, before = bench.click_level(y, 2.5)
            out.append({"param": jump["param"], "from": jump.get("from"), "to": jump["to"],
                        "click_db": around, "baseline_db": before})
        except Exception as e:  # a failed jump is reported, the rest go on
            out.append({"param": jump["param"], "to": jump["to"], "error": str(e)})
    worst = max((c["click_db"] for c in out if "click_db" in c), default=float("nan"))
    log(f"  clicks {product['id']}: worst {worst:.1f} dB")
    return out


def measure_cpu(product, hall, runs, log):
    decay_t = [tuple(t) for t in hall["decay_setting"] if isinstance(t[1], str) and t[1].endswith(" s")] if hall else []
    decay_s = [tuple(s) for s in hall["decay_setting"] if not (isinstance(s[1], str) and s[1].endswith(" s"))] if hall else []
    if "scenarios" in product:
        spec = product["scenarios"][hall["scenario"]] if hall else {}
        texts = pairs(product.get("base"), "texts") + pairs(spec, "texts") + decay_t
        sets = pairs(product.get("base"), "sets") + pairs(spec, "sets") + decay_s
    else:
        texts, sets = [tuple(t) for t in product.get("texts", [])], []
    x = bench.pink(20.0)
    values, p99 = [], []
    for _ in range(runs):
        _, info = bench.run(product["path"], x, product.get("name", ""), sets=sets, texts=texts)
        values.append(info["cpuPercent"])
        p99.append(info["blockP99"])
    log(f"  cpu {product['id']}: best {min(values):.2f} %, median {statistics.median(values):.2f} %")
    return {"best": min(values), "median": statistics.median(values), "runs": values, "blockP99": min(p99)}


def rescore(out_dir, workers):
    """The impulse metrics of a finished run, from its WAV files."""
    path = out_dir / "results.json"
    report = json.loads(path.read_text(encoding="utf-8"))

    def job(item):
        r, tag = item
        y = wavfile.read(str(out_dir / f"{r['product']}_{r['scenario']}_{tag}.wav"))[1].astype(np.float64)
        r[tag] = bench.impulse_metrics(y)

    with ThreadPoolExecutor(workers) as ex:
        list(ex.map(job, [(r, tag) for r in report["scenarios"] for tag in ("modoff", "mod")]))
    path.write_text(json.dumps(report, indent=1, default=float), encoding="utf-8")
    print(f"{len(report['scenarios'])} scenarios measured again in {path}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--config")
    ap.add_argument("--rescore", action="store_true")
    ap.add_argument("--out", required=True)
    ap.add_argument("--zygote", default=str(DEFAULT_ZYGOTE))
    ap.add_argument("--only", default="")
    ap.add_argument("--scenarios", default="hall,plate,room,ambience")
    ap.add_argument("--workers", type=int, default=3)
    ap.add_argument("--no-clicks", action="store_true")
    ap.add_argument("--no-cpu", action="store_true")
    ap.add_argument("--cpu-runs", type=int, default=3)
    args = ap.parse_args()
    if args.rescore:
        rescore(pathlib.Path(args.out), args.workers)
        return
    if not args.config:
        ap.error("--config is required")

    cfg = json.loads(pathlib.Path(args.config).read_text(encoding="utf-8"))
    only = set(filter(None, args.only.split(",")))
    wanted = set(args.scenarios.split(","))
    products = [resolve(p, args.zygote) for p in cfg["products"] if not only or p["id"] in only]
    cpu_only = [resolve(p, args.zygote) for p in cfg.get("cpuOnly", []) if not only or p["id"] in only]
    out_dir = pathlib.Path(args.out)
    out_dir.mkdir(parents=True, exist_ok=True)
    log_file = open(out_dir / "log.txt", "a", encoding="utf-8")

    def log(msg):
        print(msg, flush=True)
        log_file.write(msg + "\n")
        log_file.flush()

    jobs = [(p, s) for p in products for s in p["scenarios"] if s in wanted]
    log(f"{len(jobs)} scenario jobs, {args.workers} workers")
    results, errors = [], []

    def job(item):
        p, s = item
        try:
            return measure_scenario(p, s, out_dir, log)
        except Exception as e:
            log(f"  FAILED {p['id']} {s}: {e}")
            errors.append({"product": p["id"], "scenario": s, "error": str(e)})
            return None

    with ThreadPoolExecutor(args.workers) as ex:
        results = [r for r in ex.map(job, jobs) if r]

    report = {"date": time.strftime("%Y-%m-%d %H:%M"), "zygote": args.zygote, "scenarios": results,
              "errors": errors, "clicks": {}, "cpu": {}}
    by_product = {}
    for r in results:
        by_product.setdefault(r["product"], []).append(r)
    if not args.no_clicks:
        def click_job(p):
            rs = by_product.get(p["id"], [])
            hall = next((r for r in rs if r["scenario"] == "hall"), rs[0] if rs else None)
            if hall is None or not p.get("jumps"):
                return p["id"], None
            try:
                return p["id"], measure_clicks(p, hall, log)
            except Exception as e:
                return p["id"], [{"error": str(e)}]
        with ThreadPoolExecutor(args.workers) as ex:
            for pid, c in ex.map(click_job, products):
                if c is not None:
                    report["clicks"][pid] = c
    if not args.no_cpu:
        for p in products + cpu_only:
            rs = by_product.get(p["id"], [])
            hall = next((r for r in rs if r["scenario"] == "hall"), rs[0] if rs else None)
            try:
                report["cpu"][p["id"]] = measure_cpu(p, hall, args.cpu_runs, log)
            except Exception as e:
                log(f"  cpu FAILED {p['id']}: {e}")
    (out_dir / "results.json").write_text(json.dumps(report, indent=1, default=float), encoding="utf-8")
    log(f"written {out_dir / 'results.json'}")


if __name__ == "__main__":
    main()

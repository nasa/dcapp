#!/usr/bin/env python3
"""Summarize dcapp --bench-frames CSVs: p50, p99, max and mean per timing.

usage: summarize.py <run.csv> [<run.csv> ...] [--warmup N]

One CSV prints every timing. Several CSVs (repeat runs of one scene) print one line per
run and the spread between runs; a later change smaller than that spread is noise.

Timings (all in ms):
  total  frame start to the next frame start
  begin  inside the starter's begin_frame
  end    inside the starter's end_main_pass and end_frame (submit, present)
  app    total - begin - end
"""

import argparse
import csv
import math
import sys


def percentile(sorted_values, pct):
    # nearest-rank: the smallest value with at least pct% of samples at or below it
    rank = max(1, math.ceil(pct / 100.0 * len(sorted_values)))
    return sorted_values[rank - 1]


def load(csv_path, warmup):
    with open(csv_path, newline="") as file:
        rows = list(csv.DictReader(file))

    kept = rows[warmup:]
    if not kept:
        sys.exit(f"error: {len(rows)} frames in {csv_path}, none left after dropping {warmup}")

    columns = {
        "total": [float(row["total_ms"]) for row in kept],
        "begin": [float(row["begin_ms"]) for row in kept],
        "end": [float(row["end_ms"]) for row in kept],
    }
    columns["app"] = [t - b - e for t, b, e in zip(columns["total"], columns["begin"], columns["end"])]
    return {name: sorted(values) for name, values in columns.items()}


def main():
    parser = argparse.ArgumentParser(description="Summarize dcapp bench CSVs.")
    parser.add_argument("csv_paths", nargs="+")
    parser.add_argument("--warmup", type=int, default=100, help="frames to drop from the start (default: 100)")
    args = parser.parse_args()

    runs = [load(csv_path, args.warmup) for csv_path in args.csv_paths]

    if len(runs) == 1:
        print(f"{args.csv_paths[0]}: {len(runs[0]['total'])} frames ({args.warmup} warmup dropped)")
        print(f"{'(ms)':6}{'p50':>10}{'p99':>10}{'max':>10}{'mean':>10}")
        for name, ordered in runs[0].items():
            mean = sum(ordered) / len(ordered)
            print(f"{name:6}{percentile(ordered, 50):>10.3f}{percentile(ordered, 99):>10.3f}{ordered[-1]:>10.3f}{mean:>10.3f}")
        return

    # total is shown in full; the split is shown by each part's p50
    print(f"{len(runs)} runs, {len(runs[0]['total'])} frames each ({args.warmup} warmup dropped)")
    print(f"{'(ms)':6}{'p50':>10}{'p99':>10}{'max':>10}{'mean':>10}{'begin p50':>12}{'end p50':>10}{'app p50':>10}")
    p50s, p99s = [], []
    for index, run in enumerate(runs):
        total = run["total"]
        p50s.append(percentile(total, 50))
        p99s.append(percentile(total, 99))
        print(
            f"{'run ' + str(index + 1):6}{p50s[-1]:>10.3f}{p99s[-1]:>10.3f}{total[-1]:>10.3f}{sum(total) / len(total):>10.3f}"
            f"{percentile(run['begin'], 50):>12.3f}{percentile(run['end'], 50):>10.3f}{percentile(run['app'], 50):>10.3f}"
        )
    for label, values in (("p50", p50s), ("p99", p99s)):
        spread = max(values) - min(values)
        print(f"{label} across runs: {min(values):.3f} to {max(values):.3f} (spread {spread:.3f}, {100.0 * spread / min(values):.1f}%)")


if __name__ == "__main__":
    main()

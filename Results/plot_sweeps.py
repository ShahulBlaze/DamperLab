"""Plot damper OFF->ON change in ride harshness for each sweep (Damper Lab)."""
import csv, glob, sys
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

SERIES = ["#257de0", "#f47230", "#00b894"]          # validated categorical slots 1-3
TEXT, TEXT2, GRID = "#191919", "#666666", "#e6e6e6"
SECTIONS = ["Washboard", "Speed bumps", "Twist bumps"]
NAMES = {"baseline_repeat": "Baseline (25 kg, 3 cm gap)", "mass_50kg": "50 kg particles", "gap_6cm": "6 cm gap"}

def load(path):
    rows = list(csv.DictReader(open(path)))
    t = {}
    for r in rows:
        t[(r["section"], round(float(r["speed_kmh"])), r["damper_on"])] = float(r["rms_ms2"])
    return rows[0]["label"], t

runs = [load(p) for p in sorted(glob.glob(sys.argv[1] if len(sys.argv) > 1 else "sweep_*.csv"))]
runs = [r for r in runs if r[0] in NAMES]
order = list(NAMES)
runs.sort(key=lambda r: order.index(r[0]))

fig, axes = plt.subplots(1, 3, figsize=(12, 4.2), sharey=True)
for ax, sec in zip(axes, SECTIONS):
    ax.axhline(0, color="#9c9c9c", lw=1.2, zorder=1)
    for i, (label, t) in enumerate(runs):
        speeds = sorted({v for (s, v, m) in t if s == sec})
        pts = [(v, (t[(sec, v, "1")] - t[(sec, v, "0")]) / t[(sec, v, "0")] * 100) for v in speeds
               if (sec, v, "0") in t and (sec, v, "1") in t]
        xs, ys = zip(*pts)
        ax.plot(xs, ys, color=SERIES[i], lw=2, marker="o", ms=7, mec="white", mew=1.5, zorder=3, label=NAMES[label])
    ax.set_title(sec, color=TEXT, fontsize=12, loc="left")
    ax.set_xticks([20, 40, 60, 80])
    ax.set_xlabel("Speed (km/h)", color=TEXT2)
    ax.grid(axis="y", color=GRID, lw=0.8)
    for s in ("top", "right"): ax.spines[s].set_visible(False)
    for s in ("left", "bottom"): ax.spines[s].set_color("#bdbdbd")
    ax.tick_params(colors=TEXT2)
axes[0].set_ylabel("Change in vertical accel RMS\nwith dampers ON (%)", color=TEXT2)
axes[0].text(0.02, 0.03, "below 0 = smoother with dampers", transform=axes[0].transAxes, color=TEXT2, fontsize=9)
fig.legend(*axes[0].get_legend_handles_labels(), loc="upper center", ncol=3, frameon=False, fontsize=10, bbox_to_anchor=(0.5, 1.02))
fig.suptitle("Particle dampers: effect on ride harshness, by test section and speed", x=0.01, ha="left", y=1.09, color=TEXT, fontsize=13)
fig.tight_layout()
fig.savefig("damper_sweep_results.png", dpi=150, bbox_inches="tight", facecolor="white")
print("saved")

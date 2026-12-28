"""Single-bump settle test: change with dampers ON, per configuration (Damper Lab)."""
import csv, glob
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

SERIES = ["#257de0", "#f47230", "#00b894"]
TEXT, TEXT2, GRID = "#191919", "#666666", "#e6e6e6"
NAMES = {"baseline": "Baseline (25 kg)", "mass_50kg": "50 kg particles", "worn_shocks_25kg": "Worn shocks, 25 kg"}
METRICS = [("rms_after_bump_ms2", "Vibration after the bump (RMS, 4 s)"), ("settle_time_s", "Settling time")]

runs = {}
for p in glob.glob("settle_*.csv"):
    rows = list(csv.DictReader(open(p)))
    if rows and rows[0]["label"] in NAMES:
        runs[rows[0]["label"]] = rows

fig, axes = plt.subplots(1, 2, figsize=(10, 4.2), sharey=True)
for ax, (key, title) in zip(axes, METRICS):
    ax.axhline(0, color="#9c9c9c", lw=1.2, zorder=1)
    ax.axvspan(50, 66, color="#f2f2f2", zorder=0)
    for i, label in enumerate(NAMES):
        rows = runs[label]
        speeds = sorted({int(float(r["speed_kmh"])) for r in rows})
        pts = []
        for v in speeds:
            off = next(float(r[key]) for r in rows if int(float(r["speed_kmh"])) == v and r["damper_on"] == "0")
            on = next(float(r[key]) for r in rows if int(float(r["speed_kmh"])) == v and r["damper_on"] == "1")
            pts.append((v, (on - off) / off * 100))
        xs, ys = zip(*pts)
        ax.plot(xs, ys, color=SERIES[i], lw=2, marker="o", ms=7, mec="white", mew=1.5, zorder=3, label=NAMES[label])
    ax.set_title(title, color=TEXT, fontsize=12, loc="left")
    ax.set_xticks([20, 40, 60]); ax.set_xlim(14, 66)
    ax.set_xlabel("Speed over the bump (km/h)", color=TEXT2)
    ax.grid(axis="y", color=GRID, lw=0.8)
    for s in ("top", "right"): ax.spines[s].set_visible(False)
    for s in ("left", "bottom"): ax.spines[s].set_color("#bdbdbd")
    ax.tick_params(colors=TEXT2)
    ax.text(58, 0.97, "damper-OFF runs\nvary 3.6x here", transform=ax.get_xaxis_transform(), ha="center", va="top", color=TEXT2, fontsize=8.5)
axes[0].set_ylabel("Change with dampers ON (%)", color=TEXT2)
axes[0].text(0.02, 0.03, "below 0 = better with dampers", transform=axes[0].transAxes, color=TEXT2, fontsize=9)
fig.legend(*axes[0].get_legend_handles_labels(), loc="upper center", ncol=3, frameon=False, fontsize=10, bbox_to_anchor=(0.5, 1.02))
fig.suptitle("Single 12 cm bump: how quickly the chassis calms down", x=0.01, ha="left", y=1.09, color=TEXT, fontsize=13)
fig.tight_layout()
fig.savefig("damper_settle_results.png", dpi=150, bbox_inches="tight", facecolor="white")
print("saved")

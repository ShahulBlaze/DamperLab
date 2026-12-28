# Mechanica: Damper Lab

**A vehicle proving ground in Unreal Engine 5.8 (C++) for testing particle dampers, with live telemetry, automated A/B test runs and CSV export.**

> ⬇️ **[Download the Windows build](https://github.com/ShahulBlaze/DamperLab/releases/latest)**: extract the ZIP and run `DamperLab.exe` (Windows 10/11, 64-bit).

Drive an off-road buggy over a test track and switch, live, between **standard suspension** and
**suspension + particle dampers**. A telemetry panel graphs chassis vibration in real time, a built-in
test runner repeats every pass at a fixed speed, and every run can be exported for analysis.

It is a game-engine rebuild of my MSc thesis topic (numerical modelling and validation of a particle damper for
vibration mitigation, done in MSC Adams View), written from scratch in Unreal Engine C++.

## Results

Short version: **the dampers help in some conditions and hurt in others**, which is how real impact dampers behave.

![Ride harshness by section and speed](Results/damper_sweep_results.png)

![Single-bump settle test](Results/damper_settle_results.png)

- On a **single bump at 40 km/h** the dampers calmed the chassis **18–35 % faster** (and cut settling time by up to 68 %)
  in 3 of 4 configurations.
- On **continuous rough sections** the change is small (−28 % to +12 %). The biggest gain is on **body roll (twist bumps)**:
  −28 % at 80 km/h with 50 kg particles. **Speed bumps get slightly worse** at 40–80 km/h, because the impacts add jolts.
- The simulation runs at a **fixed 60 Hz step**, so repeated test sweeps match to 3 decimal places.
- An early hand-driven test suggested −43 %; the automated runner showed that was mostly uneven driving.
  Two invalid runs are kept, with the reason, in `Results/invalid/`.

Full method, tables and discussion: **[Docs/RESULTS.md](Docs/RESULTS.md)**.

## What a particle damper is
A sealed container partly filled with small steel balls, bolted to the structure you want to keep still. When the
structure vibrates, the balls fly across a small gap and hit the container walls. The impacts are inelastic, so
vibration energy turns into heat and the motion dies out faster. They need no oil or seals, which is why they are
used in machine tools, turbine blades and spacecraft.

## Features
- **`UParticleDamperComponent`** (C++): one container above each wheel. The ball bed is modelled as a lumped mass
  integrated in 1 ms sub-steps. Impacts follow a restitution law (e adjusted for fill ratio), apply impulses
  back into the chassis, and track the energy dissipated. With the damper switched off, the balls are locked in
  place, so both modes carry the same mass.
- **Visible dampers**: an open steel cage with brass balls on a bracket at each corner; the balls lift and rattle
  with the model.
- **`UDamperTelemetryComponent`** + **`UDamperHUDWidget`** (C++, drawn with Slate): live acceleration graph, rolling RMS,
  impacts per second, energy dissipated, and a per-section **damper OFF vs ON** comparison table.
- **`UDamperTestRunnerComponent`**: cruise control (PI speed controller) and lane keeping, return to the start line,
  an automated **sweep** (4 speeds × OFF/ON) and a **single-bump settle test**, each written to CSV.
- **Proving ground built by a Python editor script**: calibration strip, washboard, speed bumps, twist bumps, a jump
  and a parallel settle-test lane.
- **Analysis scripts** (`Results/*.py`): compare sweeps and plot the charts above from the CSV files.

## Controls
| Key | Action |
|---|---|
| W / S, A / D | Throttle / brake, steer |
| Space | Handbrake |
| **T** | Toggle particle dampers |
| **1 – 4** | Cruise control at 20 / 40 / 60 / 80 km/h (W or S cancels) |
| **B** | Back to the start line |
| **F9** | Automated sweep (8 passes) |
| **K** | Single-bump settle test |
| **L** / **N** | Save run to CSV / start a new run |
| C | Change camera |

CSV files are written to `Saved/Telemetry/` (packaged game: `%LOCALAPPDATA%\DamperLab\Saved\Telemetry`).

## Project structure
```
Source/DamperLab/Damper/
  ParticleDamperComponent.*    impact-damper model + visuals
  DamperTelemetryComponent.*   signals, per-section stats, CSV
  DamperHUDWidget.*            telemetry panel (Slate)
  DamperTestRunnerComponent.*  cruise control, lane keeping, sweeps
Scripts/build_proving_ground.py  builds the test track in the editor
Results/                       sweep + settle CSVs, analysis and plot scripts, charts
Docs/DESIGN.md                 the model and equations
Docs/RESULTS.md                test method and findings
```

## Build from source
1. Unreal Engine **5.8** and Visual Studio 2022 with the *Game development with C++* workload.
2. Right-click `DamperLab.uproject` → *Generate Visual Studio project files*, open `DamperLab.sln`, build
   **Development Editor | Win64**.
3. Open the project; it starts on `Lvl_ProvingGround`. To rebuild the track, run in the editor console:
   `py "<project folder>/Scripts/build_proving_ground.py"`.

Built on Epic Games' Vehicle template (Chaos Vehicles). Model values are typical figures for now; the next step is
to use the validated parameters from my thesis.

---
Built by **Shahul Gani**, developed with AI assistance (Claude) as a guided learning project.

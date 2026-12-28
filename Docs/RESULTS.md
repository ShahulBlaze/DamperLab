# Damper Lab — Test results (Dec 2026)

![Damper sweep results](../Results/damper_sweep_results.png)

## Method
- **Automated runner** (`UDamperTestRunnerComponent`, F9 or `run_sweep()`): each pass starts at rest 72 m before
  the washboard, holds a fixed speed with a PI cruise controller and lane-keeping, and ends before the jump.
- **Speeds:** 20 / 40 / 60 / 80 km/h, dampers **OFF then ON** at each speed (8 passes per sweep).
  Measured mean speeds matched within 0.5 km/h between OFF and ON passes.
- **Metric:** RMS of chassis vertical acceleration (low-pass 25 Hz) per section, time-weighted.
- **Fixed 60 Hz simulation step**, so repeated sweeps are deterministic: a repeat of the baseline matched
  to 3 decimal places on every pass except the very first (20 km/h, which starts from a different resting state).
- With dampers OFF the particle mass stays on the car (bed locked), so both modes carry the same weight.

## Configurations
| Label | Particle mass / corner | Gap | Restitution | Fill |
|---|---|---|---|---|
| Baseline | 25 kg | 3 cm | 0.6 | 0.6 |
| 50 kg particles | 50 kg | 3 cm | 0.6 | 0.6 |
| 6 cm gap | 25 kg | 6 cm | 0.6 | 0.6 |

## Findings
1. **The effect is small and depends on speed.** Changes range from about −28 % to +12 %. No configuration is
   better everywhere; this matches the known behaviour of impact dampers, which work best close to a resonance
   and can add harshness away from it.
2. **Twist bumps (body roll) benefit most:** 50 kg particles cut RMS by **28 % at 80 km/h**; the 6 cm gap cut it by
   **15 % at 60 km/h**.
3. **Speed bumps get worse at 40–80 km/h** in every configuration (up to +12 %): the impacts add jolts on top of
   single large inputs.
4. **Washboard:** the 6 cm gap helps at 60 km/h (−14 %) but hurts at 80 km/h (+8 %); the effect "moves" with
   excitation frequency, as expected.
5. An early manual test suggested −43 % on the twist bumps; the controlled sweep showed that was mostly
   uneven driving. Repeatable automated testing was essential.

## Single-bump settle test

![Settle test results](../Results/damper_settle_results.png)

A parallel lane with **one 12 cm bump** and 100 m of flat run-out (`K` or `run_settle_test()`). For each speed the
runner drives over the bump with dampers OFF then ON and measures, for 4 s after the front wheels reach it:
RMS vertical acceleration, peak, and **settling time** (last moment |a| > 0.5 m/s²).

| Config | Speed | RMS OFF → ON | Settling time OFF → ON |
|---|---|---|---|
| Baseline 25 kg | 20 km/h | 0.435 → 0.463 (+6 %) | 0.42 → 0.38 s |
| Baseline 25 kg | 40 km/h | 0.460 → 0.478 (+4 %) | 0.23 → 0.20 s |
| 50 kg particles | 20 km/h | 0.435 → 0.393 (−10 %) | 0.42 → 0.30 s |
| 50 kg particles | 40 km/h | 0.539 → 0.373 (**−31 %**) | 0.62 → 0.20 s (**−68 %**) |
| Worn shocks (damping 0.1), 25 kg | 40 km/h | 0.537 → 0.350 (**−35 %**) | 0.32 → 0.17 s (**−47 %**) |
| Worn shocks (damping 0.1), 50 kg | 40 km/h | 0.473 → 0.390 (−18 %) | 0.25 → 0.20 s |

**Findings**
6. **At 20–40 km/h the dampers calm the chassis faster after a single bump** in 3 of 4 configurations, with the
   clearest gains at 40 km/h (vibration −18 to −35 %, settling time up to −68 %). The 25 kg baseline is roughly neutral.
7. **The stock buggy suspension is already very well damped** (it settles in 0.2–0.6 s), which limits what any extra
   damper can add. Dropping the shock damping ratio from 0.5 to 0.1 changed the OFF result only a little, so most
   of the car's damping comes from elsewhere in the Chaos vehicle model (tyres, suspension geometry).
8. **At 60 km/h the results are not reliable**: the damper-OFF runs alone vary 3.6× between configurations
   (0.19–0.67 m/s²), so the large swings there say more about how the car meets the bump than about the dampers.
   The impacts do raise the peak acceleration at that speed (up to ~8.6 m/s²).
9. **Discarded runs:** two "soft shocks" runs that changed the suspension at runtime with `SetSuspensionParams`
   were invalid — a control run that passed the original values back through the same function still left the car
   unable to reach speed. See `Results/invalid/README.md`.

## Next experiments
- Use the real parameters from my MSc thesis (particle mass, gap, fill ratio, restitution).
- Repeat the 60 km/h settle test several times and with a smaller bump to see whether that speed can be measured reliably.
- Frequency-weighted comfort metric (ISO 2631 Wk) instead of plain RMS.

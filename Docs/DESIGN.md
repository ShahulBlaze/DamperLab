# Mechanica: Damper Lab — Design Document

## Pitch
A vehicle proving ground where you drive an off-road buggy over test surfaces and switch, live, between
**standard suspension** and **standard suspension + particle dampers**. A telemetry HUD graphs chassis
vibration in real time, and every run can be exported to CSV for plotting — the same workflow as a
lab test, inside a game engine.

Built on my MSc thesis topic (numerical modelling and validation of a particle damper for vibration
mitigation, MSC Adams View), re-implemented from scratch in Unreal Engine 5.8 C++.

## What a particle damper is
A sealed container partly filled with small steel balls, bolted to the structure you want to calm down.
When the structure vibrates, the ball bed lifts off the floor, flies across the free gap and slams into
the wall. Every impact is inelastic, so kinetic energy is turned into heat and sound and the vibration
decays faster. No oil, no seals, works at any temperature — which is why they are used in machine
tools, turbine blades and spacecraft.

## The model (C++: `UParticleDamperComponent`)
One container sits on the chassis (sprung mass) above each wheel. The particle bed in each container is
modelled as a **single lumped mass** — the classic impact-damper model.

| Symbol | Meaning | Default |
|---|---|---|
| m_p | particle mass per container | 25 kg (~6–7 % of a corner's sprung mass) |
| d | free gap (bed travel) | 3 cm |
| e | ball-to-wall coefficient of restitution | 0.6 (steel) |
| φ | fill ratio | 0.6 |
| e_eff | effective restitution of the bed | e·(1 − 0.6 φ) |

Each frame the container velocity v_c is read from the chassis at the mount point, and the bed is
integrated in 1 ms sub-steps:

- **Free flight:** v_p ← v_p + g·Δt,  x ← x + (v_p − v_c)·Δt  (x = bed position relative to the container)
- **Impact** when the bed reaches the floor (x ≤ −d/2, moving down) or the lid (x ≥ +d/2, moving up):
  - relative velocity reverses and shrinks: v_rel' = −e_eff · v_rel
  - impulse into the chassis: J = m_p (1 + e_eff) v_rel   (container ≫ bed, so the bed takes the velocity change)
  - energy dissipated: ΔE = ½ m_p (1 − e_eff²) v_rel²
- **Resting contact** (relative speed < 5 cm/s): the bed moves with the container and its weight is
  carried by the chassis (momentum is still exchanged, so the vehicle feels the bed's mass).

The impulses are applied to the chassis with `AddImpulseAtLocation` at each mount point. Switching the
damper **off** locks the bed to the container (like clamping it), so both modes carry the same mass —
the only difference is the impacts.

**Why a fuller bed has lower e_eff:** with more balls, more of each impact is spent on
particle-to-particle collisions and friction inside the bed. The linear correction is a common
simplification of the multi-particle behaviour seen in experiments.

## Visuals
An open cage (floor plate, lid, three rods) above each wheel with 14 steel balls, driven by the model:
the bed lifts and loosens while airborne and settles on impact. Drawn travel can be exaggerated
(`VisualTravelScale`, default ×2) so it reads on camera; the physics always uses the true gap.

## Test track (planned, Day 4)
1. Calibration strip — flat, baseline
2. Washboard — repeated small ripples (high-frequency excitation)
3. Pothole row and speed bumps — large single impacts
4. Ramp and landing — big drop, shows settling time

## Telemetry (planned, Day 5)
- Chassis vertical acceleration, live graph (last ~5 s) + RMS over the window
- Damper mode, impacts per second, energy dissipated
- CSV export of each run for plotting

## Controls
W/S throttle/brake · A/D steer · Space handbrake · **T toggle particle dampers** · C camera · Backspace reset

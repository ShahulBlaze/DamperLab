These two settle runs ("soft_shocks") are **invalid** and excluded from the results.
They changed the suspension at runtime with `SetSuspensionParams`; a control run that passed the
original values back through the same function also left the car unable to reach its target speed
(it never exceeded ~19 km/h), so that function does not reproduce the vehicle's normal set-up.
The valid "worn_shocks" runs instead set `SuspensionDampingRatio` = 0.1 on the wheel classes before Play.

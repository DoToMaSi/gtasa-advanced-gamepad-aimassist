# Feasibility note

CoD-style 3-layer aim assist for GTA SA free-aim is **valid** via hooking `CCam::Process_AimWeapon` @ `0x521500` (1.0 US).

Corrections vs original spec:

- Use `GInput_Load` + `HasPadInHands()` (not `GInput_GetPad` / `IsUsingPad`)
- Keep `ControlsSet=2` on this install (not 4/5)
- Hook with `H_CALLBACK` on the function prologue
- Exclude drive-by (`MODE_AIMWEAPON_FROMCAR`) by default
- Crosshair AA uses `m_f3rdPersonCHairMultX/Y`, not (0.5, 0.5)
- AimSensibility folded into CoDAimSA (`SensibMult` / `SniperSensibMult`); disable `06d-AimSensibility`

# Experimental advanced arterial and valve mechanics

**Confirmed implementation.** Choose `CardiacMode::AdvancedVascular` with
`CouplingMode::SeptumAndPericardium` on a stabilized standard bilateral Pulse
patient. The advanced circuit retains the four-chamber, respiratory,
pericardial and septal laws. The default configuration uses finite series
valve losses with native ideal gates. Set `arterial.dynamic_valves` before
attachment to enable the experimental passive opening kinetics. Both
configurations use version 5 integrated checkpoints.

## Topology and state ownership

| Section | Active pathway and pressure reference |
| --- | --- |
| Systemic | LV → native aortic valve → valve loss → aortic root → proximal aorta → descending thoracic aorta → abdominal distributor (`Aorta1`) |
| Peripheral | Abdominal distributor → iliac-like arterial branch → native left-leg vascular bed and venous drainage |
| Pulmonary | RV → native pulmonary valve → valve loss → pulmonary trunk → paired inertial paths → native left/right pulmonary arteries |
| Referring pressures | Mean bilateral pleural pressure loads root, proximal and thoracic aorta and pulmonary trunk. The abdominal distributor retains Pulse's abdominal reference. The peripheral arterial wall uses cardiovascular ground. Regional pulmonary storage retains the Phase 3B references. |

The five systemic storage fractions are 0.18, 0.20, 0.27, 0.32 and 0.03 in flow
order for the aorta and representative peripheral arterial branch. They
partition the former aortic compliance and blood volume. All remain part of
the existing aortic liquid compartment. The pulmonary trunk receives
16 mL of current blood volume and 3 mL of native baseline bookkeeping from
the RV in the existing right-heart compartment. Pulmonary regional arteries
retain 88% of their native reference compliance, and the trunk receives the
remaining 12% of the bilateral sum. Current/next volumes are initialized
before seeding the shared cardiac capacitor. The native leg and pulmonary
liquid links follow the new local circuit elements. The existing organs,
native substance transport and arterial signal at `Aorta1` remain in use.

## Governing laws

Use mmHg, mL, mL/s and seconds for fluid mechanics. Native circuit resistance,
inertance and compliance use mmHg·s/mL, mmHg·s²/mL and mL/mmHg respectively.

| Element | Relation |
| --- | --- |
| Resistance | `ΔP = RQ`. Systemic axial series values are 0.005, 0.006 and 0.004. The abdominal feed retains 45% of the native aortic resistor. The peripheral conduit adds 0.015 before the original regulated leg resistor. Pulmonary artery feed paths retain 70% of the native respiratory-modulated value. |
| Inertance | `ΔP = L dQ/dt`. Along the aortic ladder `L = 0.00055, 0.00085, 0.00070`, the peripheral branch uses 0.0020, and each pulmonary branch uses 0.00060. These provisional values can be interpreted using `L = ρ ℓ/A` in SI and converted to the native units. |
| Arterial wall | `P_tm = P_ref + (V_ref/C_ref) [0.2(1−1/x) + 0.2(x⁴−1)]`, where `x = V/V_ref > 0`. `P_ref` is anchored to the starting state, `V_ref` is the allocated baseline volume (16 mL in the pulmonary trunk), and `C_ref` uses the fractions above and the native pending compliance divided by the configurable stiffness multiplier. |
| Valve loss | Native AV losses are 0.012 (mitral) and 0.010 (tricuspid). The semilunar series losses are 0.010 (aortic) and 0.006 (pulmonary). In the kinetic option the gate is replaced by a passive resistance `R_min / [1e-8 + (1−1e-8) ζ²]`, with `R_min = 0.002` for semilunar and 0.003 for AV. |

The derivative of the wall law gives positive incremental compliance
`C_ref / [0.2/x² + 0.8x³]`. The native capacitor uses this differential
value and an affine pressure source so trial charge equals `V−V_ref` at
convergence. A pressure-to-volume secant is unnecessary. The same native MNA
solve checks the nonlinear arterial walls, the Phase 3B lung storage and
the four cardiac walls. Arterial wall and native branch pressures remain
distinct from external pressure.

For the kinetic option, the opening fraction `ζ` approaches
`clamp(ΔP/0.75 mmHg, 0, 1)` using an exact exponential update from the
previous accepted transvalvular pressure gradient. The opening and closing
time constants are 5/2 ms (semilunar) or 8/3 ms (AV). The positive
conductance floor defines numerical closure. Remaining conductance during
closing can carry transient reverse flow. Pressure-flow power across the
series valve remains dissipative. The normalized effective opening
parameter is encoded in the committed native resistance and resumes with
the native checkpoint. It is not a geometric leaflet coordinate.

## Numerical boundary and physical limits

Pulse uses trapezoidal inertial updates and native charge-based capacitor updates.
Pulse owns pressure, hydraulic storage, inductor flow, advancing respiratory
state, circulation controls and substance transport. HemoLab owns the staged
coefficients and ArterialParameters. The pressure-based valve state and
mechanical respiratory input are explicit with a one-step delay. Trial
failures restore all pending coefficients and circuit scratch state.
Transport runs once after a successful cardiovascular trial. The native
leg controller retains its original resistance history and supplies the
active leg pathway. Independent systemic and pulmonary stiffness settings
change wall compliance at fixed native impedance parameters.

This is a lumped network. Its RC and inertial couplings allow local pressure,
flow, phase and impedance differences, with no distributed wave travel
calibration or anatomical peripheral waveform claim. Future device
interfaces can use the descending thoracic reservoir for balloon
displacement, cavity and aortic root for transvalvular unloading, and
abdominal or peripheral arterial nodes for a physical return or pressure
probe. The engine is experimental and for research and education.
It is unsuitable for clinical decision support or patient-specific prediction.

## Primary sources and adaptations

The segment-based systemic representation takes structural guidance from the
systemic arterial analog. The arterial inertance study motivates separating
mean resistance and pulsatile storage. The implemented circuit uses a series ladder coupled to the native systemic and pulmonary beds. [Westerhof et al., 1969](https://doi.org/10.1016/0021-9290(69)90024-4) · [Stergiopulos et al., 1999](https://doi.org/10.1152/ajpheart.1999.276.1.H81)

The pressure-dependent wall adapts the qualitative nonlinearity measured
in human aortic specimens. The equation and model parameters above are
provisional engineering choices. The pressure-activated opening adapts
the concept of a continuous valve state with independent opening and
closure, while retaining a passive native resistor. [Langewouters et al., 1984](https://pubmed.ncbi.nlm.nih.gov/6480618/) · [Mynard et al.](https://doi.org/10.1002/cnm.1466)

Pulmonary pressure-flow impedance is reported separately from mean
resistance, following the original measurement distinction. Parameters
are not fitted to the human pressure-flow data. [Milnor et al., 1969](https://doi.org/10.1161/01.RES.25.6.637)

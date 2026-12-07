# Experimental coronary hemodynamics and myocardial energetics

**Confirmed implementation.** On a stabilized standard bilateral Pulse state,
select `CardiacMode::Coronary` with `CouplingMode::SeptumAndPericardium`. The
Phase 3C arterial, valvular and respiratory mechanics remain active. Coronary
configuration supports compression, pressure autoregulation, energetics and
contractility feedback. The latter requires energetics. Use the integrated
save and restore API for version 6 checkpoints.

## Native hydraulics and transport

Two beds draw from `HemoLabAorticRoot` and drain into `VenaCava1`. Each has a
series feeding resistance, a compliant intramyocardial bed and an adjustable
outlet. The latter represents microvascular resistance and venous drainage.
The existing myocardium volume is split 76:24 left/right. The measured mechanical work includes ventricular interaction. The septum has
no separately allocated perfusion or energetic state. For each bed, reference
series resistance is the donor circuit's sum of coronary resistances divided
by its volume fraction. The feed receives 22% and the regulated outlet 78%.
Resistance is expressed in mmHg·s/mL. Flow uses mL/s.

Storage uses a native linear compliance of 0.13 mL/mmHg times the territory
fraction, limited at initial attachment by initial bed volume divided by
180 mmHg. The storage law is the native capacitor charge relation
`dV = C d(P_bed − P_external)` with constant compliance. Hydraulic continuity
checks the flow balance including native myocardial tissue filtration from
the left-hand bed. The displaced native controls are absent from the active
paths, and native whole-body vascular regulation continues elsewhere.

Compression uses `P_external = P_pleural + P_pericardium + k max(0, P_cavity − P_pleural − P_pericardium)`
from the previous accepted mechanical step, with atmospheric-relative pressures
in mmHg and `k = 0.80` left and `0.52` right. This is a volume-averaged
intramyocardial pump. Distinct systolic cavity pressures drive different
territory compression. Pericardial and pleural reference changes are retained.
The model represents neither transmural perfusion heterogeneity nor resolved
intramyocardial tissue stress.

Both bed volumes map to the original `MyocardiumVasculature` liquid compartment.
The original native tissue pathways remain attached. The two sets of transport
links preserve native advection, including reversal. Both outflows carry the
same mixed solute concentration and oxygen saturation. Estimated territory
delivery and oxygen allocations are distinct while the observed venous oxygen
content is mixed.

## Regulation, energetics and oxygen

Pressure tone uses a 1 s filter on root-minus-caval pressure and a 3 s response
toward `clamp((filtered_pressure/90 − 0.22·feeder_multiplier)/0.78, 0.22, 2.7)`.
An increased feeder resistance is a lumped, reversible flow restriction.
Metabolic dilation uses a 4 s response toward the weighted excess of demand
above its starting rate and required extraction above 0.65. This state may
reach 0.8. The outlet resistance has a lower bound of 0.22 of reference and an
upper bound of 2.7 of reference. These are provisional engineering parameters.

Signed external work is the trapezoidal integral of `−P_tm dV_cavity` over the
accepted beat. Transmural pressure excludes pleural and pericardial loading.
The energetic area adds nonnegative external work to the activated free-wall
potential above the native model's passive potential surrogate. The latter is
evaluated at the minimum cavity volume sampled while activation exceeds 0.05.
The potential uses free-wall volume after the septal displacement and the
analytical integral of the existing passive wall. A positive inotropy-related
cost per activated beat and a side-specific basal rate are separate. The early
attachment uses starting demands of 0.22 and 0.06 mL O₂/s until the first full
beat completes. Beat oxygen uses a coefficient of 1.64×10⁻⁵ mL O₂/(mmHg·mL)
and a provisionally scaled excitation cost. Dividing by measured beat time and
adding basal rates gives demand in mL O₂/s. This proxy supports the nonlinear
coupled chambers while distinct septal energetics remain unresolved.

Native oxygen content sums dissolved oxygen and four oxygen molecules per
oxyhemoglobin or oxycarbaminohemoglobin. Signed arterial oxygen flux uses
upwind content and a 0.8 s delivery filter. The capped rate is the lesser of
demand and 90% of positive filtered delivery. The native myocardium
intracellular oxygen store supplies the actual withdrawal, limited by available
mass and allocated proportionately between territories. This is the single
myocardial oxygen sink when energetics are enabled. Native myocardial CO₂
production uses an aerobic molar ratio of 0.8 for this replacement. Native
oxygen diffusion, whole-body advection and other tissues remain active.
Myocardial substrate and lactate pathways retain their native approximations.

The oxygen-deficit state targets `clamp((unmet/demand − 0.08)/0.92, 0, 1)`.
It rises with a 3 s time constant and recovers with a 12 s time constant.
Contractility feedback multiplies the native peak inotropy gain by
`1 − 0.65·deficit` at the next accepted step. The native baroreflex and drugs
still contribute to that peak gain. The native myocardial oxygen event is a
separate diagnostic. The stock instantaneous-elastance multiplier is separate from the peak gains
received by the HemoLab attachment. State updates use exact exponential
relaxation with seconds as the time unit.

## Numerical boundary and scientific limits

The cardiovascular trial stages compression and resistance and rolls them
back on failure. Accepted hydraulic results are used once to advance work,
delivery and regulatory state. Native transport runs once. The myocardial
tissue routine finalizes oxygen consumption and the deficit once after the
accepted hydraulic update. Checkpoints retain native blood, tissue and gas
state plus the complete HemoLab tone, energetic and deficit accumulators.
Oxygen transport and tissue consumption have separate accounting. Both
coronary transport routes enter the native checkpoint and the attachment
validates their mappings on restore.

The animal literature motivates the shape and observables of this prototype.
The coronary compression, valve and oxygen parameters are provisional.
Regional infarction, stunning, patient-specific perfusion prediction and
clinical use lie outside the available evidence. [Spaan et al.](https://pubmed.ncbi.nlm.nih.gov/7261259/) · [Hess and Bache](https://experts.umn.edu/en/publications/transmural-right-ventricular-myocardial-blood-flow-during-systole/) · [Canty](https://doi.org/10.1161/01.RES.63.4.821) · [Suga et al.](https://pubmed.ncbi.nlm.nih.gov/7457620/) · [Heyndrickx et al.](https://pubmed.ncbi.nlm.nih.gov/665778/)

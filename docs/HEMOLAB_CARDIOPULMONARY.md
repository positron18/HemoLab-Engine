# Experimental cardiopulmonary mechanics

`CardiacMode::Cardiopulmonary` extends the native four-chamber circuit. Pulse
continues to own respiratory gas pressures, respiratory volumes, cardiovascular
timing, disease and regulatory controls, substance transport and gas exchange.
The coupling reads the preceding accepted respiratory state and holds it
fixed across the native cardiovascular nonlinear trial sequence. Native
cardiovascular pressures, volumes and flows are accepted once, before
the existing advective transport and vital-sign updates.

## Pressure and mechanical references

The model converts native absolute gas pressures to mmHg and subtracts native
ambient pressure. The mean bilateral pleural pressure loads the thoracic aortic
reservoir, added cava segment and all four chambers. The chamber exterior is the
mediastinal pressure plus any existing native compression and the Phase 3A
pericardial constraint. The latter remains a function of total cardiac and
effusion volume. Pulmonary arterial and venous storage reference the
ipsilateral pleural pressure. Pulmonary capillary storage references
ipsilateral alveolar pressure.

The cava–RA connection is split into two serial resistances and a thoracic
storage node, with 35 mL transferred from the native cava at attachment.
Both nodes map to the native vena cava liquid compartment. The native
cava–right-heart liquid link maps to the downstream segment. The pulmonary
vessels retain their existing liquid compartment and advection links.

## Constitutive laws

All hydraulic pressures are in mmHg, volumes in mL, flows in mL/s and
resistances in mmHg·s/mL. For the collapsible vessels, let `H` and `L` be
the larger and smaller lumen pressures and `E` the local exterior pressure.
The fractional conductance is 1 when `E ≤ L`, 0.1 when `E ≥ H`, and
`0.1 + 0.9(H−E)/(H−L)` between those limits. The flow is the signed
lumen pressure difference times fractional conductance divided by the native
resistance and the lung-volume multiplier where applicable. These explicit
conductance coefficients use preceding accepted endpoint pressures.

The side volume ratio `x` uses the sum of native alveolar and alveolar
dead-space volumes divided by their baseline sum. The arterial and venous
extra-alveolar branches use `1/x`, and the capillary branches use `x²`.
The multiplier evaluates `x` over 0.35–3.0. Alveolar vascular-collapse
coefficients additionally depend on the ordering of capillary endpoint and
alveolar pressures. Native shunt recruitment and disease resistance continue
to act on the vascular network. The native disease damper retains its own
unmodified capillary history, serialized with the native circuit.

For the six pulmonary storage elements, the vessel law is
`P_tm = P_anchor + [(1−a)(V−V0)+a V0(1−V0/V)]/C_native` for `V > 0`,
where `a = 0.25`, `V0` is the native volume baseline, and `P_anchor`
matches the pressure and volume at attachment. This gives native tangent
compliance at `V0` and progressive collapse as transmural pressure falls.
The solver stamps the inverse tangent stiffness and a pressure offset so
capacitor charge is exactly `V−V0` at each converged iterate. The
cardiac and vascular constraints use one solver. An unsuccessful trial
restores the pending pressure, volume, flow and coefficient state.

Version 4 checkpoints also preserve native ventilator runtime across load. The
loader restores the recorded airway state without restarting the current breath.
A pending configuration is replayed only when it was explicitly saved.

The lung-volume exponents, partial conductance floor, collapse weight, caval
allocation and caval compliance (5 mL/mmHg) are provisional engineering values.
The intact bilateral lungs have one vascular network per side and no
gravity-dependent pressure distribution. The implementation is experimental
and intended for research and education. It is unsuitable for clinical
decision support or patient-specific prediction.

## Physiological sources

- [West, Dollery and Naimark, 1964](https://doi.org/10.1152/jappl.1964.19.4.713)
  varied vascular and alveolar pressures in an isolated perfused dog lung.
- [Howell et al., 1961](https://doi.org/10.1152/jappl.1961.16.1.71) measured
  opposite inflation-dependent responses in two portions of the isolated
  pulmonary vascular bed.
- [Jardin et al., 1981](https://doi.org/10.1056/NEJM198102123040703) measured
  changes in LV dimensions, septal curvature and cardiac output during PEEP
  in an ARDS cohort.
- [Jellinek et al., 2000](https://doi.org/10.1152/jappl.2000.88.3.926)
  compared airway pressure, right atrial pressure, estimated systemic filling
  pressure and LV stroke volume under controlled positive-pressure ventilation.

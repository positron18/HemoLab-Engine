%Tissue Methodology {#TissueMethodology}
==========================

Overview
========

Abstract
--------
This %Tissue system manages the extravascular space. It handles substance transport between the organs and the blood vessels, and it computes substance storage, transformation (e.g. chemical conversion), clearance, and excretion. 

Introduction
------------
The %Tissue system is a low-resolution, mid-fidelity model of the tissues of the body. The system is mechanically tied to the [Cardiovascular](@ref CardiovascularMethodology) and [Respiratory](@ref RespiratoryMethodology) systems, and it interacts with the [Energy](@ref EnergyMethodology) and [Drugs](@ref DrugsMethodology) systems. The tissue system handles the non-advective transport of substances between the intravascular and extravascular spaces, as well as the conversion of substance (including chemical conversion of species and clearance/excretion). The metabolic production and consumption of substances takes place in the tissue system, and the tissues generate substances that are produced in the organs by any process or mode.

System Design
=============

Background and Scope
--------------------
Groups of cells in the body which share a common embryonic origin can be described collectively as a tissue. In the classical organizational hierarchy of organisms, tissues are at the level directly below organs, meaning that groups of tissues interacting to perform a function are an organ. There are four types of tissue in the human body: epithelial, connective, muscle, and nervous tissue. In the engine, the term tissue refers to the extravascular space of an organ. In other words, 'tissue', is a collective term which generally refers to the parenchyma.

@anchor tissue-data-flow
Data Flow
---------
Like the other systems, the %Tissue system uses the execution structure described in @ref SystemMethodology.

### Preprocess
#### Produce Albumin
The liver produces albumin as part of normal function. The engine does not have a dedicated hepatic model; therefore, a flat rate of albumin production is estimated in Tissue. The rate has been specified as 0.15 mg/s, as found in @cite Jarnum1972plasma. At each time step, the mass is added to the liver extracellular compartment. Hepatic albumin production is non-functional in the current implementation as the substance does not transport out of the tissue compartment. Improvements to the albumin production and transport model are [planned](@ref tissue-future).

### Process

#### Calculate Metabolic Consumption and Production
Substance production and consumption is computed based on the metabolic rate and the respiratory quotient.

#### Calculate Pulmonary Capillary Substance Transport
Gases are transferred from the lungs (alveoli) to the pulmonary capillaries and vice versa during this calculation. This allows for the transport of oxygen into the cardiovascular system from the ambient air, providing the required substances for metabolism. By the same process, carbon dioxide waste is removed from the %Cardiovascular System and moves through the %Respiratory System into the ambient air. 

#### Calculate Diffusion
%Substances move from the vascular space into and out of the extravascular or tissue space for metabolism, waste removal, and/ or clearance. This functionality moves gases across the membrane between the vascular and extravascular spaces using one or more of several diffusion models, discussed below.
- Perfusion Limited Diffusion
- Instant Diffusion
- Simple Diffusion
- Facilitated Diffusion
- Active Transport

#### Calculate Vital Signs
In this method the tissue volumes are summed in order to compute total body water. Body system level data is also set in this method. In the future, this method will compute and set tissue substance concentrations and trigger concentration-based events such as fasciculation.

### Post Process
At this time the there are no postprecess steps in the tissue system. 

### Assessments
Assessments are data collected and packaged to resemble a report or analysis that might be ordered by a physician. No assessments are associated with the %Tissue system.

Features, Capabilities, and Dependencies
----------------------------------------
The %Tissue system is a low-resolution, mid-fidelity model of the tissues of the body. One of the primary functions of the %Tissue system is to control the transport of substances between the tissues and the blood. There are several transport models which help the %Tissue system perform that function. @figureref {TissueTransport} provides an overview of the extravascular space and the various modes of substance transport between the blood and the tissues. The %Tissue system also handles the conversion of substance (i.e. metabolic consumption and production).

<center>
@anchor tissue-fig2
<a href="./Images/Tissue/tissueTransport.png"><img src="./Images/Tissue/tissueTransport.png" width="500"></a>
<i>@figuredef {TissueTransport} The tissue compartment is partitioned into two distinct fluid spaces, and the non-fluid volume and mass are accounted for. There are several modes of transport between the spaces.</i>
</center><br>

### Bulk Flow and Advection
The movement of fluid between the intravascular and extravascular space is modeled using the @ref CircuitMethodology. @figureref {TissueCircuitExample} shows a representative circuit diagram. In most cases, each tissue circuit node is connected to one and only one cardiovascular circuit node. However, the gut tissue compartment is a lumped representation of the abdominal viscera organ tissues, and thus the large intestine, small intestine, and splanchnic vascular circuit nodes all connect to the gut tissue circuit node.

<center>
<a href="./Images/Tissue/TissueCircuitExample.png"><img src="./Images/Tissue/TissueCircuitExample.png" width="500"></a>
<i>@figuredef {TissueCircuitExample} The tissue compartment is partitioned into two distinct fluid spaces, and the non-fluid volume and mass are accounted for. There are several modes of transport between the spaces.</i>
</center><br>

The volume in the tissue compartment is partitioned into the extracellular and intracellular space, as shown in @figureref {TissueTransport}. The extracellular partition is connected to the circuit model, whereas the intercellular partition is seperate to allow for a non-linear control of the fluid flow dynamics. Although fluid moves according to the circuit model, there is no advective transport into the parenchyma. All substance transport into the tissue fluid space is simulated using one or more of the transport modes described below.

@anchor tissue-variability
### Patient Variability
The %Tissue system is heavily dependent on the patient configuration. Fluid volume distributions and parenchyma masses both depend heavily on the patient sex, height, weight, and body fat fraction. Transport properties are also affected by patient variability. For example, permeability coefficients are computed from membrane permeability and membrane surface area, where the surface area is a function of the tissue mass, which in turn is a function of the patient weight. A detailed discussion of patient configuration and variability is available in the @ref PatientMethodology report.

@anchor tissue-perfusionLimitedDiffusion
## Perfusion-Limited Diffusion
Perfusion-limited diffusion is a technique for describing drug kinetics in physiology-based pharmacokintic models. Partition coefficents are used to compute the amount of a drug crossing a membrane at a given perfusion rate. The partition coefficients are calculated based on the physical chemical properties of the drug, the tissue properties of the organ, and the blood properties. They represent a specific substance&rsquo;s affinity for moving across the blood-tissue partition. The engine uses this methodology to simulate drug diffusion, and details of the partition coefficient calculation can be found in the @ref DrugsMethodology. All current drugs in the engine use perfusion-limited diffusion as found in @cite khalil2011physiologically @cite huisinga2012modeling. In the [future](@ref drugs-future), permeability-limited diffusion could be used. @equationref {delta_mass} shows the calculation used to move mass from the vascular to the tissue and vice versa for perfusion-limited diffusion @cite khalil2011physiologically .

<center>
\f[\Delta M = Q_{T} * C_{V} - \frac{Q_{T} * C_{T}}{K_{P}} \f]
<i>@equationdef {delta_mass}</i>
</center><br>

Where <i>&Delta;M</i> is the change in mass due to diffusion, <i>Q<sub>T</sub></i> is the blood flow to the organ, <i>C<sub>V</sub></i> is the concentration of the drug in the organ vasculature, <i>C<sub>T</sub></i> is the concentration of the drug in the organ tissue, and <i>K<sub>P</sub></i> is the partition coefficient for the drug and organ. This calculation is performed for each drug or substance and each tissue organ/compartment.

@anchor tissue-diffusion
## Gradient Dependent Transport Processes

### Gas Exchange - Alveoli Transfer
At the alveoli-pulmonary capillary interface, oxygen diffuses from the alveoli into the pulmonary capillaries, while carbon dioxide diffuses from the pulmonary capillaries into the alveoli. In reality, gas exchange at the alveoli is a multi-step process in space, where gases dissolve into liquid according to Henry's law and diffuse through liquid and across membranes according to Fick's law. In the model, alveolar gas exchange is driven by the partial pressure differential between the pulmonary capillaries and the alveoli in a one-step process, as shown in @figureref {AlveolarGasExchange}. The partial pressures of each gas in the capillaries are calculated using @equationref {ppc}, while the partial pressures of each gas in the alveoli are calculated using @equationref {ppa}.

<center>
<a href="./Images/Tissue/AlveolarDiffusion.png"><img src="./Images/Tissue/AlveolarDiffusion.png" width="700"></a>
<i>@figuredef {AlveolarGasExchange} Alveolar gas exchange is a single-step, lumped-diffusion process driven by a partial pressure gradient, where the partial pressures are computed using @equationref {ppc} and @equationref {ppa}.</i>
</center><br>

<center>
\f[P_{P} = \frac{C}{d * C_{S}} \f]
<i>@equationdef {ppc}</i>
</center><br>

<center>
\f[P_{P} = P * V_{f} \f]
<i>@equationdef {ppa}</i>
</center><br>

Where, <i>P<sub>p</sub></i> is the partial pressure, *C* is the concentration, *d* is the density, <i>C<sub>s</sub></i> is the solubility coefficient, *P* is the total pressure, and <i>V<sub>f</sub></i> is the volume fraction.

The diffusion rate is calculated using @equationref {diffusion} @cite guyton2006medical . 

<center>
\f[\dot{D} = \frac{D_{co} * C_{D} * \Delta P_{P} * SA_{a}}{D_{d}} \f]
<i>@equationdef {diffusion}</i>
</center><br>

Where <i>D<sub>co</sub></i> is the diffusing capacity of oxygen, <i>C<sub>D</sub></i> is the relative diffusion coefficient, <i>&Delta;P<sub>p</sub></i> is the partial pressure differential between the alveoli and the capillaries, <i>SA<sub>a</sub></i> is the surface area of the alveoli, and <i>D<sub>d</sub></i> is the diffusion distance. The surface area of the alveoli for an individual patient is related to the standard alveoli surface area and the patient&rsquo;s total lung capacity. This calculation is shown in @equationref {SAa}.

<center>
\f[SA_{a} = \frac{TLC_{p}}{TLC_{s}} * SA_{as} \f]
<i>@equationdef {SAa}</i>
</center><br>

Where <i>TLC<sub>p</sub></i> is the total lung capacity of the patient, as specified in the patient file (@ref PatientData). <i>TLC<sub>s</sub></i> is the standard healthy total lung capacity of 5.8 L @cite guyton2006medical . The <i>SA<sub>as</sub></i> is standard alveoli surface area of 70 square meters @cite guyton2006medical. For more information about patient variability, please see the @ref PatientMethodology report.

The mass diffused at each time step is calculated using @equationref {Dm}. This mass is either added or removed from the pulmonary capillaries and the corresponding volume is either added or removed from the alveoli.

<center>
\f[D_{m} = \dot{D} * \Delta t * d \f]
<i>@equationdef {Dm}</i>
</center><br>

### Instant Diffusion
Some substances are able to diffuse across biological membranes at a rate that ensures concentration equilibrium within one engine time step. The instant diffusion model is included in the %Tissue system in order to simulate transport processes that fully evolve in a time period much smaller than the engine time step. All of the gases are transported by instant diffusion. 

### Simple Diffusion
Simple diffusion is an implementation of Fick's law in one dimension with a known constant distance. In this case, Fick's law can be described by @equationref {Jx}.

<center>
\f[J_{X} = P_{x} * \left([X]_{v} - [X]_{t} \right) \f]
<i>@equationdef {Jx}</i>
</center><br>
Where <i>J<sub>x</sub></i> is the mass flux (mass per area-time) of substance *X*, <i>[X]<sub>v,t</sub></i> is the concentration of substance X in compartment v (or t), and <i>P<sub>x</sub></i> is a proportionality constant defining the permeability. The flux is multiplied by an area to obtain a rate of mass transfer. It is incredibly difficult to experimentally determine the capillary surface area for a given tissue, and it may be impossible to experimentally determine the total cellular membrane surface area. Additionally, lumped tissue models can be difficult to delineate. In the engine, the capillary and cellular membrane surface areas are assumed to be proportional to the mass of a given organ or tissue group, such that the mass transfered in one time step (<i>D<sub>m</sub></i>) may be computed by @equationref {Dmass}, where *k* is the empirically-determined constant relating the tissue mass (<i>m<sub>t</sub></i>) to the surface area.

<center>
\f[ D_{m} = k * m_{t} * J_{X} * \Delta t \f]
<i>@equationdef {Dmass}</i>
</center><br>

### Facilitated Diffusion
Facilitated diffusion uses Michaelis-Menten kinetics to model the facilitated transport across a membrane. Note that this type of diffusion does not require energy and it is still a gradient-based transport mode. In contrast to simple diffusion, where substance flux can continue to increase with the concentration gradient, the flux is asymptotic in facilitated diffusion. The flux limit reflex a saturation of the membrane transporter mechanisms. However, at smaller concentration gradients, substance flux is higher in facilitated diffusion than with simple Fick's law diffusion. @figureref {FacilitatedDiffusion} demonstrates the difference in flux between facilitated and simple diffusion. The mass flux given by Michaelis-Menten kinetics is computed using @equationref {michaelis_menten}, where <i>J<sub>max</sub></i> is the maximum flux and <i>K<sub>m</sub></i> is the Michaelis constant.

<center>
\f[ J_{X} = \frac{\left([X]_{v} - [X]_{t} \right) * J_{max}}{K_{m} * \left([X]_{v} - [X]_{t} \right)} \f]
<i>@equationdef {michaelis_menten}</i>
</center><br>

<center>
<a href="./plots/Tissue/FluxVsGradient.jpg"><img src="./plots/Tissue/FluxVsGradient.jpg" width="900"></a>
<i>@figuredef {FacilitatedDiffusion} In simple diffusion based on Fick's law, the substance flux is directly proportional to the concentration gradient. There is no upper limit to transport. In contrast, the flux is asymptotic in facilitated diffusion, reflecting a saturation of transporters in the membrane. These two transport processes can work in concert.</i>
</center><br>

## Gradient Independent Transport Processes
### Active Transport
Active transport is a coarse model of the energy-requiring transport processes (e.g. the sodium-potassium pump). The active transport functionality is currently inactive while work continues on comprehensive substance handling. When complete, active transport will use energy (through feedback to consumption rates of energy-containing substances) to move substances across barriers.

@anchor tissue-metabolic-production
## Metabolic Production and Consumption
Metabolism is simulated by production and consumption of substances. The basis for the metabolic production and consumption calculations is the  non-protein respiratory quotient (RQ). This value is used to determine the fraction of the metabolic energy that is produced through carbohydrate (glucose) consumption. The curve is determined from data obtained from Gropper and Smith @cite gropper2013nutrition and is displayed in @figureref {RespiratoryQuotient}.

<center>
<a href="./plots/Tissue/Macronutrient_Consumption.jpg"><img src="./plots/Tissue/Macronutrient_Consumption.jpg" width="900"></a>
<i>@figuredef {RespiratoryQuotient} The Non-Protein %Respiratory Quotient displays the relationship between the fraction of the metabolism that is generated through carbohydrate metabolism vs. the fraction that is generated via fat metabolism. There is an inverse relationship between the fractions since the metabolic rate is entirely derived from glucose at a RQ of 1.</i>
</center><br>

The fraction of carbohydrates consumed determines the removal of glucose, with the remaining portion of the fraction determining the removal of tristearin. Glucose is removed in one of two pathways: aerobic metabolism or anaerobic metabolism. The ratio of aerobic to anaerobic metabolism is determined from an anaerobic weighting factor. This factor is defined as the current oxygen partial pressure in the tissue over a resting value of 40 mmHg @cite carreau2011oxygen. The anaerobic weight is shown in @equationref {wt}.

<center>
\f[w(t) = \frac{P_{O_{2}}(t)}{P_{O_{2,rest}}} \f]
<i>@equationdef {wt}</i>
</center><br>
After the fractions of the metabolism have been defined, the exact consumption rates can be determined from molar ratios of nutrient input to ATP (energy) output. @tableref {TissueMolarRatios} shows the molar input to output ratios.
<br><center>
*@tabledef {TissueMolarRatios} The molar ratio of nutrient to output of ATP @cite gropper2013nutrition. This gives ratios of the molar amount of each nutrient required to the moles of ATP produced*
</center>
|Molar Ratio                              		|Value                     |
|------------------------                     	|------------------------  |
|Glucose To ATP                           		|1/38                      |
|Glucose To Lactic Acid                  		|1/2                       |
|Oxygen To ATP from Glucose Consumption         |6/38                      |
|Carbon Dioxide To ATP from Glucose Consumption |6/38                      |
|Oxygen To ATP from Lipid Consumption           |163/768                   |
|Carbon Dioxide To ATP from Lipid Consumption   |114/768                   |
|Lactate To ATP                                 |1/36                      |
|Acetoacetate To ATP                            |1/24                      |

The substance to ATP ratios are used to determine the consumption and production rates in the tissues, given in units of moles per time in @tableref {TissueConsumptionEquations}. 
<br><center>
*@tabledef {TissueConsumptionEquations} The equations for nutrient and gas consumption/production are displayed for the following metabolic substances: glucose, lipids, acetoacetic acid,
lactic acid, oxygen, and carbon dioxide.*
</center>
| Substance | Consumption | Production | Tissues |
| :-------: | :---------: | :--------: | :-----: |
| Glucose | \f[ F_{g}*\left(w_{O_{2}}*\frac{ \dot{M}_{ATP}}{38} + \left(1-w_{O_{2}} \right) * \frac{ \dot{M}_{ATP}}{2} \right) \f] | N/A | All |
| Lipid | \f[ \left(1-F_{g} \right) \left( \frac{2}{768} \right) \dot{M}_{ATP} \f] | N/A | All |
| Acetoacetate | \f[ \left( \frac{1}{24} \right) \dot{M}_{ATP} \f] | \f[ \dot{M}_{ketone} = \dot{M}_{ketone,base} + \left(1-F_{g} \right) \dot{M}_{ketone,max} \f] | Production: Liver <br> Consumption: Myocardium, Brain, Muscle |
| Lactate | \f[ \left( \frac{1}{36} \right) \dot{M}_{ATP} \f] | \f[ F_{g} * \left(1-w_{O_{2}} \right) \dot{M}_{ATP} \f] | Production: All <br> Consumption: Myocardium, Brain |
| Oxygen | \f[ F_{g} w_{O_{2}} \frac{6}{38} \dot{M}_{ATP} + \left(1-F_{g} \right) \frac{163}{768} \dot{M}_{ATP} \f] | N/A | All |
| Carbon Dioxide | N/A | \f[ F_{g} w_{O_{2}} \frac{6}{38} \dot{M}_{ATP} + \left(1-F_{g} \right) \frac{114}{768} \dot{M}_{ATP} \f] | All |

Assumptions and Limitations
---------------------------
Proteins are large molecules which take up space. About 7% of plasma volume is due to proteins. Proteins also have a net negative charge. in reality, diffusion depends on the elctrochemical gradient, not just the chemical gradient. With the exception of the perfusion-limited diffusion model, the diffusion models do not account for the entire elecrochemical gradient or the volume of the protein in the plasma (i.e. no "plasma water").

The diffusional exchange of water between the capillaries and extravascular space amounts to as much as 80,000 liters per day. Convective capillary exchange is much less, on the order of 16 liters per day. The diffusional exchange of water is not modeled in the engine.

Conditions
----------

### Dehydration

In the dehydration condition model, a severity value is utilized to initialize patients with various homeostatic levels/severities of dehydration. This model simulates nearly isotonic dehydration, typically resulting from excessive sweating. The process is carried out by iterating through tissue vasculature, intracellular, and extracellular spaces, removing a consistent fraction of fluid from each. Additionally, the removal of substances mimics those lost through perspiration. While the mineral content in sweat varies, the model applies generally accepted concentrations:

Electrolytes:
 - Sodium: 1.0 g/L (0.46-1.84 g/L - most abundant, higher levels with more intense exercise)
 - Chloride: 1.5 g/L (0.71-2.84 g/L - balances sodium concentration)
 - Potassium: 0.2 g/L (0.16-0.39 g/L - concentrations decreasing during prolonged exercise)
 - Calcium: 0.02 g/L (0-0.12 g/L - dropping significantly with increased sweat rate)
Other solutes:
 - Lactate: 0.01 g/L (0-0.02 g/L - increases with exercise intensity and reflects muscle energy metabolism)
 - Urea: 0.003 g/L (0.002-0.01 g/L - waste product of protein breakdown, generally higher than in blood plasma)

For severity mapping, dehydration categories are defined based on the fraction of body weight lost @cite gellert2015signs :
 - Imminent: 0.22-1% of body weight
 - Mild: 1-2% of body weight
 - Moderate: 2-5% of body weight
 - Severe: 5-10% of body weight
 - Extreme: > 10% of body weight
 - Fatal: > 15% of body weight

These values were mapped to corresponding severities to derive a best-fit equation for total fluid loss, given a specific severity input. @figureref {DehydrationSeverity} illustrates the applied equation in the model.

<center>
<a href="./Images/Tissue/DehydrationSeverityMapping.png"><img src="./Images/Tissue/DehydrationSeverityMapping.png" width="500"></a>

<i>@figuredef {DehydrationSeverity} The dehydration severity mapping.</i>
</center><br>

Special attention is given to fluid removal from the cardiovascular and tissue circuits, ensuring accurate handling of compliances due to their temporal nature. Pressure values from the previous timestep are adjusted to align with the volume change, maintaining the same pressure-volume relationship as if the fluid loss occurred over an extended period.

Metabolic consumption and production vary during dehydration due to reduced tissue perfusion from decreased blood volumes. In the model, this is represented by adjusting the local ATP use rate for each tissue compartment, based on the blood volume reduction relative to a healthy patient. This leads to increased CO2 production, ultimately causing vital sign changes through chemoreceptor feedback.

For more information on the application of the dehydration model, see the @ref EnergyMethodology and @ref NervousMethodology documentation.


Actions
-------

@anchor tissue-burn
### Thermal Burn
The %Tissue system models the acute physiologic response to thermal burn injury. A burn is applied with the thermal burn action, which carries a list of burn wounds. Each wound is assigned to one of the body-surface compartments defined by the Lund-Browder chart and specifies the affected surface area (as either a fraction of that compartment's surface or an absolute area) and a severity. Severity represents burn depth on a 0 to 1 scale, where 0.3 corresponds to a superficial (1st-degree) burn, 0.6 to a partial-thickness (2nd-degree) burn, and 0.9 to a full-thickness (3rd-degree) burn. The thermal burn model currently represents acute thermal burns only and is intended to support real-time simulation for up to 24 hours post-injury; inhalation injury, chemical, electrical, and radiation burns are not modeled, and only adult patients are supported.

The burn is processed each time step. For each affected compartment, the burned area fraction is taken directly when provided as a fraction, or computed from an absolute area as the area divided by the compartment's total surface area (clamped to the range 0 to 1, using the patient's body surface area). Each compartment's contribution to the total body surface area (TBSA) affected is the product of its burned fraction and its adult Lund-Browder surface area fraction (@tableref {TissueBurnCompartments}), and these contributions are summed to yield the total TBSA affected.

<br><center>
*@tabledef {TissueBurnCompartments} Adult Lund-Browder surface area fractions used to weight each body-surface compartment when aggregating a burn injury.*
</center>

| Compartment | Surface Area Fraction |
| :---- | :----: |
| Head | 7.0% |
| Neck | 2.0% |
| Anterior Trunk | 13.0% |
| Posterior Trunk | 13.0% |
| Right Upper Arm | 4.0% |
| Left Upper Arm | 4.0% |
| Right Lower Arm | 3.0% |
| Left Lower Arm | 3.0% |
| Right Hand | 2.5% |
| Left Hand | 2.5% |
| Right Buttock | 2.5% |
| Left Buttock | 2.5% |
| Genitalia | 1.0% |
| Right Thigh | 9.5% |
| Left Thigh | 9.5% |
| Right Leg | 7.0% |
| Left Leg | 7.0% |
| Right Foot | 3.5% |
| Left Foot | 3.5% |

Burn depth determines which tissue layers are involved: superficial burns (severity &le; 0.3) affect skin only, partial-thickness burns (0.3 < severity &le; 0.6) affect skin and fat, and full-thickness burns (severity > 0.6) affect skin, fat, and muscle. To keep the transition between depths continuous, the fat layer involvement ramps linearly from 0 at severity 0.3 to 1 at 0.6, and the muscle layer involvement ramps from 0 at 0.6 to 1 at 1.0; the skin layer is always fully involved. The burn effect on each tissue layer is accumulated across all compartments as the sum of the product of each compartment's TBSA contribution, its severity, and the layer involvement fraction. The accumulated skin burn effect is reported back to the action as the total weighted severity, an area-weighted severity that serves as the primary scalar driving systemic effects.

For each involved tissue layer, a severity-scaled modifier is applied to the corresponding tissue circuit paths. Letting <i>E</i> be the (clamped) burn effect for the layer and <i>m</i> the maximum modifier factor (currently 20), the applied scaling is <i>k</i> = 1 + (<i>m</i> - 1)<i>E</i>. This scaling models the two principal local effects of burn injury, consistent with the increased microvascular permeability and edema described in the burn literature @cite jeschke2020primer @cite rowan2015burn.
- <b>Increased capillary permeability (vascular leak)</b>: the resistance governing vascular-to-tissue fluid exchange is decreased (divided by <i>k</i>), allowing more fluid to move into the interstitium.
- <b>Edema formation</b>: the tissue compliance is increased (multiplied by <i>k</i>), allowing the burned tissue to hold more fluid (swelling).

These modifiers are applied to the Skin, Fat, and Muscle tissue compartments, producing a persistent, spatially heterogeneous injury field. The thermal burn action reports two engine-computed outputs: the total body surface area affected and the total weighted severity. Because the injury specification is decoupled from the physiologic response, the same burn state is also consumed by the @ref EnergyMethodology to drive a hypermetabolic response and reduced skin thermal capacitance. Downstream effects such as cardiac compensation for fluid shifts, decreased renal perfusion, and altered oxygen delivery and thermoregulation then emerge from the engine's existing interactions among the @ref CardiovascularMethodology, @ref RenalMethodology, @ref RespiratoryMethodology, and @ref EnergyMethodology rather than from burn-specific logic in those systems.

### Other System Actions
Other system actions can affect the diffusion properties or other transports by modifying the diffusion surface area. An example of this is found in the @ref RespiratoryMethodology for pneumonia. As the alveoli fill with fluid, they are unable to participate in gas exchange. This reduces the alveoli surface area, which leads to a reduction of available oxygen in the @ref CardiovascularSystem and the @ref EnergySystem. 

Events
------

- Mild Dehydration: A loss of more fluid than is taken in (More than 3% loss of healthy/initial fluid mass)
- Moderate Dehydration: A loss of more fluid than is taken in (More than 5% loss of healthy/initial fluid mass)
- Severe Dehydration: A loss of more fluid than is taken in (More than 10% loss of healthy/initial fluid mass)
- Hyponatremia: Serum sodium concentration (i.e., blood plasma) < 135 mEq/L
- Hypernatremia: Serum sodium concentration (i.e, blood plasma) > 145 mEq/L
- Fasciculation: Event currently inactive while substance handling is improved

Results and Conclusions
=======================

Verification
-------------
%Verification of the diffusion methods is achieved through several units tests. One of the simple diffusion unit tests was used to generate data for @figureref {DiffusionValidation}. The figure shows the time-evolution of the concentrations of four different compartments. @tableref {TissueDiffusionInitialConditions} shows the initial conditions. Note that the units are arbitrary, thus not shown. The red, blue, and green compartment all share a boundary with the yellow compartment, but not with each other.
<br><center>
*@tabledef {TissueDiffusionInitialConditions} Initial conditions for a four compartment simple diffusion unit test.*
</center>
| Compartment | Volume | Mass | Concentration |
| ----------- | ------ | ---- | ------------- |
| Red         | 50.0   | 2.0  | 0.04          |
| Blue        | 10.0   | 2.5  | 0.20          |
| Green       | 20.0   | 10   | 0.50          |
| Yellow      | 50.0   | 0.0  | 0.00          |

<center>
<a href="./plots/Tissue/ConcentrationEquilibration.jpg"><img src="./plots/Tissue/ConcentrationEquilibration.jpg" width="900"></a>

<i>@figuredef {DiffusionValidation} Four compartments start with different concentrations which equilibrate after some time. Initial conditions are shown in @tableref {TissueDiffusionInitialConditions} above.</i>
</center><br>

Validation - Resting Physiologic State
--------------------------------------
The tissue system volumes are validated using data from @cite valentin2002icrp.  

<br><center>
*@tabledef {TissueSystemValidation} Validation of the resting physiologic state comparison of system-level outputs from the engine to referenced values. System-level outputs show favorable agreement with validation data.*
</center>

<b>Standard Male</b>

@insert ./validation/tables/Patients/Tissue-StandardMaleValidationTable.md

<b>Standard Female</b>

@insert ./validation/tables/Patients/Tissue-StandardFemaleValidationTable.md

<br><center>
*@tabledef {TissueCompartmentValidation} Validation of the resting physiologic state comparison of compartment-level outputs from the engine to referenced values. The compartments are currently validated on a flow/volume basis. Flows and most of the volumes show good agreement with validation values.*
</center>

<b>Standard Male</b>

@insert ./validation/tables/Patients/TissueCompartments-StandardMaleValidationTable.md

<b>Standard Female</b>

@insert ./validation/tables/Patients/TissueCompartments-StandardFemaleValidationTable.md

More validation of this system can be found in the system outputs of all other systems, e.g., the oxygen and carbon dioxide saturation, the blood pH, and the bicarbonate concentration values are found in the @ref BloodChemistryMethodology and the alveoli oxygen and carbon dioxide partial pressures are found in the @ref RespiratoryMethodology.

Validation - Actions and Conditions
-----------------------

@insert ./validation/markdown/Dehydration/Dehydration.md

### Thermal Burn
Burns were validated by applying mild, moderate, and severe whole-body burn configurations and comparing the resulting systemic response (metabolic load, thermal stress, and hemodynamic trends) against published empirical trends at approximately one hour post-injury. The validation focuses on qualitative agreement in the direction and relative magnitude of the systemic response as burn severity increases, rather than exact patient matching. Additional scenarios exercise fluid resuscitation at differing rates.

@insert ./validation/markdown/Burn/Burn.md

@anchor tissue-future
Future Work
===========
Coming Soon
-----------
- Improved blood glucose and blood triglyceride dynamic model
- Albumin transport model to affect blood albumin concentration based on hepatic production

Recommended Improvements
------------------------
- Permeability-limited diffusion model
- Endogenous carbon monoxide production

Appendices
==========

Data Model Implementation
-------------------------
@ref TissueSystemTable "Tissue"

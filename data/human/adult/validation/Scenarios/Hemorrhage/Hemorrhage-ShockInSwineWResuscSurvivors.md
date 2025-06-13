\anchor HemorrhageShockInSwineWResuscSurvivors
## HemorrhageShockInSwineWResuscitationSurvivors

### Description

Replicating the experiment in Soller et al for the group of survivor swine. Swine were given a controlled bleed for 15 minutes at a rate of 24 ml/kg. The controlled bleed was stopped and a spleen injury was applied for an uncontrolled bleed. After 15 additional minutes, fluids were given (assuming saline) to maintain mAP at 65 mmHg (measured MAP was not 65 throughout study). Measurements were taken at 0 minutes (end of uncontrolled hemorrhage), 15 minutes, 60 minutes and 120 minutes. The amount of blood lost and the amount of fluid given was also recorded at these intervals allowing us to replicate the experiment. 

[This is a link to Sollet, et al.](https://journals.lww.com/shockjournal/fulltext/2015/08001/Comparison_of_Noninvasive_pH_and_Blood_Lactate_as.14.aspx)

### Segment Validation

#### Segment 1

Initiate a controlled hemorrhage corresponding to 24 mL/kg for a 59 kg female pig. 59kg*24 ml/kg = 1416 ml -> / 15 min = 94.4 ml/min. This was distributed across the femoral artery and the vena cava.
Simulate for 15 minutes.

<center>
<i>Table 1. Data request validation results for Segment 1.</i>
</center>

| Property Name                       | Validation                                | Engine Value | Percent Error                       | Percent Change | Notes  |
| :---------------------------------- | :---------------------------------------- | :----------- | :---------------------------------- | :------------- | :----- |
| HeartRate(1/min)                    | EqualTo (102) @cite soller2014comparison  | 123.6        | <span class="warning">2E+01%</span> | &nbsp;         | &nbsp; |
| MeanArterialPressure(mmHg)          | EqualTo (67) @cite soller2014comparison   | 56.25        | <span class="warning">2E+01%</span> | &nbsp;         | &nbsp; |
| BloodVolume(mL)                     | EqualTo (2800) @cite soller2014comparison | 2810         | <span class="success">0.4%</span>   | &nbsp;         | &nbsp; |
| CardiacOutput(mL/min)               | EqualTo (4300) @cite soller2014comparison | 2284         | <span class="danger">6E+01%</span>  | &nbsp;         | &nbsp; |
| Hemoglobin-BloodConcentration(g/dL) | EqualTo (9.8) @cite soller2014comparison  | 13.77        | <span class="danger">3E+01%</span>  | &nbsp;         | &nbsp; |
| TotalHemorrhagedVolume(mL)          | EqualTo (1400) @cite soller2014comparison | 1416         | <span class="success">1%</span>     | &nbsp;         | &nbsp; |
| BloodPH                             | EqualTo (7.32) @cite soller2014comparison | 7.433        | <span class="success">2%</span>     | &nbsp;         | &nbsp; |
| VenaCava-Lactate-Molarity(mmol/L)   | EqualTo (2.2) @cite soller2014comparison  | 1.617        | <span class="danger">3E+01%</span>  | &nbsp;         | &nbsp; |

@refitem HemorrhageShockInSwineWResuscSurvivors "Hemorrhagic Shock in Swine with Resuscitation - Survivors"

@htmlonly
<center>
<table border="0">
<tr>
    <td colspan="2"><a href="./plots/Hemorrhage/ShockInSwineWResuscSurvivors-vitals_monitor_1.jpg"><img src="./plots/Hemorrhage/ShockInSwineWResuscSurvivors-vitals_monitor_1.jpg" width="1100"></a></td>
</tr>
</table>
<br>
</center>
@endhtmlonly
<center>
<i>Figure 1. Vitals monitor for Segment 1.</i>
</center><br>

#### Segment 2

Stop the controlled hemorrhages.
Stop the controlled hemorrhages.
Initiate an uncontrolled spleen hemorrhage corresponding to 6 mL/kg for a 59 kg female pig. 59kg*6 ml/kg = 350ml -> / 15 min = 24 ml/min
Simulate for 15 minutes.

<center>
<i>Table 2. Data request validation results for Segment 2.</i>
</center>

| Property Name                       | Validation                                           | Engine Value | Percent Error                      | Percent Change | Notes  |
| :---------------------------------- | :--------------------------------------------------- | :----------- | :--------------------------------- | :------------- | :----- |
| HeartRate(1/min)                    | EqualTo Segment 1 (229.9) @cite soller2014comparison | 124.9        | <span class="danger">6E+01%</span> | &nbsp;         | &nbsp; |
| MeanArterialPressure(mmHg)          | EqualTo Segment 1 (30.93) @cite soller2014comparison | 42.98        | <span class="danger">3E+01%</span> | &nbsp;         | &nbsp; |
| BloodVolume(mL)                     | EqualTo (2450) @cite soller2014comparison            | 2463         | <span class="success">0.5%</span>  | &nbsp;         | &nbsp; |
| CardiacOutput(mL/min)               | EqualTo Segment 1 (890.8) @cite soller2014comparison | 1881         | <span class="danger">7E+01%</span> | &nbsp;         | &nbsp; |
| Hemoglobin-BloodConcentration(g/dL) | EqualTo Segment 1 (13.91) @cite soller2014comparison | 13.71        | <span class="success">1%</span>    | &nbsp;         | &nbsp; |
| TotalHemorrhagedVolume(mL)          | EqualTo (1750) @cite soller2014comparison            | 1776         | <span class="success">1%</span>    | &nbsp;         | &nbsp; |
| BloodPH                             | EqualTo Segment 1 (7.299) @cite soller2014comparison | 7.42         | <span class="warning">2%</span>    | &nbsp;         | &nbsp; |
| VenaCava-Lactate-Molarity(mmol/L)   | EqualTo Segment 1 (3.306) @cite soller2014comparison | 2.022        | <span class="danger">5E+01%</span> | &nbsp;         | &nbsp; |

@htmlonly
<center>
<table border="0">
<tr>
    <td colspan="2"><a href="./plots/Hemorrhage/ShockInSwineWResuscSurvivors-vitals_monitor_2.jpg"><img src="./plots/Hemorrhage/ShockInSwineWResuscSurvivors-vitals_monitor_2.jpg" width="1100"></a></td>
</tr>
</table>
<br>
</center>
@endhtmlonly
<center>
<i>Figure 2. Vitals monitor for Segment 2.</i>
</center><br>


#### Segment 3

Continue the uncontrolled hemorrhage corresponding to 4 mL/kg for a 59 kg female pig. 59kg*4 ml/kg = 236ml -> / 45 min = 5.2 ml/min
Initiate fluid resuscitation corresponding to 16 mL/kg for a 59 kg female pig. 59kg*16 ml/kg = 944ml -> / 45 min = 21 ml/min.
Simulate for 45 minutes.

<center>
<i>Table 3. Data request validation results for Segment 3.</i>
</center>

| Property Name                       | Validation                                           | Engine Value | Percent Error                       | Percent Change | Notes  |
| :---------------------------------- | :--------------------------------------------------- | :----------- | :---------------------------------- | :------------- | :----- |
| HeartRate(1/min)                    | EqualTo Segment 2 (129.9) @cite soller2014comparison | 66.84        | <span class="danger">6E+01%</span>  | &nbsp;         | &nbsp; |
| MeanArterialPressure(mmHg)          | EqualTo Segment 2 (64.04) @cite soller2014comparison | 59.58        | <span class="success">7%</span>     | &nbsp;         | &nbsp; |
| BloodVolume(mL)                     | EqualTo (2214) @cite soller2014comparison            | 2737         | <span class="warning">2E+01%</span> | &nbsp;         | &nbsp; |
| CardiacOutput(mL/min)               | EqualTo Segment 2 (2690) @cite soller2014comparison  | 3368         | <span class="warning">2E+01%</span> | &nbsp;         | &nbsp; |
| Hemoglobin-BloodConcentration(g/dL) | EqualTo Segment 2 (10.39) @cite soller2014comparison | 11.86        | <span class="warning">1E+01%</span> | &nbsp;         | &nbsp; |
| TotalHemorrhagedVolume(mL)          | EqualTo (1636) @cite soller2014comparison            | 2010         | <span class="warning">2E+01%</span> | &nbsp;         | &nbsp; |
| BloodPH                             | EqualTo Segment 2 (7.544) @cite soller2014comparison | 7.418        | <span class="warning">2%</span>     | &nbsp;         | &nbsp; |
| VenaCava-Lactate-Molarity(mmol/L)   | EqualTo Segment 2 (2.204) @cite soller2014comparison | 2.378        | <span class="success">8%</span>     | &nbsp;         | &nbsp; |

@htmlonly
<center>
<table border="0">
<tr>
    <td colspan="2"><a href="./plots/Hemorrhage/ShockInSwineWResuscSurvivors-vitals_monitor_3.jpg"><img src="./plots/Hemorrhage/ShockInSwineWResuscSurvivors-vitals_monitor_3.jpg" width="1100"></a></td>
</tr>
</table>
<br>
</center>
@endhtmlonly
<center>
<i>Figure 3. Vitals monitor for Segment 3.</i>
</center><br>

### Scenario Output Plots

@htmlonly
<center>
<table border="0">
<tr>
    <td><a href="./plots/Hemorrhage/ShockInSwineWResuscSurvivors_MAP.jpg"><img src="./plots/Hemorrhage/ShockInSwineWResuscSurvivors_MAP.jpg" width="550"></a></td>
    <td><a href="./plots/Hemorrhage/ShockInSwineWResuscSurvivors_HR.jpg"><img src="./plots/Hemorrhage/ShockInSwineWResuscSurvivors_HR.jpg" width="550"></a></td>
</tr>
<tr>
    <td><a href="./plots/Hemorrhage/ShockInSwinResuscitation_Lactate.jpg"><img src="./plots/Hemorrhage/ShockInSwineWResuscSurvivors_Lactate.jpg" width="550"></a></td>
    <td><a href="./plots/Hemorrhage/ShockInSwineWResuscSurvivors_pH.jpg"><img src="./plots/Hemorrhage/ShockInSwineWResuscSurvivors_pH.jpg" width="550"></a></td>
</tr>
<tr>
    <td><a href="./plots/Hemorrhage/ShockInSwineWResuscSurvivors_CO.jpg"><img src="./plots/Hemorrhage/ShockInSwineWResuscSurvivors_CO.jpg" width="550"></a></td>
    <td><a href="./plots/Hemorrhage/ShockInSwineWResuscSurvivors_Hgb.jpg"><img src="./plots/Hemorrhage/ShockInSwineWResuscSurvivors_Hgb.jpg" width="550"></a></td>
</tr>
<tr>
    <td><a href="./plots/Hemorrhage/ShockInSwineWResuscSurvivors_BL.jpg"><img src="./plots/Hemorrhage/ShockInSwineWResuscSurvivors_BL.jpg" width="550"></a></td>
    <td><a href="./plots/Hemorrhage/ShockInSwineWResuscSurvivors_BV.jpg"><img src="./plots/Hemorrhage/ShockInSwineWResuscSurvivors_BV.jpg" width="550"></a></td>
</tr>


</table>
<br>
</center>
@endhtmlonly
<center>
<i>Figure 4. Select outputs from the scenario.</i>
</center><br>
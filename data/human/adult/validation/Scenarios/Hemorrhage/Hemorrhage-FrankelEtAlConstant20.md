\anchor HemorrhageFrankelEtAlConstant20
## HemorrhageFrankelEtAlConstant20

### Description

In Frankel, et al. 30 mL/kg (43% blood loss) of venous blood was removed from the pig to produce shock (defined by MAP of 20 mmHg). Shock was defined as maintaining MAP at less than 20mmHg for an hour. Resustitation was then started using Ringer's Lactate and whole blood with a ratio of 2:1 (28ml/kg Ringer's, then 14 ml/kg whole blood) to reach and mantain a MAP of 60mmHg for 120 minutes. The goal of this scenario was a constant hemorrhage rate over 20 minutes (3.0mL/kg/min).  

To replicate this, 43% blood loss in the standard female is approximately 1800 mL or 30.5 mL/kg. This is close enough to 30ml/kg. 

[This is a link to Frankel, et al.](https://www.sciencedirect.com/science/article/abs/pii/S0022480407000406)

### Segment Validation

#### Segment 1

<center>
<i>Table 1. Data request validation results for Segment 1.</i>
</center>

| Property Name                     | Validation                                  | Engine Value | Percent Error                       | Percent Change | Notes  |
| :-------------------------------- | :------------------------------------------ | :----------- | :---------------------------------- | :------------- | :----- |
| HeartRate(1/min)                  | EqualTo (101) @cite frankel2007physiologic  | 72.02        | <span class="danger">3E+01%</span>  | &nbsp;         | &nbsp; |
| MeanArterialPressure(mmHg)        | EqualTo (75) @cite frankel2007physiologic   | 95.15        | <span class="warning">2E+01%</span> | &nbsp;         | &nbsp; |
| Lactate-BloodConcentration(mg/dL) | EqualTo (20) @cite frankel2007physiologic   | 14.69        | <span class="danger">3E+01%</span>  | &nbsp;         | &nbsp; |
| BloodVolume(mL)                   | EqualTo (2412) @cite frankel2007physiologic | 4178         | <span class="danger">5E+01%</span>  | &nbsp;         | &nbsp; |
| TotalHemorrhagedVolume(mL)        | EqualTo (1770) @cite frankel2007physiologic | 0            | <span class="danger">2E+02%</span>  | &nbsp;         | &nbsp; |

@htmlonly
<center>
<table border="0">
<tr>
    <td colspan="2"><a href="./plots/Hemorrhage/FrankelEtAlConstant20-vitals_monitor_1.jpg"><img src="./plots/Hemorrhage/FrankelEtAlConstant20-vitals_monitor_1.jpg" width="1100"></a></td>
</tr>
</table>
<br>
</center>
@endhtmlonly
<center>
<i>Figure 1. Vitals monitor for Segment 1.</i>
</center><br>

#### Segment 2

Initiate a controlled hemorrhage corresponding to 30 mL/kg for a 59 kg female. 59kg*30 ml/kg = 1770 ml -> / 20 min = 88.5 ml/min. This was pulled from the vena cava.
Simulate for 20 minutes.

<center>
<i>Table 2. Data request validation results for Segment 2.</i>
</center>

| Property Name                     | Validation                                             | Engine Value | Percent Error                       | Percent Change | Notes  |
| :-------------------------------- | :----------------------------------------------------- | :----------- | :---------------------------------- | :------------- | :----- |
| HeartRate(1/min)                  | EqualTo Segment 1 (85.7) @cite frankel2007physiologic  | 125.8        | <span class="danger">4E+01%</span>  | &nbsp;         | &nbsp; |
| MeanArterialPressure(mmHg)        | EqualTo Segment 1 (25.69) @cite frankel2007physiologic | 42.08        | <span class="danger">5E+01%</span>  | &nbsp;         | &nbsp; |
| Lactate-BloodConcentration(mg/dL) | EqualTo Segment 1 (47.74) @cite frankel2007physiologic | 16.49        | <span class="danger">1E+02%</span>  | &nbsp;         | &nbsp; |
| BloodVolume(mL)                   | EqualTo (2412) @cite frankel2007physiologic            | 2466         | <span class="success">2%</span>     | &nbsp;         | &nbsp; |
| TotalHemorrhagedVolume(mL)        | EqualTo (1770) @cite frankel2007physiologic            | 1770         | <span class="success">0.002%</span> | &nbsp;         | &nbsp; |

@htmlonly
<center>
<table border="0">
<tr>
    <td colspan="2"><a href="./plots/Hemorrhage/FrankelEtAlConstant20-vitals_monitor_2.jpg"><img src="./plots/Hemorrhage/FrankelEtAlConstant20-vitals_monitor_2.jpg" width="1100"></a></td>
</tr>
</table>
<br>
</center>
@endhtmlonly
<center>
<i>Figure 2. Vitals monitor for Segment 2.</i>
</center><br>


#### Segment 3

Stop the controlled hemorrhages.
Simulate for 40 minutes.

<center>
<i>Table 3. Data request validation results for Segment 3.</i>
</center>

| Property Name                     | Validation                                             | Engine Value | Percent Error                       | Percent Change | Notes  |
| :-------------------------------- | :----------------------------------------------------- | :----------- | :---------------------------------- | :------------- | :----- |
| HeartRate(1/min)                  | EqualTo Segment 2 (125.8) @cite frankel2007physiologic | 98.22        | <span class="warning">2E+01%</span> | &nbsp;         | &nbsp; |
| MeanArterialPressure(mmHg)        | EqualTo Segment 2 (42.08) @cite frankel2007physiologic | 66.21        | <span class="danger">4E+01%</span>  | &nbsp;         | &nbsp; |
| Lactate-BloodConcentration(mg/dL) | EqualTo Segment 2 (16.49) @cite frankel2007physiologic | 23.84        | <span class="danger">4E+01%</span>  | &nbsp;         | &nbsp; |
| BloodVolume(mL)                   | EqualTo (2412) @cite frankel2007physiologic            | 2474         | <span class="success">3%</span>     | &nbsp;         | &nbsp; |
| TotalHemorrhagedVolume(mL)        | EqualTo (1770) @cite frankel2007physiologic            | 1770         | <span class="success">0.002%</span> | &nbsp;         | &nbsp; |

@htmlonly
<center>
<table border="0">
<tr>
    <td colspan="2"><a href="./plots/Hemorrhage/FrankelEtAlConstant20-vitals_monitor_3.jpg"><img src="./plots/Hemorrhage/FrankelEtAlConstant20-vitals_monitor_3.jpg" width="1100"></a></td>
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
    <td><a href="./plots/Hemorrhage/FrankelEtAlConstant20_MAP.jpg"><img src="./plots/Hemorrhage/FrankelEtAlConstant20_MAP.jpg" width="550"></a></td>
    <td><a href="./plots/Hemorrhage/FrankelEtAlConstant20_HR.jpg"><img src="./plots/Hemorrhage/FrankelEtAlConstant20_HR.jpg" width="550"></a></td>
</tr>
<tr>
    <td><a href="./plots/Hemorrhage/FrankelEtAlConstant20_Lactate.jpg"><img src="./plots/Hemorrhage/FrankelEtAlConstant20_Lactate.jpg" width="550"></a></td>
<tr>
    <td><a href="./plots/Hemorrhage/FrankelEtAlConstant20_BL.jpg"><img src="./plots/Hemorrhage/FrankelEtAlConstant20_BL.jpg" width="550"></a></td>
    <td><a href="./plots/Hemorrhage/FrankelEtAlConstant20_BV.jpg"><img src="./plots/Hemorrhage/FrankelEtAlConstant20_BV.jpg" width="550"></a></td>
</tr>

</table>
<br>
</center>
@endhtmlonly
<center>
<i>Figure 4. Select outputs from the scenario.</i>
</center><br>
/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

package com.kitware.pulse.cdm.system.equipment.extracorporeal_membrane_oxygenation_device;

import com.kitware.pulse.cdm.properties.*;
import com.kitware.pulse.cdm.system.equipment.SEEquipment;

public class SEExtracorporealMembraneOxygenationDevice implements SEEquipment
{
  protected SEScalarVolume        bagVolume;
  protected SEScalarVolumePerTime bloodFlow;
  protected SEScalarPressure      drainagePressure;
  protected SEScalarMassPerVolume hemoglobinConcentration;
  protected SEScalar0To1          inletOxygenSaturation;
  protected SEScalarPressure      inletPressure;
  protected SEScalarPressure      hydraulicTransmembranePressureGradient;
  protected SEScalarVolumePerTime membraneLungOxygenContribution;
  protected SEScalarVolumePerTime membraneLungCarbonDioxideContribution;
  protected SEScalar0To1          outletOxygenSaturation;
  protected SEScalarPressure      outletPressure;
  protected SEScalarVolumePerTime sweepGasFlow;
  protected SEScalarPressure      transmembranePressureGradient;
  
  protected SEExtracorporealMembraneOxygenationDeviceSettings settings;

  public SEExtracorporealMembraneOxygenationDevice()
  {
    bagVolume = null;
    bloodFlow = null;
    drainagePressure = null;
    hemoglobinConcentration = null;
    inletOxygenSaturation = null;
    inletPressure = null;
    hydraulicTransmembranePressureGradient = null;
    membraneLungOxygenContribution = null;
    membraneLungCarbonDioxideContribution = null;
    outletOxygenSaturation = null;
    outletPressure = null;
    sweepGasFlow = null;
    transmembranePressureGradient = null;
    
    settings = null;
  }

  @Override
  public void clear()
  {
    if (bagVolume != null)
      bagVolume.invalidate();
    if (bloodFlow != null)
      bloodFlow.invalidate();
    if (drainagePressure != null)
      drainagePressure.invalidate();
    if (hemoglobinConcentration != null)
      hemoglobinConcentration.invalidate();
    if (inletOxygenSaturation != null)
      inletOxygenSaturation.invalidate();
    if (inletPressure != null)
      inletPressure.invalidate();
    if (hydraulicTransmembranePressureGradient != null)
      hydraulicTransmembranePressureGradient.invalidate();
    if (membraneLungOxygenContribution != null)
      membraneLungOxygenContribution.invalidate();
    if (membraneLungCarbonDioxideContribution != null)
      membraneLungCarbonDioxideContribution.invalidate();
    if (outletOxygenSaturation != null)
      outletOxygenSaturation.invalidate();
    if (outletPressure != null)
      outletPressure.invalidate();
    if (sweepGasFlow != null)
      sweepGasFlow.invalidate();
    if (transmembranePressureGradient != null)
      transmembranePressureGradient.invalidate();

    if (settings != null)
      settings.clear();
  }

  public boolean hasBagVolume()
  {
    return bagVolume == null ? false : bagVolume.isValid();
  }
  public SEScalarVolume getBagVolume()
  {
    if (bagVolume == null)
      bagVolume = new SEScalarVolume();
    return bagVolume;
  }

  public boolean hasBloodFlow()
  {
    return bloodFlow == null ? false : bloodFlow.isValid();
  }
  public SEScalarVolumePerTime getBloodFlow()
  {
    if (bloodFlow == null)
      bloodFlow = new SEScalarVolumePerTime();
    return bloodFlow;
  }

  public boolean hasDrainagePressure()
  {
    return drainagePressure == null ? false : drainagePressure.isValid();
  }
  public SEScalarPressure getDrainagePressure()
  {
    if (drainagePressure == null)
      drainagePressure = new SEScalarPressure();
    return drainagePressure;
  }

  public boolean hasHemoglobinConcentration()
  {
    return hemoglobinConcentration == null ? false : hemoglobinConcentration.isValid();
  }
  public SEScalarMassPerVolume getHemoglobinConcentration()
  {
    if (hemoglobinConcentration == null)
      hemoglobinConcentration = new SEScalarMassPerVolume();
    return hemoglobinConcentration;
  }

  public boolean hasInletOxygenSaturation()
  {
    return inletOxygenSaturation == null ? false : inletOxygenSaturation.isValid();
  }
  public SEScalar0To1 getInletOxygenSaturation()
  {
    if (inletOxygenSaturation == null)
      inletOxygenSaturation = new SEScalar0To1();
    return inletOxygenSaturation;
  }

  public boolean hasInletPressure()
  {
    return inletPressure == null ? false : inletPressure.isValid();
  }
  public SEScalarPressure getInletPressure()
  {
    if (inletPressure == null)
      inletPressure = new SEScalarPressure();
    return inletPressure;
  }

  public boolean hasHydraulicTransmembranePressureGradient()
  {
    return hydraulicTransmembranePressureGradient == null ? false : hydraulicTransmembranePressureGradient.isValid();
  }
  public SEScalarPressure getHydraulicTransmembranePressureGradient()
  {
    if (hydraulicTransmembranePressureGradient == null)
      hydraulicTransmembranePressureGradient = new SEScalarPressure();
    return hydraulicTransmembranePressureGradient;
  }

  public boolean hasMembraneLungOxygenContribution()
  {
    return membraneLungOxygenContribution == null ? false : membraneLungOxygenContribution.isValid();
  }
  public SEScalarVolumePerTime getMembraneLungOxygenContribution()
  {
    if (membraneLungOxygenContribution == null)
      membraneLungOxygenContribution = new SEScalarVolumePerTime();
    return membraneLungOxygenContribution;
  }

  public boolean hasMembraneLungCarbonDioxideContribution()
  {
    return membraneLungCarbonDioxideContribution == null ? false : membraneLungCarbonDioxideContribution.isValid();
  }
  public SEScalarVolumePerTime getMembraneLungCarbonDioxideContribution()
  {
    if (membraneLungCarbonDioxideContribution == null)
      membraneLungCarbonDioxideContribution = new SEScalarVolumePerTime();
    return membraneLungCarbonDioxideContribution;
  }

  public boolean hasOutletOxygenSaturation()
  {
    return outletOxygenSaturation == null ? false : outletOxygenSaturation.isValid();
  }
  public SEScalar0To1 getOutletOxygenSaturation()
  {
    if (outletOxygenSaturation == null)
      outletOxygenSaturation = new SEScalar0To1();
    return outletOxygenSaturation;
  }

  public boolean hasOutletPressure()
  {
    return outletPressure == null ? false : outletPressure.isValid();
  }
  public SEScalarPressure getOutletPressure()
  {
    if (outletPressure == null)
      outletPressure = new SEScalarPressure();
    return outletPressure;
  }
  
  public boolean hasSweepGasFlow()
  {
    return sweepGasFlow == null ? false : sweepGasFlow.isValid();
  }
  public SEScalarVolumePerTime getSweepGasFlow()
  {
    if (sweepGasFlow == null)
      sweepGasFlow = new SEScalarVolumePerTime();
    return sweepGasFlow;
  }

  public boolean hasTransmembranePressureGradient()
  {
    return transmembranePressureGradient == null ? false : transmembranePressureGradient.isValid();
  }
  public SEScalarPressure getTransmembranePressureGradient()
  {
    if (transmembranePressureGradient == null)
      transmembranePressureGradient = new SEScalarPressure();
    return transmembranePressureGradient;
  }
  

  public boolean hasSettings()
  {
    return settings != null;
  }
  public SEExtracorporealMembraneOxygenationDeviceSettings getSettings()
  {
    if (settings == null)
      settings = new SEExtracorporealMembraneOxygenationDeviceSettings();
    return settings;
  }
}

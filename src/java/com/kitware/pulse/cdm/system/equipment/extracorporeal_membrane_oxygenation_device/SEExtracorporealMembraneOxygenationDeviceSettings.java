/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

package com.kitware.pulse.cdm.system.equipment.extracorporeal_membrane_oxygenation_device;

import java.util.ArrayList;
import java.util.Collections;
import java.util.Iterator;
import java.util.List;

import com.kitware.pulse.cdm.bind.Enums.eSwitch;
import com.kitware.pulse.cdm.bind.ExtracorporealMembraneOxygenationDevice.ExtracorporealMembraneOxygenationDeviceSettingsData;
import com.kitware.pulse.cdm.bind.ExtracorporealMembraneOxygenationDevice.eExtracorporealMembraneOxygenationDeviceCannulationLocation;
import com.kitware.pulse.cdm.properties.*;

public class SEExtracorporealMembraneOxygenationDeviceSettings
{
  protected eExtracorporealMembraneOxygenationDeviceCannulationLocation inletLocation;
  protected eExtracorporealMembraneOxygenationDeviceCannulationLocation outletLocation;
  
  // Pump
  protected SEScalarVolumePerTime pumpFlow;
  
  // Oxygenator
  protected SEScalarVolumePerTime carbonDioxideRate;
  protected SEScalarVolumePerTime oxygenRate;
  
  // Fluid Administration
  protected String bagCompound;
  protected SEScalarVolume bagVolume;
  protected SEScalarVolumePerTime infuserRate;
  
  // Volumes
  protected SEScalarVolume drainageCannulaVolume;
  protected SEScalarVolume drainageLimbVolume;
  protected SEScalarVolume infuserVolume;
  protected SEScalarVolume inletProbeVolume;
  protected SEScalarVolume outletProbeVolume;
  protected SEScalarVolume oxygenatorVolume;
  protected SEScalarVolume pumpVolume;
  protected SEScalarVolume returnCannulaVolume;
  protected SEScalarVolume returnLimbVolume;
  
  // Resistances
  protected SEScalarPressureTimePerVolume drainageCannulaResistance;
  protected SEScalarPressureTimePerVolume drainageLimbResistance;
  protected SEScalarPressureTimePerVolume oxygenatorResistance;
  protected SEScalarPressureTimePerVolume returnCannulaResistance;
  protected SEScalarPressureTimePerVolume returnLimbResistance;

  public SEExtracorporealMembraneOxygenationDeviceSettings()
  {
    inletLocation = null;
    outletLocation = null;
    
    pumpFlow = null;
    
    carbonDioxideRate = null;
    oxygenRate = null;
    
    bagCompound = null;
    bagVolume = null;
    infuserRate = null;
    
    drainageCannulaVolume = null;
    drainageLimbVolume = null;
    infuserVolume = null;
    inletProbeVolume = null;
    outletProbeVolume = null;
    oxygenatorVolume = null;
    pumpVolume = null;
    returnCannulaVolume = null;
    returnLimbVolume = null;
    
    drainageCannulaResistance = null;
    drainageLimbResistance = null;
    oxygenatorResistance = null;
    returnCannulaResistance = null;
    returnLimbResistance = null;
  }

  public void clear()
  {
    inletLocation = null;
    outletLocation = null;
    
    if (pumpFlow != null)
      pumpFlow.invalidate();
    
    if (carbonDioxideRate != null)
      carbonDioxideRate.invalidate();
    if (oxygenRate != null)
      oxygenRate.invalidate();
    
    bagCompound = null;
    if (bagVolume != null)
      bagVolume.invalidate();
    if (infuserRate != null)
      infuserRate.invalidate();
    
    if (drainageCannulaVolume != null)
      drainageCannulaVolume.invalidate();
    if (drainageLimbVolume != null)
      drainageLimbVolume.invalidate();
    if (infuserVolume != null)
      infuserVolume.invalidate();
    if (inletProbeVolume != null)
      inletProbeVolume.invalidate();
    if (outletProbeVolume != null)
      outletProbeVolume.invalidate();
    if (oxygenatorVolume != null)
      oxygenatorVolume.invalidate();
    if (pumpVolume != null)
      pumpVolume.invalidate();
    if (returnCannulaVolume != null)
      returnCannulaVolume.invalidate();
    if (returnLimbVolume != null)
      returnLimbVolume.invalidate();
    
    if (drainageCannulaResistance != null)
      drainageCannulaResistance.invalidate();
    if (drainageLimbResistance != null)
      drainageLimbResistance.invalidate();
    if (oxygenatorResistance != null)
      oxygenatorResistance.invalidate();
    if (returnCannulaResistance != null)
      returnCannulaResistance.invalidate();
    if (returnLimbResistance != null)
      returnLimbResistance.invalidate();
  }

  public void copy(SEExtracorporealMembraneOxygenationDeviceSettings from)
  {
    clear();
    if(from.inletLocation!=null && from.inletLocation != eExtracorporealMembraneOxygenationDeviceCannulationLocation.UNRECOGNIZED)
      this.inletLocation=from.inletLocation;
    if(from.outletLocation!=null && from.outletLocation != eExtracorporealMembraneOxygenationDeviceCannulationLocation.UNRECOGNIZED)
      this.outletLocation=from.outletLocation;
    
    if(from.hasPumpFlow())
      this.getPumpFlow().set(from.getPumpFlow());
    
    if(from.hasCarbonDioxideRate())
      this.getCarbonDioxideRate().set(from.getCarbonDioxideRate());
    if(from.hasOxygenRate())
      this.getOxygenRate().set(from.getOxygenRate());
    
    bagCompound = from.bagCompound;
    if(from.hasBagVolume())
      this.getBagVolume().set(from.getBagVolume());
    if(from.hasInfuserRate())
      this.getInfuserRate().set(from.getInfuserRate());
    
    if(from.hasDrainageCannulaVolume())
      this.getDrainageCannulaVolume().set(from.getDrainageCannulaVolume());
    if(from.hasDrainageLimbVolume())
      this.getDrainageLimbVolume().set(from.getDrainageLimbVolume());
    if(from.hasInfuserVolume())
      this.getInfuserVolume().set(from.getInfuserVolume());
    if(from.hasInletProbeVolume())
      this.getInletProbeVolume().set(from.getInletProbeVolume());
    if(from.hasOutletProbeVolume())
      this.getOutletProbeVolume().set(from.getOutletProbeVolume());
    if(from.hasOxygenatorVolume())
      this.getOxygenatorVolume().set(from.getOxygenatorVolume());
    if(from.hasPumpVolume())
      this.getPumpVolume().set(from.getPumpVolume());
    if(from.hasReturnCannulaVolume())
      this.getReturnCannulaVolume().set(from.getReturnCannulaVolume());
    if(from.hasReturnLimbVolume())
      this.getReturnLimbVolume().set(from.getReturnLimbVolume());
    
    if(from.hasDrainageCannulaResistance())
      this.getDrainageCannulaResistance().set(from.getDrainageCannulaResistance());
    if(from.hasDrainageLimbResistance())
      this.getDrainageLimbResistance().set(from.getDrainageLimbResistance());
    if(from.hasOxygenatorResistance())
      this.getOxygenatorResistance().set(from.getOxygenatorResistance());
    if(from.hasReturnCannulaResistance())
      this.getReturnCannulaResistance().set(from.getReturnCannulaResistance());
    if(from.hasReturnLimbResistance())
      this.getReturnLimbResistance().set(from.getReturnLimbResistance());
  }

  public static void load(ExtracorporealMembraneOxygenationDeviceSettingsData src, SEExtracorporealMembraneOxygenationDeviceSettings dst)
  {
    dst.clear();
    if (src.getInletLocation() != eExtracorporealMembraneOxygenationDeviceCannulationLocation.UNRECOGNIZED)
      dst.setInletLocation(src.getInletLocation());
    if (src.getOutletLocation() != eExtracorporealMembraneOxygenationDeviceCannulationLocation.UNRECOGNIZED)
      dst.setOutletLocation(src.getOutletLocation());
    
    if (src.hasPumpFlow())
      SEScalarVolumePerTime.load(src.getPumpFlow(), dst.getPumpFlow());
    
    if (src.hasCarbonDioxideRate())
      SEScalarVolumePerTime.load(src.getCarbonDioxideRate(), dst.getCarbonDioxideRate());
    if (src.hasOxygenRate())
      SEScalarVolumePerTime.load(src.getOxygenRate(), dst.getOxygenRate());
    
    dst.bagCompound = src.getBagCompound();
    if (src.hasBagVolume())
      SEScalarVolume.load(src.getBagVolume(), dst.getBagVolume());
    if (src.hasInfuserRate())
      SEScalarVolumePerTime.load(src.getInfuserRate(), dst.getInfuserRate());
    
    if (src.hasDrainageCannulaVolume())
      SEScalarVolume.load(src.getDrainageCannulaVolume(), dst.getDrainageCannulaVolume());
    if (src.hasDrainageLimbVolume())
      SEScalarVolume.load(src.getDrainageLimbVolume(), dst.getDrainageLimbVolume());
    if (src.hasInfuserVolume())
      SEScalarVolume.load(src.getInfuserVolume(), dst.getInfuserVolume());
    if (src.hasInletProbeVolume())
      SEScalarVolume.load(src.getInletProbeVolume(), dst.getInletProbeVolume());
    if (src.hasOutletProbeVolume())
      SEScalarVolume.load(src.getOutletProbeVolume(), dst.getOutletProbeVolume());
    if (src.hasOxygenatorVolume())
      SEScalarVolume.load(src.getOxygenatorVolume(), dst.getOxygenatorVolume());
    if (src.hasPumpVolume())
      SEScalarVolume.load(src.getPumpVolume(), dst.getPumpVolume());
    if (src.hasReturnCannulaVolume())
      SEScalarVolume.load(src.getReturnCannulaVolume(), dst.getReturnCannulaVolume());
    if (src.hasReturnLimbVolume())
      SEScalarVolume.load(src.getReturnLimbVolume(), dst.getReturnLimbVolume());
    
    if (src.hasDrainageCannulaResistance())
      SEScalarPressureTimePerVolume.load(src.getDrainageCannulaResistance(), dst.getDrainageCannulaResistance());
    if (src.hasDrainageLimbResistance())
      SEScalarPressureTimePerVolume.load(src.getDrainageLimbResistance(), dst.getDrainageLimbResistance());
    if (src.hasOxygenatorResistance())
      SEScalarPressureTimePerVolume.load(src.getOxygenatorResistance(), dst.getOxygenatorResistance());
    if (src.hasReturnCannulaResistance())
      SEScalarPressureTimePerVolume.load(src.getReturnCannulaResistance(), dst.getReturnCannulaResistance());
    if (src.hasReturnLimbResistance())
      SEScalarPressureTimePerVolume.load(src.getReturnLimbResistance(), dst.getReturnLimbResistance());
  }

  public static ExtracorporealMembraneOxygenationDeviceSettingsData unload(SEExtracorporealMembraneOxygenationDeviceSettings src)
  {
    ExtracorporealMembraneOxygenationDeviceSettingsData.Builder dst = ExtracorporealMembraneOxygenationDeviceSettingsData.newBuilder();
    unload(src, dst);
    return dst.build();
  }

  protected static void unload(SEExtracorporealMembraneOxygenationDeviceSettings src, ExtracorporealMembraneOxygenationDeviceSettingsData.Builder dst)
  {
    if (src.hasInletLocation())
      dst.setInletLocation(src.getInletLocation());
    if (src.hasOutletLocation())
      dst.setOutletLocation(src.getOutletLocation());
    
    if (src.hasPumpFlow())
      dst.setPumpFlow(SEScalarVolumePerTime.unload(src.getPumpFlow()));
    
    if (src.hasCarbonDioxideRate())
      dst.setCarbonDioxideRate(SEScalarVolumePerTime.unload(src.getCarbonDioxideRate()));
    if (src.hasOxygenRate())
      dst.setOxygenRate(SEScalarVolumePerTime.unload(src.getOxygenRate()));
    
    dst.setBagCompound(src.bagCompound);
    if (src.hasBagVolume())
      dst.setBagVolume(SEScalarVolume.unload(src.getBagVolume()));
    if (src.hasInfuserRate())
      dst.setInfuserRate(SEScalarVolumePerTime.unload(src.getInfuserRate()));
    
    if (src.hasDrainageCannulaVolume())
      dst.setDrainageCannulaVolume(SEScalarVolume.unload(src.getDrainageCannulaVolume()));
    if (src.hasDrainageLimbVolume())
      dst.setDrainageLimbVolume(SEScalarVolume.unload(src.getDrainageLimbVolume()));
    if (src.hasInfuserVolume())
      dst.setInfuserVolume(SEScalarVolume.unload(src.getInfuserVolume()));
    if (src.hasInletProbeVolume())
      dst.setInletProbeVolume(SEScalarVolume.unload(src.getInletProbeVolume()));
    if (src.hasOutletProbeVolume())
      dst.setOutletProbeVolume(SEScalarVolume.unload(src.getOutletProbeVolume()));
    if (src.hasOxygenatorVolume())
      dst.setOxygenatorVolume(SEScalarVolume.unload(src.getOxygenatorVolume()));
    if (src.hasPumpVolume())
      dst.setPumpVolume(SEScalarVolume.unload(src.getPumpVolume()));
    if (src.hasReturnCannulaVolume())
      dst.setReturnCannulaVolume(SEScalarVolume.unload(src.getReturnCannulaVolume()));
    if (src.hasReturnLimbVolume())
      dst.setReturnLimbVolume(SEScalarVolume.unload(src.getReturnLimbVolume()));
    
    if (src.hasDrainageCannulaResistance())
      dst.setDrainageCannulaResistance(SEScalarPressureTimePerVolume.unload(src.getDrainageCannulaResistance()));
    if (src.hasDrainageLimbResistance())
      dst.setDrainageLimbResistance(SEScalarPressureTimePerVolume.unload(src.getDrainageLimbResistance()));
    if (src.hasOxygenatorResistance())
      dst.setOxygenatorResistance(SEScalarPressureTimePerVolume.unload(src.getOxygenatorResistance()));
    if (src.hasReturnCannulaResistance())
      dst.setReturnCannulaResistance(SEScalarPressureTimePerVolume.unload(src.getReturnCannulaResistance()));
    if (src.hasReturnLimbResistance())
      dst.setReturnLimbResistance(SEScalarPressureTimePerVolume.unload(src.getReturnLimbResistance()));
  }
  
  // Location properties
  public eExtracorporealMembraneOxygenationDeviceCannulationLocation getInletLocation()
  {
    return inletLocation;
  }
  public void setInletLocation(eExtracorporealMembraneOxygenationDeviceCannulationLocation c)
  {
    inletLocation = (c == eExtracorporealMembraneOxygenationDeviceCannulationLocation.UNRECOGNIZED) ? null : c;
  }
  public boolean hasInletLocation()
  {
    return inletLocation != null && inletLocation != eExtracorporealMembraneOxygenationDeviceCannulationLocation.UNRECOGNIZED;
  }
  
  public eExtracorporealMembraneOxygenationDeviceCannulationLocation getOutletLocation()
  {
    return outletLocation;
  }
  public void setOutletLocation(eExtracorporealMembraneOxygenationDeviceCannulationLocation c)
  {
    outletLocation = (c == eExtracorporealMembraneOxygenationDeviceCannulationLocation.UNRECOGNIZED) ? null : c;
  }
  public boolean hasOutletLocation()
  {
    return outletLocation != null && outletLocation != eExtracorporealMembraneOxygenationDeviceCannulationLocation.UNRECOGNIZED;
  }
  
  // Pump
  public SEScalarVolumePerTime getPumpFlow()
  {
    if (pumpFlow == null)
      pumpFlow = new SEScalarVolumePerTime();
    return pumpFlow;
  }
  public boolean hasPumpFlow()
  {
    return pumpFlow == null ? false : pumpFlow.isValid();
  }
  
  // Oxygenator
  public SEScalarVolumePerTime getCarbonDioxideRate()
  {
    if (carbonDioxideRate == null)
      carbonDioxideRate = new SEScalarVolumePerTime();
    return carbonDioxideRate;
  }
  public boolean hasCarbonDioxideRate()
  {
    return carbonDioxideRate == null ? false : carbonDioxideRate.isValid();
  }
  
  public SEScalarVolumePerTime getOxygenRate()
  {
    if (oxygenRate == null)
      oxygenRate = new SEScalarVolumePerTime();
    return oxygenRate;
  }
  public boolean hasOxygenRate()
  {
    return oxygenRate == null ? false : oxygenRate.isValid();
  }
  
  // Fluid Administration
  public String getBagCompound()
  {
    return bagCompound;
  }
  public void setBagCompound(String c)
  {
    bagCompound = c;
  }
  public boolean hasBagCompound()
  {
    return bagCompound != null;
  }
  
  public SEScalarVolume getBagVolume()
  {
    if (bagVolume == null)
      bagVolume = new SEScalarVolume();
    return bagVolume;
  }
  public boolean hasBagVolume()
  {
    return bagVolume == null ? false : bagVolume.isValid();
  }
  
  public SEScalarVolumePerTime getInfuserRate()
  {
    if (infuserRate == null)
      infuserRate = new SEScalarVolumePerTime();
    return infuserRate;
  }
  public boolean hasInfuserRate()
  {
    return infuserRate == null ? false : infuserRate.isValid();
  }
  
  // Volumes
  public SEScalarVolume getDrainageCannulaVolume()
  {
    if (drainageCannulaVolume == null)
      drainageCannulaVolume = new SEScalarVolume();
    return drainageCannulaVolume;
  }
  public boolean hasDrainageCannulaVolume()
  {
    return drainageCannulaVolume == null ? false : drainageCannulaVolume.isValid();
  }
  
  public SEScalarVolume getDrainageLimbVolume()
  {
    if (drainageLimbVolume == null)
      drainageLimbVolume = new SEScalarVolume();
    return drainageLimbVolume;
  }
  public boolean hasDrainageLimbVolume()
  {
    return drainageLimbVolume == null ? false : drainageLimbVolume.isValid();
  }
  
  public SEScalarVolume getInfuserVolume()
  {
    if (infuserVolume == null)
      infuserVolume = new SEScalarVolume();
    return infuserVolume;
  }
  public boolean hasInfuserVolume()
  {
    return infuserVolume == null ? false : infuserVolume.isValid();
  }
  
  public SEScalarVolume getInletProbeVolume()
  {
    if (inletProbeVolume == null)
      inletProbeVolume = new SEScalarVolume();
    return inletProbeVolume;
  }
  public boolean hasInletProbeVolume()
  {
    return inletProbeVolume == null ? false : inletProbeVolume.isValid();
  }
  
  public SEScalarVolume getOutletProbeVolume()
  {
    if (outletProbeVolume == null)
      outletProbeVolume = new SEScalarVolume();
    return outletProbeVolume;
  }
  public boolean hasOutletProbeVolume()
  {
    return outletProbeVolume == null ? false : outletProbeVolume.isValid();
  }
  
  public SEScalarVolume getOxygenatorVolume()
  {
    if (oxygenatorVolume == null)
      oxygenatorVolume = new SEScalarVolume();
    return oxygenatorVolume;
  }
  public boolean hasOxygenatorVolume()
  {
    return oxygenatorVolume == null ? false : oxygenatorVolume.isValid();
  }
  
  public SEScalarVolume getPumpVolume()
  {
    if (pumpVolume == null)
      pumpVolume = new SEScalarVolume();
    return pumpVolume;
  }
  public boolean hasPumpVolume()
  {
    return pumpVolume == null ? false : pumpVolume.isValid();
  }
  
  public SEScalarVolume getReturnCannulaVolume()
  {
    if (returnCannulaVolume == null)
      returnCannulaVolume = new SEScalarVolume();
    return returnCannulaVolume;
  }
  public boolean hasReturnCannulaVolume()
  {
    return returnCannulaVolume == null ? false : returnCannulaVolume.isValid();
  }
  
  public SEScalarVolume getReturnLimbVolume()
  {
    if (returnLimbVolume == null)
      returnLimbVolume = new SEScalarVolume();
    return returnLimbVolume;
  }
  public boolean hasReturnLimbVolume()
  {
    return returnLimbVolume == null ? false : returnLimbVolume.isValid();
  }
  
  // Resistances
  public SEScalarPressureTimePerVolume getDrainageCannulaResistance()
  {
    if (drainageCannulaResistance == null)
      drainageCannulaResistance = new SEScalarPressureTimePerVolume();
    return drainageCannulaResistance;
  }
  public boolean hasDrainageCannulaResistance()
  {
    return drainageCannulaResistance == null ? false : drainageCannulaResistance.isValid();
  }
  
  public SEScalarPressureTimePerVolume getDrainageLimbResistance()
  {
    if (drainageLimbResistance == null)
      drainageLimbResistance = new SEScalarPressureTimePerVolume();
    return drainageLimbResistance;
  }
  public boolean hasDrainageLimbResistance()
  {
    return drainageLimbResistance == null ? false : drainageLimbResistance.isValid();
  }
  
  public SEScalarPressureTimePerVolume getOxygenatorResistance()
  {
    if (oxygenatorResistance == null)
      oxygenatorResistance = new SEScalarPressureTimePerVolume();
    return oxygenatorResistance;
  }
  public boolean hasOxygenatorResistance()
  {
    return oxygenatorResistance == null ? false : oxygenatorResistance.isValid();
  }
  
  public SEScalarPressureTimePerVolume getReturnCannulaResistance()
  {
    if (returnCannulaResistance == null)
      returnCannulaResistance = new SEScalarPressureTimePerVolume();
    return returnCannulaResistance;
  }
  public boolean hasReturnCannulaResistance()
  {
    return returnCannulaResistance == null ? false : returnCannulaResistance.isValid();
  }
  
  public SEScalarPressureTimePerVolume getReturnLimbResistance()
  {
    if (returnLimbResistance == null)
      returnLimbResistance = new SEScalarPressureTimePerVolume();
    return returnLimbResistance;
  }
  public boolean hasReturnLimbResistance()
  {
    return returnLimbResistance == null ? false : returnLimbResistance.isValid();
  }

  @Override
  public String toString()
  {
    String str = "ECMO Settings:"
        + "\n\tInlet Location: " + (hasInletLocation() ? getInletLocation() : "Not Provided")
        + "\n\tOutlet Location: " + (hasOutletLocation() ? getOutletLocation() : "Not Provided")
        + "\n\tPump Flow: " + (hasPumpFlow() ? getPumpFlow().toString() : "Not Provided")
        + "\n\tCarbon Dioxide Rate: " + (hasCarbonDioxideRate() ? getCarbonDioxideRate().toString() : "Not Provided")
        + "\n\tOxygen Rate: " + (hasOxygenRate() ? getOxygenRate().toString() : "Not Provided")
        + "\n\tBag Compound: " + (hasBagCompound() ? getBagCompound() : "Not Provided")
        + "\n\tBag Volume: " + (hasBagVolume() ? getBagVolume().toString() : "Not Provided")
        + "\n\tInfuser Rate: " + (hasInfuserRate() ? getInfuserRate().toString() : "Not Provided")
        + "\n\tDrainage Cannula Volume: " + (hasDrainageCannulaVolume() ? getDrainageCannulaVolume().toString() : "Not Provided")
        + "\n\tDrainage Limb Volume: " + (hasDrainageLimbVolume() ? getDrainageLimbVolume().toString() : "Not Provided")
        + "\n\tInfuser Volume: " + (hasInfuserVolume() ? getInfuserVolume().toString() : "Not Provided")
        + "\n\tInlet Probe Volume: " + (hasInletProbeVolume() ? getInletProbeVolume().toString() : "Not Provided")
        + "\n\tOutlet Probe Volume: " + (hasOutletProbeVolume() ? getOutletProbeVolume().toString() : "Not Provided")
        + "\n\tOxygenator Volume: " + (hasOxygenatorVolume() ? getOxygenatorVolume().toString() : "Not Provided")
        + "\n\tPump Volume: " + (hasPumpVolume() ? getPumpVolume().toString() : "Not Provided")
        + "\n\tReturn Cannula Volume: " + (hasReturnCannulaVolume() ? getReturnCannulaVolume().toString() : "Not Provided")
        + "\n\tReturn Limb Volume: " + (hasReturnLimbVolume() ? getReturnLimbVolume().toString() : "Not Provided")
        + "\n\tDrainage Cannula Resistance: " + (hasDrainageCannulaResistance() ? getDrainageCannulaResistance().toString() : "Not Provided")
        + "\n\tDrainage Limb Resistance: " + (hasDrainageLimbResistance() ? getDrainageLimbResistance().toString() : "Not Provided")
        + "\n\tOxygenator Resistance: " + (hasOxygenatorResistance() ? getOxygenatorResistance().toString() : "Not Provided")
        + "\n\tReturn Cannula Resistance: " + (hasReturnCannulaResistance() ? getReturnCannulaResistance().toString() : "Not Provided")
        + "\n\tReturn Limb Resistance: " + (hasReturnLimbResistance() ? getReturnLimbResistance().toString() : "Not Provided");
    return str;
  }
}

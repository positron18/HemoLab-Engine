/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

package com.kitware.pulse.cdm.system.physiology;

import com.kitware.pulse.cdm.bind.Enums.eDefaultType;
import com.kitware.pulse.cdm.bind.Enums.eSwitch;
import com.kitware.pulse.cdm.bind.Physiology.CardiovascularMechanicsData;
import com.kitware.pulse.cdm.properties.*;

public class SECardiovascularMechanics
  {
    protected eSwitch                       active;
    protected eDefaultType                  defaultType;
    protected SEScalarVolumePerPressure     arterialCompliance;
    protected SEScalarPressureTimePerVolume arterialResistance;
    protected SEScalarVolumePerPressure     pulmonaryCompliance;
    protected SEScalarPressureTimePerVolume pulmonaryResistance;
    protected SEScalarPressureTimePerVolume systemicResistance;
    protected SEScalarVolumePerPressure     systemicCompliance;
    protected SEScalarVolumePerPressure     venousCompliance;
    protected SEScalarPressureTimePerVolume venousResistance;
    protected SEScalarFrequency             heartRate;
    protected SEScalarPressurePerVolume     leftHeartPeakElastance;
    protected SEScalarPressurePerVolume     rightHeartPeakElastance;

    public SECardiovascularMechanics()
    {
      active = eSwitch.NullSwitch;
      arterialCompliance = null;
      arterialResistance = null;
      pulmonaryCompliance = null;
      pulmonaryResistance = null;
      systemicResistance = null;
      systemicCompliance = null;
      venousCompliance = null;
      venousResistance = null;
      heartRate = null;
      leftHeartPeakElastance = null;
      rightHeartPeakElastance = null;
    }

    public void clear()
    {
      active = eSwitch.NullSwitch;
      if (arterialCompliance != null)
        arterialCompliance.invalidate();
      if (arterialResistance != null)
        arterialResistance.invalidate();
      if (pulmonaryCompliance != null)
        pulmonaryCompliance.invalidate();
      if (pulmonaryResistance != null)
        pulmonaryResistance.invalidate();
      if (systemicResistance != null)
        systemicResistance.invalidate();
      if (systemicCompliance != null)
        systemicCompliance.invalidate();
      if (venousCompliance != null)
        venousCompliance.invalidate();
      if (venousResistance != null)
        venousResistance.invalidate();
      if (heartRate != null)
        heartRate.invalidate();
      if (leftHeartPeakElastance != null)
        leftHeartPeakElastance.invalidate();
      if (rightHeartPeakElastance != null)
        rightHeartPeakElastance.invalidate();
    }

    public void copy(SECardiovascularMechanics from)
    {
      clear();
      if(from.hasActive())
        setActive(from.getActive());
      if (from.hasArterialCompliance())
        getArterialCompliance().set(from.getArterialCompliance());
      if (from.hasArterialResistance())
        getArterialResistance().set(from.getArterialResistance());
      if (from.hasPulmonaryCompliance())
        getPulmonaryCompliance().set(from.getPulmonaryCompliance());
      if (from.hasPulmonaryResistance())
        getPulmonaryResistance().set(from.getPulmonaryResistance());
      if (from.hasSystemicResistance())
        getSystemicResistance().set(from.getSystemicResistance());
      if (from.hasSystemicCompliance())
        getSystemicCompliance().set(from.getSystemicCompliance());
      if (from.hasVenousCompliance())
        getVenousCompliance().set(from.getVenousCompliance());
      if (from.hasVenousResistance())
        getVenousResistance().set(from.getVenousResistance());
      if (from.hasHeartRate())
        getHeartRate().set(from.getHeartRate());
      if (from.hasLeftHeartPeakElastance())
        getLeftHeartPeakElastance().set(from.getLeftHeartPeakElastance());
      if (from.hasRightHeartPeakElastance())
        getRightHeartPeakElastance().set(from.getRightHeartPeakElastance());
    }
    
    public static void load(CardiovascularMechanicsData src, SECardiovascularMechanics dst)
    {
      dst.setActive(src.getActive());
      dst.setDefaultType(src.getDefaultType());
      if (src.hasArterialCompliance())
        SEScalarVolumePerPressure.load(src.getArterialCompliance(),dst.getArterialCompliance());
      if (src.hasArterialResistance())
        SEScalarPressureTimePerVolume.load(src.getArterialResistance(),dst.getArterialResistance());
      if (src.hasPulmonaryCompliance())
        SEScalarVolumePerPressure.load(src.getPulmonaryCompliance(),dst.getPulmonaryCompliance());
      if (src.hasPulmonaryResistance())
        SEScalarPressureTimePerVolume.load(src.getPulmonaryResistance(),dst.getPulmonaryResistance());
      if (src.hasSystemicResistance())
        SEScalarPressureTimePerVolume.load(src.getSystemicResistance(),dst.getSystemicResistance());
      if (src.hasSystemicCompliance())
        SEScalarVolumePerPressure.load(src.getSystemicCompliance(),dst.getSystemicCompliance());
      if (src.hasVenousCompliance())
        SEScalarVolumePerPressure.load(src.getVenousCompliance(),dst.getVenousCompliance());
      if (src.hasVenousResistance())
        SEScalarPressureTimePerVolume.load(src.getVenousResistance(),dst.getVenousResistance());
      if (src.hasHeartRate())
        SEScalarFrequency.load(src.getHeartRate(),dst.getHeartRate());
      if (src.hasLeftHeartPeakElastance())
        SEScalarPressurePerVolume.load(src.getLeftHeartPeakElastance(),dst.getLeftHeartPeakElastance());
      if (src.hasRightHeartPeakElastance())
        SEScalarPressurePerVolume.load(src.getRightHeartPeakElastance(),dst.getRightHeartPeakElastance());
      
    }

    public static CardiovascularMechanicsData unload(SECardiovascularMechanics src)
    {
      CardiovascularMechanicsData.Builder dst = CardiovascularMechanicsData.newBuilder();
      unload(src,dst);
      return dst.build();
    }

    protected static void unload(SECardiovascularMechanics src, CardiovascularMechanicsData.Builder dst)
    {
      dst.setActive(src.getActive());
      dst.setDefaultType(src.getDefaultType());
      if (src.hasArterialCompliance())
        dst.setArterialCompliance(SEScalarVolumePerPressure.unload(src.getArterialCompliance()));
      if (src.hasArterialResistance())
        dst.setArterialResistance(SEScalarPressureTimePerVolume.unload(src.getArterialResistance()));
      if (src.hasPulmonaryCompliance())
        dst.setPulmonaryCompliance(SEScalarVolumePerPressure.unload(src.getPulmonaryCompliance()));
      if (src.hasPulmonaryResistance())
        dst.setPulmonaryResistance(SEScalarPressureTimePerVolume.unload(src.getPulmonaryResistance()));
      if (src.hasSystemicResistance())
        dst.setSystemicResistance(SEScalarPressureTimePerVolume.unload(src.getSystemicResistance()));
      if (src.hasSystemicCompliance())
        dst.setSystemicCompliance(SEScalarVolumePerPressure.unload(src.getSystemicCompliance()));
      if (src.hasVenousCompliance())
        dst.setVenousCompliance(SEScalarVolumePerPressure.unload(src.getVenousCompliance()));
      if (src.hasVenousResistance())
        dst.setVenousResistance(SEScalarPressureTimePerVolume.unload(src.getVenousResistance()));
      if (src.hasHeartRate())
        dst.setHeartRate(SEScalarFrequency.unload(src.getHeartRate()));
      if (src.hasLeftHeartPeakElastance())
        dst.setLeftHeartPeakElastance(SEScalarPressurePerVolume.unload(src.getLeftHeartPeakElastance()));
      if (src.hasRightHeartPeakElastance())
        dst.setRightHeartPeakElastance(SEScalarPressurePerVolume.unload(src.getRightHeartPeakElastance()));
      
    }

    public boolean hasActive()
    {
      if (active == eSwitch.NullSwitch)
        return false;
      return true;
    }
    public eSwitch getActive()
    {
      return active;
    }
    public void setActive(eSwitch s)
    {
      active = s;
    }

    public eDefaultType getDefaultType()
    {
      return defaultType;
    }
    public void setDefaultType(eDefaultType d)
    {
      defaultType = d;
    }

    public boolean hasArterialCompliance()
    {
      if (arterialCompliance != null)
        return arterialCompliance.isValid();
      return false;
    }
    public SEScalarVolumePerPressure getArterialCompliance()
    {
      if (arterialCompliance == null)
        arterialCompliance = new SEScalarVolumePerPressure();
      return arterialCompliance;
    }

    public boolean hasArterialResistance()
    {
      if (arterialResistance != null)
        return arterialResistance.isValid();
      return false;
    }
    public SEScalarPressureTimePerVolume getArterialResistance()
    {
      if (arterialResistance == null)
        arterialResistance = new SEScalarPressureTimePerVolume();
      return arterialResistance;
    }

    public boolean hasPulmonaryCompliance()
    {
      if (pulmonaryCompliance != null)
        return pulmonaryCompliance.isValid();
      return false;
    }
    public SEScalarVolumePerPressure getPulmonaryCompliance()
    {
      if (pulmonaryCompliance == null)
        pulmonaryCompliance = new SEScalarVolumePerPressure();
      return pulmonaryCompliance;
    }

    public boolean hasPulmonaryResistance()
    {
      if (pulmonaryResistance != null)
        return pulmonaryResistance.isValid();
      return false;
    }
    public SEScalarPressureTimePerVolume getPulmonaryResistance()
    {
      if (pulmonaryResistance == null)
        pulmonaryResistance = new SEScalarPressureTimePerVolume();
      return pulmonaryResistance;
    }

    public boolean hasSystemicResistance()
    {
      if (systemicResistance != null)
        return systemicResistance.isValid();
      return false;
    }
    public SEScalarPressureTimePerVolume getSystemicResistance()
    {
      if (systemicResistance == null)
        systemicResistance = new SEScalarPressureTimePerVolume();
      return systemicResistance;
    }

    public boolean hasSystemicCompliance()
    {
      if (systemicCompliance != null)
        return systemicCompliance.isValid();
      return false;
    }
    public SEScalarVolumePerPressure getSystemicCompliance()
    {
      if (systemicCompliance == null)
        systemicCompliance = new SEScalarVolumePerPressure();
      return systemicCompliance;
    }

    public boolean hasVenousCompliance()
    {
      if (venousCompliance != null)
        return venousCompliance.isValid();
      return false;
    }
    public SEScalarVolumePerPressure getVenousCompliance()
    {
      if (venousCompliance == null)
        venousCompliance = new SEScalarVolumePerPressure();
      return venousCompliance;
    }

    public boolean hasVenousResistance()
    {
      if (venousResistance != null)
        return venousResistance.isValid();
      return false;
    }
    public SEScalarPressureTimePerVolume getVenousResistance()
    {
      if (venousResistance == null)
        venousResistance = new SEScalarPressureTimePerVolume();
      return venousResistance;
    }

    public boolean hasHeartRate()
    {
      if (heartRate != null)
        return heartRate.isValid();
      return false;
    }
    public SEScalarFrequency getHeartRate()
    {
      if (heartRate == null)
        heartRate = new SEScalarFrequency();
      return heartRate;
    }

    public boolean hasLeftHeartPeakElastance()
    {
      if (leftHeartPeakElastance != null)
        return leftHeartPeakElastance.isValid();
      return false;
    }
    public SEScalarPressurePerVolume getLeftHeartPeakElastance()
    {
      if (leftHeartPeakElastance == null)
        leftHeartPeakElastance = new SEScalarPressurePerVolume();
      return leftHeartPeakElastance;
    }

    public boolean hasRightHeartPeakElastance()
    {
      if (rightHeartPeakElastance != null)
        return rightHeartPeakElastance.isValid();
      return false;
    }
    public SEScalarPressurePerVolume getRightHeartPeakElastance()
    {
      if (rightHeartPeakElastance == null)
        rightHeartPeakElastance = new SEScalarPressurePerVolume();
      return rightHeartPeakElastance;
    }

    public String toString()
    {
      String str = "Cardiovascular Mechanics";
      str += "\n\tActive: "; if (hasActive()) str += active; else str += "Not Set";
      str += "\n\tArterialCompliance: "; if (hasArterialCompliance()) str += arterialCompliance.toString(); else str += "Not Set";
      str += "\n\tArterialResistance: "; if (hasArterialResistance()) str += arterialResistance.toString(); else str += "Not Set";
      str += "\n\tPulmonaryCompliance: "; if (hasPulmonaryCompliance()) str += pulmonaryCompliance.toString(); else str += "Not Set";
      str += "\n\tPulmonaryResistance: "; if (hasPulmonaryResistance()) str += pulmonaryResistance.toString(); else str += "Not Set";
      str += "\n\tSystemicResistance: "; if (hasSystemicResistance()) str += systemicResistance.toString(); else str += "Not Set";
      str += "\n\tSystemicCompliance: "; if (hasSystemicCompliance()) str += systemicCompliance.toString(); else str += "Not Set";
      str += "\n\tVenousCompliance: "; if (hasVenousCompliance()) str += venousCompliance.toString(); else str += "Not Set";
      str += "\n\tVenousResistance: "; if (hasVenousResistance()) str += venousResistance.toString(); else str += "Not Set";
      str += "\n\tHeartRate: "; if (hasHeartRate()) str += heartRate.toString(); else str += "Not Set";
      str += "\n\tLeftHeartPeakElastance: "; if (hasLeftHeartPeakElastance()) str += leftHeartPeakElastance.toString(); else str += "Not Set";
      str += "\n\tRightHeartPeakElastance: "; if (hasRightHeartPeakElastance()) str += rightHeartPeakElastance.toString(); else str += "Not Set";
      return str;
    }

  }
/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

namespace Pulse.CDM
{
  public class SECardiovascularMechanics
  {
    protected eSwitch                       active;
    protected eDefaultType                  default_type;
    protected SEScalarVolumePerPressure     arterial_compliance;
    protected SEScalarPressureTimePerVolume arterial_resistance;
    protected SEScalarVolumePerPressure     pulmonary_compliance;
    protected SEScalarPressureTimePerVolume pulmonary_resistance;
    protected SEScalarPressureTimePerVolume systemic_resistance;
    protected SEScalarVolumePerPressure     systemic_compliance;
    protected SEScalarVolumePerPressure     venous_compliance;
    protected SEScalarPressureTimePerVolume venous_resistance;
    protected SEScalarFrequency             heart_rate;
    protected SEScalarPressurePerVolume     left_heart_peak_elastance;
    protected SEScalarPressurePerVolume     right_heart_peak_elastance;

    public SECardiovascularMechanics()
    {
      active = eSwitch.NullSwitch;
      arterial_compliance = null;
      arterial_resistance = null;
      pulmonary_compliance = null;
      pulmonary_resistance = null;
      systemic_resistance = null;
      systemic_compliance = null;
      venous_compliance = null;
      venous_resistance = null;
      heart_rate = null;
      left_heart_peak_elastance = null;
      right_heart_peak_elastance = null;
    }

    public void Clear()
    {
      active = eSwitch.NullSwitch;
      if (arterial_compliance != null)
        arterial_compliance.Invalidate();
      if (arterial_resistance != null)
        arterial_resistance.Invalidate();
      if (pulmonary_compliance != null)
        pulmonary_compliance.Invalidate();
      if (pulmonary_resistance != null)
        pulmonary_resistance.Invalidate();
      if (systemic_resistance != null)
        systemic_resistance.Invalidate();
      if (systemic_compliance != null)
        systemic_compliance.Invalidate();
      if (venous_compliance != null)
        venous_compliance.Invalidate();
      if (venous_resistance != null)
        venous_resistance.Invalidate();
      if (heart_rate != null)
        heart_rate.Invalidate();
      if (left_heart_peak_elastance != null)
        left_heart_peak_elastance.Invalidate();
      if (right_heart_peak_elastance != null)
        right_heart_peak_elastance.Invalidate();
    }

    public void Copy(SECardiovascularMechanics from)
    {
      Clear();
      if(from.HasActive())
        SetActive(from.GetActive());
      default_type = from.default_type;
      if (from.HasArterialCompliance())
        GetArterialCompliance().Copy(from.GetArterialCompliance());
      if (from.HasArterialResistance())
        GetArterialResistance().Copy(from.GetArterialResistance());
      if (from.HasPulmonaryCompliance())
        GetPulmonaryCompliance().Copy(from.GetPulmonaryCompliance());
      if (from.HasPulmonaryResistance())
        GetPulmonaryResistance().Copy(from.GetPulmonaryResistance());
      if (from.HasSystemicResistance())
        GetSystemicResistance().Copy(from.GetSystemicResistance());
      if (from.HasSystemicCompliance())
        GetSystemicCompliance().Copy(from.GetSystemicCompliance());
      if (from.HasVenousCompliance())
        GetVenousCompliance().Copy(from.GetVenousCompliance());
      if (from.HasVenousResistance())
        GetVenousResistance().Copy(from.GetVenousResistance());
      if (from.HasHeartRate())
        GetHeartRate().Copy(from.GetHeartRate());
      if (from.HasLeftHeartPeakElastance())
        GetLeftHeartPeakElastance().Copy(from.GetLeftHeartPeakElastance());
      if (from.HasRightHeartPeakElastance())
        GetRightHeartPeakElastance().Copy(from.GetRightHeartPeakElastance());
    }

    public bool HasActive()
    {
      if (active == eSwitch.NullSwitch)
        return false;
      return true;
    }
    public eSwitch GetActive()
    {
      return active;
    }
    public void SetActive(eSwitch s)
    {
      active = s;
    }

    public eDefaultType GetDefaultType()
    {
      return default_type;
    }
    public void SetDefaultType(eDefaultType t)
    {
      default_type = t;
    }

    public bool HasArterialCompliance()
    {
      if (arterial_compliance != null)
        return arterial_compliance.IsValid();
      return false;
    }
    public SEScalarVolumePerPressure GetArterialCompliance()
    {
      if (arterial_compliance == null)
        arterial_compliance = new SEScalarVolumePerPressure();
      return arterial_compliance;
    }

    public bool HasArterialResistance()
    {
      if (arterial_resistance != null)
        return arterial_resistance.IsValid();
      return false;
    }
    public SEScalarPressureTimePerVolume GetArterialResistance()
    {
      if (arterial_resistance == null)
        arterial_resistance = new SEScalarPressureTimePerVolume();
      return arterial_resistance;
    }

    public bool HasPulmonaryCompliance()
    {
      if (pulmonary_compliance != null)
        return pulmonary_compliance.IsValid();
      return false;
    }
    public SEScalarVolumePerPressure GetPulmonaryCompliance()
    {
      if (pulmonary_compliance == null)
        pulmonary_compliance = new SEScalarVolumePerPressure();
      return pulmonary_compliance;
    }

    public bool HasPulmonaryResistance()
    {
      if (pulmonary_resistance != null)
        return pulmonary_resistance.IsValid();
      return false;
    }
    public SEScalarPressureTimePerVolume GetPulmonaryResistance()
    {
      if (pulmonary_resistance == null)
        pulmonary_resistance = new SEScalarPressureTimePerVolume();
      return pulmonary_resistance;
    }

    public bool HasSystemicResistance()
    {
      if (systemic_resistance != null)
        return systemic_resistance.IsValid();
      return false;
    }
    public SEScalarPressureTimePerVolume GetSystemicResistance()
    {
      if (systemic_resistance == null)
        systemic_resistance = new SEScalarPressureTimePerVolume();
      return systemic_resistance;
    }

    public bool HasSystemicCompliance()
    {
      if (systemic_compliance != null)
        return systemic_compliance.IsValid();
      return false;
    }
    public SEScalarVolumePerPressure GetSystemicCompliance()
    {
      if (systemic_compliance == null)
        systemic_compliance = new SEScalarVolumePerPressure();
      return systemic_compliance;
    }

    public bool HasVenousCompliance()
    {
      if (venous_compliance != null)
        return venous_compliance.IsValid();
      return false;
    }
    public SEScalarVolumePerPressure GetVenousCompliance()
    {
      if (venous_compliance == null)
        venous_compliance = new SEScalarVolumePerPressure();
      return venous_compliance;
    }

    public bool HasVenousResistance()
    {
      if (venous_resistance != null)
        return venous_resistance.IsValid();
      return false;
    }
    public SEScalarPressureTimePerVolume GetVenousResistance()
    {
      if (venous_resistance == null)
        venous_resistance = new SEScalarPressureTimePerVolume();
      return venous_resistance;
    }

    public bool HasHeartRate()
    {
      if (heart_rate != null)
        return heart_rate.IsValid();
      return false;
    }
    public SEScalarFrequency GetHeartRate()
    {
      if (heart_rate == null)
        heart_rate = new SEScalarFrequency();
      return heart_rate;
    }

    public bool HasLeftHeartPeakElastance()
    {
      if (left_heart_peak_elastance != null)
        return left_heart_peak_elastance.IsValid();
      return false;
    }
    public SEScalarPressurePerVolume GetLeftHeartPeakElastance()
    {
      if (left_heart_peak_elastance == null)
        left_heart_peak_elastance = new SEScalarPressurePerVolume();
      return left_heart_peak_elastance;
    }

    public bool HasRightHeartPeakElastance()
    {
      if (right_heart_peak_elastance != null)
        return right_heart_peak_elastance.IsValid();
      return false;
    }
    public SEScalarPressurePerVolume GetRightHeartPeakElastance()
    {
      if (right_heart_peak_elastance == null)
        right_heart_peak_elastance = new SEScalarPressurePerVolume();
      return right_heart_peak_elastance;
    }

    public override string ToString()
    {
      string str = "Cardiovascular Mechanics";
      str += "\n\tActive: "; if (HasActive()) str += active; else str += "Not Set";
      str += "\n\tDefaultType: " + eEnum.Name(GetDefaultType());
      str += "\n\tArterialCompliance: "; if (HasArterialCompliance()) str += arterial_compliance.ToString(); else str += "Not Set";
      str += "\n\tArterialResistance: "; if (HasArterialResistance()) str += arterial_resistance.ToString(); else str += "Not Set";
      str += "\n\tPulmonaryCompliance: "; if (HasPulmonaryCompliance()) str += pulmonary_compliance.ToString(); else str += "Not Set";
      str += "\n\tPulmonaryResistance: "; if (HasPulmonaryResistance()) str += pulmonary_resistance.ToString(); else str += "Not Set";
      str += "\n\tSystemicResistance: "; if (HasSystemicResistance()) str += systemic_resistance.ToString(); else str += "Not Set";
      str += "\n\tSystemicCompliance: "; if (HasSystemicCompliance()) str += systemic_compliance.ToString(); else str += "Not Set";
      str += "\n\tVenousCompliance: "; if (HasVenousCompliance()) str += venous_compliance.ToString(); else str += "Not Set";
      str += "\n\tVenousResistance: "; if (HasVenousResistance()) str += venous_resistance.ToString(); else str += "Not Set";
      str += "\n\tHeartRate: "; if (HasHeartRate()) str += heart_rate.ToString(); else str += "Not Set";
      str += "\n\tLeftHeartPeakElastance: "; if (HasLeftHeartPeakElastance()) str += left_heart_peak_elastance.ToString(); else str += "Not Set";
      str += "\n\tRightHeartPeakElastance: "; if (HasRightHeartPeakElastance()) str += right_heart_peak_elastance.ToString(); else str += "Not Set";
      return str;
    }

  }
}
/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

using System.Collections.Generic;

namespace Pulse.CDM
{
  public enum eThermalBurn_Compartment : int
  {
    None = 0,
    Head = 1,
    Neck = 2,
    AnteriorTrunk = 3,
    PosteriorTrunk = 4,
    RightUpperArm = 5,
    LeftUpperArm = 6,
    RightLowerArm = 7,
    LeftLowerArm = 8,
    RightHand = 9,
    LeftHand = 10,
    RightButtock = 11,
    LeftButtock = 12,
    Genitalia = 13,
    RightThigh = 14,
    LeftThigh = 15,
    RightLeg = 16,
    LeftLeg = 17,
    RightFoot = 18,
    LeftFoot = 19
  }

  public class SEBurnWound
  {
    protected SEScalar0To1 surface_area_fraction;
    protected SEScalarArea surface_area;
    protected SEScalar0To1 severity;

    public SEBurnWound()
    {
      surface_area_fraction = null;
      surface_area = null;
      severity = null;
    }

    public void Clear()
    {
      if (surface_area_fraction != null)
        surface_area_fraction.Invalidate();
      if (surface_area != null)
        surface_area.Invalidate();
      if (severity != null)
        severity.Invalidate();
    }

    public bool IsValid()
    {
      return (HasSurfaceAreaFraction() || HasSurfaceArea()) && HasSeverity();
    }

    public bool HasSurfaceAreaFraction()
    {
      return surface_area_fraction == null ? false : surface_area_fraction.IsValid();
    }
    public SEScalar0To1 GetSurfaceAreaFraction()
    {
      if (surface_area_fraction == null)
        surface_area_fraction = new SEScalar0To1();
      return surface_area_fraction;
    }

    public bool HasSurfaceArea()
    {
      return surface_area == null ? false : surface_area.IsValid();
    }
    public SEScalarArea GetSurfaceArea()
    {
      if (surface_area == null)
        surface_area = new SEScalarArea();
      return surface_area;
    }

    public bool HasSeverity()
    {
      return severity == null ? false : severity.IsValid();
    }
    public SEScalar0To1 GetSeverity()
    {
      if (severity == null)
        severity = new SEScalar0To1();
      return severity;
    }
  }

  public class SEThermalBurn : SEPatientAction
  {
    protected Dictionary<eThermalBurn_Compartment, SEBurnWound> wounds;
    protected SEScalar0To1 total_body_surface_area;
    protected SEScalar0To1 total_weighted_severity;

    public SEThermalBurn()
    {
      wounds = new Dictionary<eThermalBurn_Compartment, SEBurnWound>();
      total_body_surface_area = null;
      total_weighted_severity = null;
    }

    public override void Clear()
    {
      base.Clear();
      foreach (var wound in wounds.Values)
        wound.Clear();
      if (total_body_surface_area != null)
        total_body_surface_area.Invalidate();
      if (total_weighted_severity != null)
        total_weighted_severity.Invalidate();
    }

    public override bool IsValid()
    {
      return HasWound();
    }

    public bool HasWound()
    {
      foreach (var wound in wounds.Values)
        if (wound.IsValid())
          return true;
      return false;
    }

    public bool HasWound(eThermalBurn_Compartment cmpt)
    {
      if (!wounds.ContainsKey(cmpt))
        return false;
      return wounds[cmpt].IsValid();
    }

    public SEBurnWound GetWound(eThermalBurn_Compartment cmpt)
    {
      if (!wounds.ContainsKey(cmpt))
        wounds[cmpt] = new SEBurnWound();
      return wounds[cmpt];
    }

    public Dictionary<eThermalBurn_Compartment, SEBurnWound> GetWounds()
    {
      return wounds;
    }

    public bool HasTotalBodySurfaceArea()
    {
      return total_body_surface_area == null ? false : total_body_surface_area.IsValid();
    }
    public SEScalar0To1 GetTotalBodySurfaceArea()
    {
      if (total_body_surface_area == null)
        total_body_surface_area = new SEScalar0To1();
      return total_body_surface_area;
    }

    public bool HasTotalWeightedSeverity()
    {
      return total_weighted_severity == null ? false : total_weighted_severity.IsValid();
    }
    public SEScalar0To1 GetTotalWeightedSeverity()
    {
      if (total_weighted_severity == null)
        total_weighted_severity = new SEScalar0To1();
      return total_weighted_severity;
    }
  }
}

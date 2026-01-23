/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

package com.kitware.pulse.cdm.patient.actions;

import java.util.HashMap;
import java.util.Map;

import com.kitware.pulse.cdm.bind.PatientActions.ThermalBurnData;
import com.kitware.pulse.cdm.bind.PatientActions.ThermalBurnData.BurnWoundData;
import com.kitware.pulse.cdm.bind.PatientActions.ThermalBurnData.eCompartment;
import com.kitware.pulse.cdm.properties.SEScalar0To1;
import com.kitware.pulse.cdm.properties.SEScalarArea;

public class SEThermalBurn extends SEPatientAction
{
  private static final long serialVersionUID = 5765816542890265892L;

  public static class SEBurnWound
  {
    protected SEScalar0To1  surfaceAreaFraction;
    protected SEScalarArea  surfaceArea;
    protected SEScalar0To1  severity;

    public SEBurnWound()
    {
      surfaceAreaFraction = null;
      surfaceArea = null;
      severity = null;
    }

    public void clear()
    {
      if (surfaceAreaFraction != null)
        surfaceAreaFraction.invalidate();
      if (surfaceArea != null)
        surfaceArea.invalidate();
      if (severity != null)
        severity.invalidate();
    }

    public boolean isValid()
    {
      return (hasSurfaceAreaFraction() || hasSurfaceArea()) && hasSeverity();
    }

    public boolean hasSurfaceAreaFraction()
    {
      return surfaceAreaFraction == null ? false : surfaceAreaFraction.isValid();
    }
    public SEScalar0To1 getSurfaceAreaFraction()
    {
      if (surfaceAreaFraction == null)
        surfaceAreaFraction = new SEScalar0To1();
      return surfaceAreaFraction;
    }

    public boolean hasSurfaceArea()
    {
      return surfaceArea == null ? false : surfaceArea.isValid();
    }
    public SEScalarArea getSurfaceArea()
    {
      if (surfaceArea == null)
        surfaceArea = new SEScalarArea();
      return surfaceArea;
    }

    public boolean hasSeverity()
    {
      return severity == null ? false : severity.isValid();
    }
    public SEScalar0To1 getSeverity()
    {
      if (severity == null)
        severity = new SEScalar0To1();
      return severity;
    }
  }

  protected Map<eCompartment, SEBurnWound> wounds;
  protected SEScalar0To1 totalBodySurfaceArea;
  protected SEScalar0To1 totalWeightedSeverity;

  public SEThermalBurn()
  {
    wounds = new HashMap<eCompartment, SEBurnWound>();
    totalBodySurfaceArea = null;
    totalWeightedSeverity = null;
  }

  public void copy(SEThermalBurn other)
  {
    if(this==other)
      return;
    super.copy(other);
    wounds.clear();
    for (Map.Entry<eCompartment, SEBurnWound> entry : other.wounds.entrySet())
    {
      SEBurnWound wound = getWound(entry.getKey());
      SEBurnWound otherWound = entry.getValue();
      if (otherWound.hasSurfaceAreaFraction())
        wound.getSurfaceAreaFraction().set(otherWound.getSurfaceAreaFraction());
      if (otherWound.hasSurfaceArea())
        wound.getSurfaceArea().set(otherWound.getSurfaceArea());
      if (otherWound.hasSeverity())
        wound.getSeverity().set(otherWound.getSeverity());
    }
    if (other.hasTotalBodySurfaceArea())
      getTotalBodySurfaceArea().set(other.getTotalBodySurfaceArea());
    if (other.hasTotalWeightedSeverity())
      getTotalWeightedSeverity().set(other.getTotalWeightedSeverity());
  }

  @Override
  public void clear()
  {
    super.clear();
    for (SEBurnWound wound : wounds.values())
      wound.clear();
    if (totalBodySurfaceArea != null)
      totalBodySurfaceArea.invalidate();
    if (totalWeightedSeverity != null)
      totalWeightedSeverity.invalidate();
  }

  @Override
  public boolean isValid()
  {
    return hasWound();
  }

  public static void load(ThermalBurnData src, SEThermalBurn dst)
  {
    SEPatientAction.load(src.getPatientAction(), dst);
    for (BurnWoundData woundData : src.getWoundsList())
    {
      SEBurnWound wound = dst.getWound(woundData.getCompartment());
      if (woundData.hasSurfaceAreaFraction())
        SEScalar0To1.load(woundData.getSurfaceAreaFraction(), wound.getSurfaceAreaFraction());
      else if (woundData.hasSurfaceArea())
        SEScalarArea.load(woundData.getSurfaceArea(), wound.getSurfaceArea());
      if (woundData.hasSeverity())
        SEScalar0To1.load(woundData.getSeverity(), wound.getSeverity());
    }
    if (src.hasTotalBodySurfaceArea())
      SEScalar0To1.load(src.getTotalBodySurfaceArea(), dst.getTotalBodySurfaceArea());
    if (src.hasTotalWeightedSeverity())
      SEScalar0To1.load(src.getTotalWeightedSeverity(), dst.getTotalWeightedSeverity());
  }

  public static ThermalBurnData unload(SEThermalBurn src)
  {
    ThermalBurnData.Builder dst = ThermalBurnData.newBuilder();
    unload(src, dst);
    return dst.build();
  }

  protected static void unload(SEThermalBurn src, ThermalBurnData.Builder dst)
  {
    SEPatientAction.unload(src, dst.getPatientActionBuilder());
    for (Map.Entry<eCompartment, SEBurnWound> entry : src.wounds.entrySet())
    {
      if (entry.getValue().isValid())
      {
        BurnWoundData.Builder woundData = BurnWoundData.newBuilder();
        woundData.setCompartment(entry.getKey());
        if (entry.getValue().hasSurfaceAreaFraction())
          woundData.setSurfaceAreaFraction(SEScalar0To1.unload(entry.getValue().surfaceAreaFraction));
        else if (entry.getValue().hasSurfaceArea())
          woundData.setSurfaceArea(SEScalarArea.unload(entry.getValue().surfaceArea));
        if (entry.getValue().hasSeverity())
          woundData.setSeverity(SEScalar0To1.unload(entry.getValue().severity));
        dst.addWounds(woundData);
      }
    }
    if (src.hasTotalBodySurfaceArea())
      dst.setTotalBodySurfaceArea(SEScalar0To1.unload(src.totalBodySurfaceArea));
    if (src.hasTotalWeightedSeverity())
      dst.setTotalWeightedSeverity(SEScalar0To1.unload(src.totalWeightedSeverity));
  }

  public boolean hasWound()
  {
    for (SEBurnWound wound : wounds.values())
      if (wound.isValid())
        return true;
    return false;
  }

  public boolean hasWound(eCompartment cmpt)
  {
    if (!wounds.containsKey(cmpt))
      return false;
    return wounds.get(cmpt).isValid();
  }

  public SEBurnWound getWound(eCompartment cmpt)
  {
    if (!wounds.containsKey(cmpt))
      wounds.put(cmpt, new SEBurnWound());
    return wounds.get(cmpt);
  }

  public Map<eCompartment, SEBurnWound> getWounds()
  {
    return wounds;
  }

  public boolean hasTotalBodySurfaceArea()
  {
    return totalBodySurfaceArea == null ? false : totalBodySurfaceArea.isValid();
  }
  public SEScalar0To1 getTotalBodySurfaceArea()
  {
    if (totalBodySurfaceArea == null)
      totalBodySurfaceArea = new SEScalar0To1();
    return totalBodySurfaceArea;
  }

  public boolean hasTotalWeightedSeverity()
  {
    return totalWeightedSeverity == null ? false : totalWeightedSeverity.isValid();
  }
  public SEScalar0To1 getTotalWeightedSeverity()
  {
    if (totalWeightedSeverity == null)
      totalWeightedSeverity = new SEScalar0To1();
    return totalWeightedSeverity;
  }

  @Override
  public String toString()
  {
    StringBuilder sb = new StringBuilder();
    sb.append("ThermalBurn");
    if (hasTotalBodySurfaceArea())
      sb.append("\n\tTotalBodySurfaceArea=").append(getTotalBodySurfaceArea());
    if (hasTotalWeightedSeverity())
      sb.append("\n\tTotalWeightedSeverity=").append(getTotalWeightedSeverity());
    for (Map.Entry<eCompartment, SEBurnWound> entry : wounds.entrySet())
    {
      if (entry.getValue().isValid())
      {
        sb.append("\n\t").append(entry.getKey()).append(":");
        if (entry.getValue().hasSurfaceAreaFraction())
          sb.append(" AreaFraction=").append(entry.getValue().getSurfaceAreaFraction());
        if (entry.getValue().hasSurfaceArea())
          sb.append(" Area=").append(entry.getValue().getSurfaceArea());
        sb.append(" Severity=").append(entry.getValue().getSeverity());
      }
    }
    return sb.toString();
  }
}

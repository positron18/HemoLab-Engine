/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

package com.kitware.pulse.cdm.patient.actions;

import com.kitware.pulse.cdm.bind.PatientActions.AcuteAnemiaData;
import com.kitware.pulse.cdm.properties.SEScalar0To1;

public class SEAcuteAnemia extends SEPatientAction
{
  private static final long serialVersionUID = 1086982565287954008L;
  
  protected SEScalar0To1 reductionFactor;
  
  public SEAcuteAnemia()
  {
    reductionFactor = null;
  }
  
  @Override
  public void clear()
  {
    super.clear();
    if (reductionFactor != null)
      reductionFactor.invalidate();
  }
  
  public void copy(SEAcuteAnemia other)
  {
    if(this==other)
      return;
    super.copy(other);
    if (other.reductionFactor != null)
      getReductionFactor().set(other.getReductionFactor());
    else if (reductionFactor != null)
      reductionFactor.invalidate();
  }
  
  @Override
  public boolean isValid()
  {
    return hasReductionFactor();
  }
  
  public static void load(AcuteAnemiaData src, SEAcuteAnemia dst) 
  {
    SEPatientAction.load(src.getPatientAction(), dst);
    if(src.hasReductionFactor())
      SEScalar0To1.load(src.getReductionFactor(),dst.getReductionFactor());
  }
  
  public static AcuteAnemiaData unload(SEAcuteAnemia src)
  {
    AcuteAnemiaData.Builder dst = AcuteAnemiaData.newBuilder();
    unload(src,dst);
    return dst.build();
  }
  
  protected static void unload(SEAcuteAnemia src, AcuteAnemiaData.Builder dst)
  {
    SEPatientAction.unload(src,dst.getPatientActionBuilder());
    if (src.hasReductionFactor())
      dst.setReductionFactor(SEScalar0To1.unload(src.reductionFactor));
  }
  
  public boolean hasReductionFactor()
  {
    return reductionFactor == null ? false : reductionFactor.isValid();
  }
  public SEScalar0To1 getReductionFactor()
  {
    if (reductionFactor == null)
      reductionFactor = new SEScalar0To1();
    return reductionFactor;
  }

  @Override
  public String toString()
  {
    if (reductionFactor != null)
      return "Acute Anemia" 
          + "\n\tReduction Factor: " + getReductionFactor();
    else
      return "Action not specified properly";
  }
}
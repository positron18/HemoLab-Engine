/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

package com.kitware.pulse.cdm.patient.actions;

import com.kitware.pulse.cdm.bind.PatientActions.ArrhythmiaData;
import com.kitware.pulse.cdm.bind.PatientActions.eDefibrillate;
import com.kitware.pulse.cdm.bind.Physiology.eHeartRhythm;

public class SEArrhythmia extends SEPatientAction
{
  private static final long serialVersionUID = 875699095552953525L;
  
  protected eDefibrillate defibrillation;
  protected eHeartRhythm rhythm;
  
  public SEArrhythmia()
  {
    defibrillation = eDefibrillate.NoShock;
    rhythm = eHeartRhythm.NormalSinus;
  }
  
  public void copy(SEArrhythmia other)
  {
    if(this==other)
      return;
    super.copy(other);
    defibrillation = other.defibrillation;
    rhythm = other.rhythm;
  }
  
  @Override
  public void clear()
  {
    super.clear();
    defibrillation = eDefibrillate.NoShock;
    rhythm = eHeartRhythm.NormalSinus;
  }
  
  @Override
  public boolean isValid()
  {
    return true;
  }
  
  public static void load(ArrhythmiaData src, SEArrhythmia dst)
  {
    SEPatientAction.load(src.getPatientAction(), dst);
    if(src.getDefibrillation()!=eDefibrillate.UNRECOGNIZED)
      dst.defibrillation = src.getDefibrillation();
    if(src.getRhythm()!=eHeartRhythm.UNRECOGNIZED)
    	dst.rhythm = src.getRhythm();
  }
  
  public static ArrhythmiaData unload(SEArrhythmia src)
  {
    ArrhythmiaData.Builder dst = ArrhythmiaData.newBuilder();
    unload(src,dst);
    return dst.build();
  }
  
  protected static void unload(SEArrhythmia src, ArrhythmiaData.Builder dst)
  {
    SEPatientAction.unload(src,dst.getPatientActionBuilder());
    dst.setDefibrillation(src.defibrillation);
    dst.setRhythm(src.rhythm);
  }
  
  public eDefibrillate getDefibrillation()
  {
    return defibrillation;
  }
  public void setDefibrillation(eDefibrillate d)
  {
  	this.defibrillation = d;
  }
  public boolean hasDefibrillation()
  {
    return defibrillation != null;
  }
  
  public eHeartRhythm getRhythm()
  {
    return rhythm;
  }
  public void setRhythm(eHeartRhythm t)
  {
    this.rhythm = t;
  }
  public boolean hasRhythm()
  {
    return rhythm != null;
  }
  
  @Override
  public String toString()
  {
    return "Arrhythmia : "
        + "\n\tDefibrillation: " + getDefibrillation()
        + "\n\tRhythm: " + getRhythm();
  }
}

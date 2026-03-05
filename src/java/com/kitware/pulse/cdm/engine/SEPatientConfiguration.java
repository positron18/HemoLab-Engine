/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

package com.kitware.pulse.cdm.engine;

import java.util.ArrayList;
import java.util.List;

import com.kitware.pulse.cdm.bind.Engine.AnyConditionData;
import com.kitware.pulse.cdm.bind.Engine.PatientConfigurationData;
import com.kitware.pulse.cdm.conditions.SECondition;
import com.kitware.pulse.cdm.patient.SEPatient;

public class SEPatientConfiguration 
{
  protected SEPatient                     patient;
  protected String                        patientFile;
  protected List<SECondition>             conditions;
  protected String                        dataRootDir="./";
  protected boolean                       disableBounds;
  
  public SEPatientConfiguration()
  {
    this.patient = null;
    this.patientFile = "";
    this.conditions = new ArrayList<>();
    this.disableBounds = false;
  }
  
  public void clear() 
  {
    if(patient != null)
      patient.clear();
    patientFile = "";
    conditions.clear();
    disableBounds = false;
  }
  
  public static void load(PatientConfigurationData src, SEPatientConfiguration dst)
  {
    dst.clear();
    
    switch(src.getPatientTypeCase())
    {
    case PATIENT:
    {
      SEPatient.load(src.getPatient(),dst.getPatient());
      break;
    }
    case PATIENTFILE:
      dst.setPatientFile(src.getPatientFile());
    default: // do nothing
    }
    
    for(AnyConditionData cData : src.getConditions().getAnyConditionList())
      dst.conditions.add(SECondition.ANY2CDM(cData));
    dst.setDataRootDir(src.getDataRoot());
    dst.DisableBounds(src.getDisableBounds());
  }
  
  public static PatientConfigurationData unload(SEPatientConfiguration src)
  {
    PatientConfigurationData.Builder dst = PatientConfigurationData.newBuilder();
    unload(src,dst);
    return dst.build();
  }
  protected static void unload(SEPatientConfiguration src, PatientConfigurationData.Builder dst)
  {
    if(src.hasPatientFile())
      dst.setPatientFile(src.patientFile);
    else if(src.hasPatient())
      dst.setPatient(SEPatient.unload(src.patient));
    if(src.conditions.size()>0)
    {
      for(SECondition c : src.conditions)
        dst.getConditionsBuilder().addAnyCondition(SECondition.CDM2ANY(c));
    }
    dst.setDataRoot(src.dataRootDir);
    dst.setDisableBounds(src.disableBounds);
  }
  
  public boolean isValid()
  {
    if (!hasPatientFile()&&!hasPatient())
      return false;
   return true;
  }
  
  public void setDataRootDir(String dir)
  {
    dataRootDir = dir;
  }
  public String getDataRootDir()
  {
    return dataRootDir;
  }
  
  public SEPatient getPatient()
  {
    if(patient == null)
      this.patient = new SEPatient();
    return patient;
  }
  public boolean hasPatient()
  {
    return patient==null ? false : true;
  }
  
  public String getPatientFile()
  {
    return patientFile;
  }
  public void setPatientFile(String patientFile)
  {
    this.patientFile = patientFile;
  }
  public boolean hasPatientFile()
  {
    return patientFile.isEmpty() ? false : true;
  }
  
  public List<SECondition> getConditions() 
  {
    return conditions;
  }
  
  public boolean BoundsDisabled()
  {
    return disableBounds;
  }
  public void DisableBounds(boolean b)
  {
    disableBounds = b;
  }
}

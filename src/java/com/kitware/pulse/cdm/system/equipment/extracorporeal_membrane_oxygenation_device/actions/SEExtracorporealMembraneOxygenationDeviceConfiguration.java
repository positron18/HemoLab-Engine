/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

package com.kitware.pulse.cdm.system.equipment.extracorporeal_membrane_oxygenation_device.actions;

import com.kitware.pulse.cdm.bind.ExtracorporealMembraneOxygenationDeviceActions.ExtracorporealMembraneOxygenationDeviceConfigurationData;
import com.kitware.pulse.cdm.system.equipment.extracorporeal_membrane_oxygenation_device.SEExtracorporealMembraneOxygenationDeviceSettings;
import com.kitware.pulse.utilities.Log;

public class SEExtracorporealMembraneOxygenationDeviceConfiguration extends SEExtracorporealMembraneOxygenationDeviceAction
{

  private static final long serialVersionUID = -1487014080271791164L;
  protected SEExtracorporealMembraneOxygenationDeviceSettings settings=null;
  protected String                         settingsFile="";
  
  public SEExtracorporealMembraneOxygenationDeviceConfiguration()
  {
    
  }
  
  public SEExtracorporealMembraneOxygenationDeviceConfiguration(SEExtracorporealMembraneOxygenationDeviceConfiguration other)
  {
    this();
    copy(other);
  }
  
  public void copy(SEExtracorporealMembraneOxygenationDeviceConfiguration other)
  {
    if(this==other)
      return;
    super.copy(other);
    if(other.settings!=null)
      this.getSettings().copy(other.settings);
    this.settingsFile=other.settingsFile;
  }
  
  @Override
  public void clear()
  {
    super.clear();
    
    if (this.settings != null)
      this.settings.clear();
    this.settingsFile="";
  }
  
  @Override
  public boolean isValid()
  {
    return hasSettings() || hasSettingsFile();
  }
  
  public static void load(ExtracorporealMembraneOxygenationDeviceConfigurationData src, SEExtracorporealMembraneOxygenationDeviceConfiguration dst)
  {
    SEExtracorporealMembraneOxygenationDeviceAction.load(src.getExtracorporealMembraneOxygenationDeviceAction(),dst);
    switch(src.getOptionCase())
    {
    case SETTINGSFILE:
      dst.settingsFile = src.getSettingsFile();
      break;
    case SETTINGS:
      SEExtracorporealMembraneOxygenationDeviceSettings.load(src.getSettings(),dst.getSettings());
      break;
    default:
    	Log.error("Unknown ExtracorporealMembraneOxygenationDeviceConfigurationData Option");
    }
  }
  public static ExtracorporealMembraneOxygenationDeviceConfigurationData unload(SEExtracorporealMembraneOxygenationDeviceConfiguration src)
  {
    ExtracorporealMembraneOxygenationDeviceConfigurationData.Builder dst = ExtracorporealMembraneOxygenationDeviceConfigurationData.newBuilder();
    unload(src,dst);
    return dst.build();
  }
  protected static void unload(SEExtracorporealMembraneOxygenationDeviceConfiguration src, ExtracorporealMembraneOxygenationDeviceConfigurationData.Builder dst)
  {
    SEExtracorporealMembraneOxygenationDeviceAction.unload(src, dst.getExtracorporealMembraneOxygenationDeviceActionBuilder());
    if(src.hasSettingsFile())
      dst.setSettingsFile(src.settingsFile);
    else if(src.hasSettings())
      dst.setSettings(SEExtracorporealMembraneOxygenationDeviceSettings.unload(src.settings));
  }
  
  public boolean hasSettings()
  {
    return this.settings!=null;
  }
  public SEExtracorporealMembraneOxygenationDeviceSettings getSettings()
  {
    if(this.settings==null)
      this.settings=new SEExtracorporealMembraneOxygenationDeviceSettings();
    return this.settings;
  }
  
  public boolean hasSettingsFile()
  {
    return this.settingsFile!=null&&!this.settingsFile.isEmpty();
  }
  public String getSettingsFile()
  {
    return this.settingsFile;
  }
  public void setSettingsFile(String s)
  {
    this.settingsFile = s;
  }
  
  @Override
  public String toString()
  {
    String str = "ECMO Configuration";
    if(this.hasSettingsFile())
      str +="\n\tSettings File: "+this.settingsFile;
    else if(hasSettings())
    {
      str += settings.toString();
    }
    
    return str;
  }
}
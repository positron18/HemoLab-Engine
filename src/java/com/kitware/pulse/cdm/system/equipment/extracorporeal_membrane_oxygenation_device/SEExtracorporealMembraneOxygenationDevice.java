/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

package com.kitware.pulse.cdm.system.equipment.extracorporeal_membrane_oxygenation_device;

import com.kitware.pulse.cdm.properties.*;
import com.kitware.pulse.cdm.system.equipment.SEEquipment;

public class SEExtracorporealMembraneOxygenationDevice implements SEEquipment
{
  protected SEExtracorporealMembraneOxygenationDeviceSettings                    settings;

  public SEExtracorporealMembraneOxygenationDevice()
  {
    settings = null;
  }

  @Override
  public void clear()
  {
    if (settings != null)
      settings.clear();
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
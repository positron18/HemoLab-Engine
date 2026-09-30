/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

package com.kitware.pulse.cdm.system.equipment.extracorporeal_membrane_oxygenation_device.actions;

import com.kitware.pulse.cdm.bind.ExtracorporealMembraneOxygenationDeviceActions.ExtracorporealMembraneOxygenationDeviceActionData;
import com.kitware.pulse.cdm.system.equipment.SEEquipmentAction;

public abstract class SEExtracorporealMembraneOxygenationDeviceAction extends SEEquipmentAction
{

  private static final long serialVersionUID = -7237768261378630458L;

  public SEExtracorporealMembraneOxygenationDeviceAction()
  {
    
  }
  
  public void copy(SEExtracorporealMembraneOxygenationDeviceAction other)
  {
    if (this == other)
      return;
    super.copy(other);
  }
  
  @Override
  public void clear()
  {
    super.clear();
  }
  
  public static void load(ExtracorporealMembraneOxygenationDeviceActionData src, SEExtracorporealMembraneOxygenationDeviceAction dst) 
  {
    SEEquipmentAction.load(src.getEquipmentAction(), dst);
  }
  protected static void unload(SEExtracorporealMembraneOxygenationDeviceAction src, ExtracorporealMembraneOxygenationDeviceActionData.Builder dst)
  {
    SEEquipmentAction.unload(src, dst.getEquipmentActionBuilder());
  }
  
  @Override
  public abstract String toString();
}

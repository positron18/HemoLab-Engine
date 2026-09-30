/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/
#include "cdm/CommonDefs.h"
#include "cdm/system/equipment/extracorporeal_membrane_oxygenation_device/actions/SEExtracorporealMembraneOxygenationDeviceAction.h"
#include "cdm/substance/SESubstanceManager.h"

SEExtracorporealMembraneOxygenationDeviceAction::SEExtracorporealMembraneOxygenationDeviceAction(Logger* logger) : SEEquipmentAction(logger)
{

}

SEExtracorporealMembraneOxygenationDeviceAction::~SEExtracorporealMembraneOxygenationDeviceAction()
{

}

void SEExtracorporealMembraneOxygenationDeviceAction::Clear()
{
  SEEquipmentAction::Clear();
}

bool SEExtracorporealMembraneOxygenationDeviceAction::IsValid() const
{
  return SEEquipmentAction::IsValid();
}

/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once
#include "cdm/properties/SEScalar.h"
#include "cdm/system/equipment/SEEquipment.h"
#include "cdm/system/equipment/extracorporeal_membrane_oxygenation_device/SEExtracorporealMembraneOxygenationDeviceSettings.h"

class CDM_DECL SEExtracorporealMembraneOxygenationDevice : public SEEquipment
{
  friend class PBExtracorporealMembraneOxygenationDevice;//friend the serialization class
public:

  SEExtracorporealMembraneOxygenationDevice(Logger* logger);
  virtual ~SEExtracorporealMembraneOxygenationDevice();

  void Clear() override;
  virtual void TurnOff();

protected:
  /** @name StateChange
  *   @brief - This method is called when ever there is a state change
  *            Specically a new file has been loaded, configuration action, or the system reset
  *            Engine specific methodology can then update their logic.
  */
  virtual void StateChange() {};

public:

  const SEScalar* GetScalar(const std::string& name) override;

  virtual bool HasSettings() const;
  virtual SEExtracorporealMembraneOxygenationDeviceSettings& GetSettings();
  virtual const SEExtracorporealMembraneOxygenationDeviceSettings* GetSettings() const;
  virtual void RemoveSettings();

protected:

  SEExtracorporealMembraneOxygenationDeviceSettings*    m_Settings;
};

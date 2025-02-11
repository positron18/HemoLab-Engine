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

  virtual bool HasBagVolume() const;
  virtual SEScalarVolume& GetBagVolume();
  virtual double GetBagVolume(const VolumeUnit& unit) const;

  virtual bool HasBloodFlow() const;
  virtual SEScalarVolumePerTime& GetBloodFlow();
  virtual double GetBloodFlow(const VolumePerTimeUnit& unit) const;

  virtual bool HasDrainagePressure() const;
  virtual SEScalarPressure& GetDrainagePressure();
  virtual double GetDrainagePressure(const PressureUnit& unit) const;

  virtual bool HasHemoglobinConcentration() const;
  virtual SEScalarMassPerVolume& GetHemoglobinConcentration();
  virtual double GetHemoglobinConcentration(const MassPerVolumeUnit& unit) const;

  virtual bool HasInletOxygenSaturation() const;
  virtual SEScalar0To1& GetInletOxygenSaturation();
  virtual double GetInletOxygenSaturation() const;

  virtual bool HasInletPressure() const;
  virtual SEScalarPressure& GetInletPressure();
  virtual double GetInletPressure(const PressureUnit& unit) const;

  virtual bool HasHydraulicTransmembranePressureGradient() const;
  virtual SEScalarPressure& GetHydraulicTransmembranePressureGradient();
  virtual double GetHydraulicTransmembranePressureGradient(const PressureUnit& unit) const;

  virtual bool HasMembraneLungOxygenContribution() const;
  virtual SEScalarVolumePerTime& GetMembraneLungOxygenContribution();
  virtual double GetMembraneLungOxygenContribution(const VolumePerTimeUnit& unit) const;

  virtual bool HasMembraneLungCarbonDioxideContribution() const;
  virtual SEScalarVolumePerTime& GetMembraneLungCarbonDioxideContribution();
  virtual double GetMembraneLungCarbonDioxideContribution(const VolumePerTimeUnit& unit) const;

  virtual bool HasOutletOxygenSaturation() const;
  virtual SEScalar0To1& GetOutletOxygenSaturation();
  virtual double GetOutletOxygenSaturation() const;

  virtual bool HasOutletPressure() const;
  virtual SEScalarPressure& GetOutletPressure();
  virtual double GetOutletPressure(const PressureUnit& unit) const;

  virtual bool HasSweepGasFlow() const;
  virtual SEScalarVolumePerTime& GetSweepGasFlow();
  virtual double GetSweepGasFlow(const VolumePerTimeUnit& unit) const;

  virtual bool HasTransmembranePressureGradient() const;
  virtual SEScalarPressure& GetTransmembranePressureGradient();
  virtual double GetTransmembranePressureGradient(const PressureUnit& unit) const;

  virtual bool HasSettings() const;
  virtual SEExtracorporealMembraneOxygenationDeviceSettings& GetSettings();
  virtual const SEExtracorporealMembraneOxygenationDeviceSettings* GetSettings() const;
  virtual void RemoveSettings();

protected:

  SEScalarVolume*                    m_BagVolume;
  SEScalarVolumePerTime*             m_BloodFlow;
  SEScalarPressure*                  m_DrainagePressure;
  SEScalarMassPerVolume*             m_HemoglobinConcentration;
  SEScalar0To1*                      m_InletOxygenSaturation;
  SEScalarPressure*                  m_InletPressure;
  SEScalarPressure*                  m_HydraulicTransmembranePressureGradient;
  SEScalarVolumePerTime*             m_MembraneLungOxygenContribution;
  SEScalarVolumePerTime*             m_MembraneLungCarbonDioxideContribution;
  SEScalar0To1*                      m_OutletOxygenSaturation;
  SEScalarPressure*                  m_OutletPressure;
  SEScalarVolumePerTime*             m_SweepGasFlow;
  SEScalarPressure*                  m_TransmembranePressureGradient;

  SEExtracorporealMembraneOxygenationDeviceSettings*    m_Settings;
};

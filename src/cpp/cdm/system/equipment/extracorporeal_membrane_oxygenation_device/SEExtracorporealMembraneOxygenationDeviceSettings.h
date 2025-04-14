/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once
#include "cdm/CommonDefs.h"
#include "cdm/substance/SESubstanceManager.h"
#include "cdm/substance/SESubstanceConcentration.h"
#include "cdm/substance/SESubstanceFraction.h"
#include "cdm/engine/SEAction.h"

class SEExtracorporealMembraneOxygenationDeviceConfiguration;

// Keep enums in sync with appropriate schema/cdm/ExtracorporealMembraneOxygenationDevice.proto file !!
enum class eExtracorporealMembraneOxygenationDevice_CannulationLocation { NullCannulationLocation=0,
                                       InternalJugular,
                                       RightFemoralVein,
                                       LeftFemoralVein,
                                       RightSubclavianVein,
                                       LeftSubclavianVein };
extern CDM_DECL const std::string& eExtracorporealMembraneOxygenationDevice_CannulationLocation_Name(eExtracorporealMembraneOxygenationDevice_CannulationLocation m);

class CDM_DECL SEExtracorporealMembraneOxygenationDeviceSettings : public Loggable
{
  friend class PBExtracorporealMembraneOxygenationDevice;//friend the serialization class
public:

  SEExtracorporealMembraneOxygenationDeviceSettings(Logger* logger);
  virtual ~SEExtracorporealMembraneOxygenationDeviceSettings();

  virtual void Clear();

  bool SerializeToString(std::string& output, eSerializationFormat m) const;
  bool SerializeToFile(const std::string& filename) const;
  bool SerializeFromString(const std::string& src, eSerializationFormat m, const SESubstanceManager& subMgr);
  bool SerializeFromFile(const std::string& filename, const SESubstanceManager& subMgr);

  virtual void Merge(const SEExtracorporealMembraneOxygenationDeviceSettings& from);
  virtual void ProcessConfiguration(SEExtracorporealMembraneOxygenationDeviceConfiguration& config, SESubstanceManager& subMgr);

  virtual const SEScalar* GetScalar(const std::string& name);

  virtual bool HasInflowLocation() const;
  virtual eExtracorporealMembraneOxygenationDevice_CannulationLocation GetInflowLocation() const;
  virtual void SetInflowLocation(eExtracorporealMembraneOxygenationDevice_CannulationLocation c);

  virtual bool HasOutflowLocation() const;
  virtual eExtracorporealMembraneOxygenationDevice_CannulationLocation GetOutflowLocation() const;
  virtual void SetOutflowLocation(eExtracorporealMembraneOxygenationDevice_CannulationLocation c);

  virtual bool HasOxygenatorVolume() const;
  virtual SEScalarVolume& GetOxygenatorVolume();
  virtual double GetOxygenatorVolume(const VolumeUnit& unit) const;

  virtual bool HasTransfusionFlow() const;
  virtual SEScalarVolumePerTime& GetTransfusionFlow();
  virtual double GetTransfusionFlow(const VolumePerTimeUnit& unit) const;

  bool HasSubstanceConcentrations() const;
  bool HasSubstanceConcentration(const SESubstance& substance) const;
  const std::vector<SESubstanceConcentration*>& GetSubstanceConcentrations();
  const std::vector<const SESubstanceConcentration*> GetSubstanceConcentrations() const;
  SESubstanceConcentration& GetSubstanceConcentration(const SESubstance& substance);
  const SESubstanceConcentration* GetSubstanceConcentration(const SESubstance& substance) const;
  void RemoveSubstanceConcentration(const SESubstance& substance);
  void RemoveSubstanceConcentrations();

  virtual bool HasSubstanceCompound() const;
  virtual void SetSubstanceCompound(const SESubstanceCompound& c);
  virtual const SESubstanceCompound* GetSubstanceCompound() const;
  virtual void RemoveSubstanceCompound();

protected:

  eExtracorporealMembraneOxygenationDevice_CannulationLocation m_InflowLocation;
  eExtracorporealMembraneOxygenationDevice_CannulationLocation m_OutflowLocation;
  SEScalarVolume*                                              m_OxygenatorVolume;
  SEScalarVolumePerTime*                                       m_TransfusionFlow;
  const SESubstanceCompound*                                   m_SubstanceCompound;

  std::vector<SESubstanceConcentration*>                       m_SubstanceConcentrations;
};

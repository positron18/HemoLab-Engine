/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "engine/PulseEngineThunk.h"
#include "engine/PulseScenarioExec.h"
#include "engine/human_adult/whole_body/Engine.h"
#include "engine/human_adult/hemodynamics/Engine.h"
#include "engine/human_adult/ventilation_mechanics/Engine.h"
#include "cdm/patient/SEPatient.h"

PulseEngineThunk::PulseEngineThunk(eModelType t, const std::string& dataDir) : PhysiologyEngineThunk(dataDir)
{
  m_Type = t;
  AllocateEngine();
  m_Engine->GetLogger()->LogToConsole(false);
  m_Engine->GetLogger()->AddForward(this);
  m_Config = new PulseConfiguration(m_Engine->GetLogger());
}
PulseEngineThunk::~PulseEngineThunk()
{
  delete m_Config;
}

bool PulseEngineThunk::IsValidPatient(std::string const& patient, eSerializationFormat format)
{
  SEPatient p(m_Engine->GetLogger());
  if (!p.SerializeFromString(patient, format))
    return false;
  // All engines as of now use this patient check
  return pulse::human_adult_whole_body::SetupPatient(p);
}

bool PulseEngineThunk::SetConfigurationOverride(std::string const& cfg, eSerializationFormat format)
{
  if (cfg.empty())
    return m_Engine->SetConfigurationOverride(nullptr);

  if (!m_Config->SerializeFromString(cfg, format, *m_SubMgr))
  {
    m_Engine->GetLogger()->Error("Unable to load engine configuration string");
    return false;
  }
  return m_Engine->SetConfigurationOverride(m_Config);
}

bool PulseEngineThunk::ExecuteScenario(std::string const& sceExecOpts, eSerializationFormat format, Logger* logger)
{
  PulseScenarioExec opts(logger);
  if (!opts.SerializeFromString(sceExecOpts, format))
    return false;
  if (logger == nullptr)// No logger provided, so log per the opts
    opts.GetLogger()->LogToConsole(opts.LogToConsole() == eSwitch::On);
  return opts.Execute();
}

void PulseEngineThunk::AllocateEngine()
{
  m_Engine = CreatePulseEngine(m_Type);
}

std::unique_ptr<PhysiologyEngine> CreatePulseEngine(eModelType type, Logger* logger)
{
  switch (type)
  {
  case eModelType::HumanAdultWholeBody:
    return std::make_unique<pulse::human_adult_whole_body::Engine>(logger);
  case eModelType::HumanAdultHemodynamics:
    return std::make_unique<pulse::human_adult_hemodynamics::Engine>(logger);
  case eModelType::HumanAdultVentilationMechanics:
    return std::make_unique<pulse::human_adult_ventilation_mechanics::Engine>(logger);
  default:
    throw CommonDataModelException("Unsupported Physiology Engine Type");
  }
}

bool eModelType_ValueOf(const std::string s, eModelType& t)
{
  if (s == "HumanAdultWholeBody")
    t = eModelType::HumanAdultWholeBody;
  else if (s == "HumanAdultHemodynamics")
    t = eModelType::HumanAdultHemodynamics;
  else if (s == "HumanAdultVentilationMechanics")
    t = eModelType::HumanAdultVentilationMechanics;
  else
    return false;
  return true;
}

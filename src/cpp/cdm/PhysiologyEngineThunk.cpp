/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "cdm/CommonDefs.h"
#include "cdm/PhysiologyEngineThunk.h"

#include "cdm/io/protobuf/PBEvents.h"
#include "cdm/patient/SEPatient.h"
#include "cdm/patient/assessments/SEArterialBloodGasTest.h"
#include "cdm/patient/assessments/SECompleteBloodCount.h"
#include "cdm/patient/assessments/SEComprehensiveMetabolicPanel.h"
#include "cdm/patient/assessments/SEUrinalysis.h"
#include "cdm/engine/SEAction.h"
#include "cdm/engine/SEDataRequest.h"
#include "cdm/engine/SEDataRequestManager.h"
#include "cdm/engine/SEActionManager.h"
#include "cdm/engine/SEConditionManager.h"
#include "cdm/engine/SEDataRequestTracker.h"
#include "cdm/engine/SEEngineConfiguration.h"
#include "cdm/engine/SEPatientConfiguration.h"
#include "cdm/substance/SESubstance.h"
#include "cdm/substance/SESubstanceManager.h"
#include "cdm/properties/SEScalarElectricPotential.h"
#include "cdm/properties/SEScalarFrequency.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarTemperature.h"
#include "cdm/properties/SEScalarTime.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/utils/DataTrack.h"
#include "cdm/utils/Logger.h"

PhysiologyEngineThunk::PhysiologyEngineThunk(const std::string& dataDir)
{
  m_DataDir = dataDir;
}
PhysiologyEngineThunk::~PhysiologyEngineThunk()
{
  delete[] m_RequestedData;
}

void PhysiologyEngineThunk::Clear()
{
  m_Engine->Clear();
}

bool PhysiologyEngineThunk::SerializeFromFile(std::string const& filename, std::string const& dataRequests, eSerializationFormat dataRequestsFormat)
{
  SEDataRequestManager drMgr(m_Engine->GetLogger());
  if (!dataRequests.empty())
  {
    if (!drMgr.SerializeFromString(dataRequests, dataRequestsFormat))
    {
      m_Engine->GetLogger()->Error("Unable to load data requests string");
      return false;
    }
  }
  else
  {
    SetupDefaultDataRequests(drMgr);
    m_Engine->GetLogger()->Info("No data requested, will track/provide default vitals");
  }
  if (!m_Engine->SerializeFromFile(filename, &drMgr))
    return false;

  return true; // TODO CHeck if the data requests were OK
}

bool PhysiologyEngineThunk::SerializeToFile(std::string const& filename)
{
  return m_Engine->SerializeToFile(filename);
}


bool PhysiologyEngineThunk::SerializeFromString(std::string const& state, std::string const& data_requests, eSerializationFormat format)
{
  SEDataRequestManager drMgr(m_Engine->GetLogger());
  if (!data_requests.empty())
  {
    if (!drMgr.SerializeFromString(data_requests, format))
    {
      m_Engine->GetLogger()->Error("Unable to load data requests string");
      return false;
    }
  }
  else
  {
    SetupDefaultDataRequests(drMgr);
    m_Engine->GetLogger()->Info("No data requested, will track/provide default vitals");
  }
  if (!m_Engine->SerializeFromString(state, format, &drMgr))
    return false;

  return true; // TODO CHeck if the data requests were OK
}


std::string PhysiologyEngineThunk::SerializeToString(eSerializationFormat format)
{
  std::string state;
  if (!m_Engine->SerializeToString(state, format))
    state.clear();
  return state;
}

bool PhysiologyEngineThunk::InitializeEngine(std::string const& patient_configuration, std::string const& data_requests, eSerializationFormat format)
{
  SEDataRequestManager drMgr(m_Engine->GetLogger());
  if (!data_requests.empty())
  {
    if (!drMgr.SerializeFromString(data_requests, format))
    {
      m_Engine->GetLogger()->Error("Unable to load data requests string");
      return false;
    }
  }
  else
  {
    SetupDefaultDataRequests(drMgr);
    m_Engine->GetLogger()->Info("No data requested, will track/provide default vitals");
  }

  const SESubstanceManager* subMgr;
  if (m_Engine->GetSubstanceManager().GetSubstances().empty())
  {
    if (m_SubMgr == nullptr)
    {
      // We need to use our subMgr here
      m_SubMgr = new SESubstanceManager(m_Engine->GetLogger());
      m_SubMgr->LoadSubstanceDirectory(m_DataDir);
    }
    subMgr = m_SubMgr;
  }
  else
    subMgr = &m_Engine->GetSubstanceManager();

  SEPatientConfiguration pc(m_Engine->GetLogger());
  if (!pc.SerializeFromString(patient_configuration, format, *subMgr))
  {
    m_Engine->GetLogger()->Error("Unable to load patient configuration string");
    return false;
  }

  // Ok, crank 'er up!
  if (!m_Engine->InitializeEngine(pc, &drMgr))
    return false;

  return true; // TODO CHeck if the data requests were OK
}

std::string PhysiologyEngineThunk::GetInitialPatient(eSerializationFormat format)
{
  std::string stream;
  m_Engine->GetInitialPatient().SerializeToString(stream, format);
  return stream;
}

std::string PhysiologyEngineThunk::GetConditions(eSerializationFormat format)
{
  std::string stream;
  m_Engine->GetConditionManager().SerializeToString(stream, format);
  return stream;
}

void PhysiologyEngineThunk::LogToConsole(bool b)
{
  m_Engine->GetLogger()->LogToConsole(b);
}
void PhysiologyEngineThunk::KeepLogMessages(bool keep)
{
  m_KeepLogMsgs = keep;
}
void PhysiologyEngineThunk::SetLogFilename(std::string const& logfile)
{
  m_Engine->GetLogger()->SetLogFile(logfile);
}
std::string PhysiologyEngineThunk::PullLogMessages(eSerializationFormat format)
{
  std::string logMsgs;
  if (m_LogMsgs.IsEmpty())
    return logMsgs;

  LogMessages::SerializeToString(m_LogMsgs, logMsgs, format, m_Engine->GetLogger());
  m_LogMsgs.Clear();
  return logMsgs;
}

std::string PhysiologyEngineThunk::PullEventChanges(eSerializationFormat format)
{
  std::string output;
  m_Engine->GetEventManager().GetEventChanges(m_EventChanges);
  if (!m_EventChanges.empty())
    PBEvents::SerializeToString(m_EventChanges, output, format, nullptr);
  m_EventChanges.clear();
  return output;
}
std::string PhysiologyEngineThunk::PullActiveEvents(eSerializationFormat format)
{
  std::string output;
  m_Engine->GetEventManager().GetActiveEvents(m_ActiveEvents);
  if (!m_ActiveEvents.empty())
    PBEvents::SerializeToString(m_ActiveEvents, output, format, nullptr);
  m_ActiveEvents.clear();
  return output;
}

std::string PhysiologyEngineThunk::GetPatientAssessment(int type, eSerializationFormat format)
{
  std::string stream;
  switch (type)
  {
  case 0: // ABG
  {
    SEArterialBloodGasTest abg(m_Engine->GetLogger());
    m_Engine->GetPatientAssessment(abg);
    abg.SerializeToString(stream, format);
    break;
  }
  case 1: // CBC
  {
    SECompleteBloodCount cbc(m_Engine->GetLogger());
    m_Engine->GetPatientAssessment(cbc);
    cbc.SerializeToString(stream, format);
    break;
  }
  case 2: // CMP
  {
    SEComprehensiveMetabolicPanel cmp(m_Engine->GetLogger());
    m_Engine->GetPatientAssessment(cmp);
    cmp.SerializeToString(stream, format);
    break;
  }
  case 3:// U
  {
    SEUrinalysis u(m_Engine->GetLogger());
    m_Engine->GetPatientAssessment(u);
    u.SerializeToString(stream, format);
    break;
  }
  default:
    stream = "Unsupported assessment type";
  };

  return stream;
}

bool PhysiologyEngineThunk::ProcessActions(std::string const& actions, eSerializationFormat format)
{
  bool success = true;
  if (actions.empty())
    return success;

  try
  {
    std::vector<SEAction*> vActions;
    if (!SEActionManager::SerializeFromString(actions, vActions, format, m_Engine->GetSubstanceManager()))
      return false;

    for (const SEAction* a : vActions)
    {
      if (!m_Engine->ProcessAction(*a))
        success = false;
      delete a;
    }
  }
  catch (CommonDataModelException& ex)
  {
    success = false;
    m_Engine->GetLogger()->Error(ex.what());
  }
  catch (std::exception& ex)
  {
    success = false;
    m_Engine->GetLogger()->Error(ex.what());
  }
  catch (...)
  {
    success = false;
  }

  return success;
}
std::string PhysiologyEngineThunk::PullActiveActions(eSerializationFormat format)
{
  std::string stream;
  m_Engine->GetActionManager().SerializeToString(stream, format);
  return stream;
}

double PhysiologyEngineThunk::GetTimeStep(std::string const& unit)
{
  const TimeUnit& time_unit = TimeUnit::GetCompoundUnit(unit);
  return m_Engine->GetTimeStep(time_unit);
}
bool PhysiologyEngineThunk::AdvanceTimeStep()
{
  bool success = true;
  try
  {
    success = m_Engine->AdvanceModelTime();
  }
  catch (CommonDataModelException& ex)
  {
    m_Engine->GetLogger()->Error(ex.what());
    success = false;
  }
  catch (std::exception& ex)
  {
    m_Engine->GetLogger()->Error(ex.what());
    success = false;
  }
  catch (...)
  {
    m_Engine->GetLogger()->Error("Caught Unknown Exception");
    success = false;
  }
  return success;
}

double* PhysiologyEngineThunk::PullDataPtr()
{
  double currentTime_s = m_Engine->GetSimulationTime(TimeUnit::s);
  if (m_RequestedData == nullptr)
  {
    // +1 for the sim time
    m_RequestedDataLength = m_Engine->GetDataRequestTracker().NumTracks() + 1;
    m_RequestedData = new double[m_RequestedDataLength];
  }
  // Always put the sim time in index 0 as seconds
  m_RequestedData[0] = currentTime_s;
  // Pull all data we requested and pack into our array for return to the caller
  for (size_t i = 1; i< m_RequestedDataLength; i++)
    m_RequestedData[i] = m_Engine->GetDataRequestTracker().GetValue(i-1);

  return m_RequestedData;
}

size_t PhysiologyEngineThunk::DataLength() const
{
  return m_RequestedDataLength;
}
void PhysiologyEngineThunk::PullData(std::vector<double>& d)
{
  std::cout << "Trying to pull data" << std::endl;
  double* v = PullDataPtr();
  std::cout << "Pult " << m_RequestedDataLength << " data" << std::endl;
  if (d.size() != m_RequestedDataLength)
  {
    std::cout << "Reserving result" << std::endl;
    d.reserve(m_RequestedDataLength);
    std::cout << "Ok" << std::endl;
  }
  for (size_t i = 0; i < m_RequestedDataLength; i++)
  {

    std::cout << "Beep " << d[i] << std::endl;
    d[i] = v[i];

    std::cout << "Boop" << d[i] << std::endl;
  }

  std::cout << "Added data to the array? " << m_RequestedDataLength << " data" << std::endl;
}

void PhysiologyEngineThunk::SetupDefaultDataRequests(SEDataRequestManager& drMgr)
{// Default to vitals data
  // drMgr.GetLogger()->Info("No data requests provided, setting up default data requests");
  drMgr.CreateECGDataRequest("Lead3ElectricPotential", ElectricPotentialUnit::mV);
  drMgr.CreatePhysiologyDataRequest("HeartRate", FrequencyUnit::Per_min);
  drMgr.CreatePhysiologyDataRequest("ArterialPressure", PressureUnit::mmHg);
  drMgr.CreatePhysiologyDataRequest("MeanArterialPressure", PressureUnit::mmHg);
  drMgr.CreatePhysiologyDataRequest("SystolicArterialPressure", PressureUnit::mmHg);
  drMgr.CreatePhysiologyDataRequest("DiastolicArterialPressure", PressureUnit::mmHg);
  drMgr.CreatePhysiologyDataRequest("OxygenSaturation");
  drMgr.CreatePhysiologyDataRequest("EndTidalCarbonDioxidePressure", PressureUnit::mmHg);
  drMgr.CreatePhysiologyDataRequest("RespirationRate", FrequencyUnit::Per_min);
  drMgr.CreatePhysiologyDataRequest("CoreTemperature", TemperatureUnit::C);
  drMgr.CreateGasCompartmentDataRequest("Trachea", "CarbonDioxide", "PartialPressure", PressureUnit::mmHg);
  drMgr.CreatePhysiologyDataRequest("BloodVolume", VolumeUnit::mL);
}

void PhysiologyEngineThunk::ForwardDebug(const std::string& msg)
{
  if (m_ForwardLogs)
    m_ForwardLogs->ForwardDebug(msg);
  if (m_KeepLogMsgs)
    m_LogMsgs.debug_msgs.push_back(msg);
}

void PhysiologyEngineThunk::ForwardInfo(const std::string& msg)
{
  if (m_ForwardLogs)
    m_ForwardLogs->ForwardInfo(msg);
  if (m_KeepLogMsgs)
    m_LogMsgs.info_msgs.push_back(msg);
}

void PhysiologyEngineThunk::ForwardWarning(const std::string& msg)
{
  if (m_ForwardLogs)
    m_ForwardLogs->ForwardWarning(msg);
  if (m_KeepLogMsgs)
    m_LogMsgs.warning_msgs.push_back(msg);
}

void PhysiologyEngineThunk::ForwardError(const std::string& msg)
{
  if (m_ForwardLogs)
    m_ForwardLogs->ForwardError(msg);
  if (m_KeepLogMsgs)
    m_LogMsgs.error_msgs.push_back(msg);
}

void PhysiologyEngineThunk::ForwardFatal(const std::string& msg)
{
  if (m_ForwardLogs)
    m_ForwardLogs->ForwardFatal(msg);
  if (m_KeepLogMsgs)
    m_LogMsgs.fatal_msgs.push_back(msg);
}


/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "PulseEngineThreadController.h"
#include "cdm/engine/SEEngineTracker.h"
#include "cdm/properties/SEScalarTime.h"
#include "cdm/utils/TimingProfile.h"


bool PulseEngineThreadController::Simulation::AdvanceAndTrackTime_s(double time_s)
{
  return AdvanceAndTrackTime_s(time_s, m_Pulse);
}
bool PulseEngineThreadController::Simulation::AdvanceAndTrackTime_s(double time_s, std::unique_ptr<PhysiologyEngine>& pe)
{
  double dT_s = pe->GetTimeStep(TimeUnit::s);
  int count = static_cast<int>(time_s / dT_s);
  for (int i = 0; i < count; i++)
  {
    if (!pe->AdvanceModelTime())  // Compute 1 time step
      return false;

    // Pull Track will pull data from the engine and append it to the file
    pe->GetEngineTracker()->TrackData(pe->GetSimulationTime(TimeUnit::s));
  }
  return true;
}

bool PulseEngineThreadController::Run(const std::vector<Simulation*>& simulations)
{
  TimingProfile profiler;
  profiler.Start("Total");

  m_TotalSimulations = simulations.size();
  if (m_TotalSimulations == 0)
  {
    Info("All simulations are run in the results file");
    return true;
  }
  size_t processor_count = std::thread::hardware_concurrency();
  if (processor_count == 0)
  {
    Fatal("Unable to detect number of processors");
    return false;
  }
  // Let's not kill the computer this is running on...
  if (processor_count > 1)
    processor_count -= 1;
  // Let's not kick off more threads than we need
  if (processor_count > m_TotalSimulations)
    processor_count = m_TotalSimulations;
  Info("Starting " + std::to_string(processor_count) + " Threads to run " + std::to_string(m_TotalSimulations) + " Engines");

  // Copy the simulations to our remaining vector
  for (auto sim : simulations)
    m_Remaining.push_back(sim);

  // Crank up our threads
  for (size_t p = 0; p < processor_count; p++)
    m_Threads.push_back(std::thread(&PulseEngineThreadController::ControllerLoop, this));

  for (size_t p = 0; p < processor_count; p++)
    m_Threads[p].join();

  Info("It took " + std::to_string(profiler.GetElapsedTime_s("Total")) + "s to run this simulation list");

  return true;
}

PulseEngineThreadController::Simulation* PulseEngineThreadController::GetNextSimulation()
{
  std::lock_guard<std::mutex> lock(m_Mutex);
  Simulation* sim = nullptr;
  if (m_Remaining.size() > 0)
  {
    sim = m_Remaining.front();
    m_Remaining.erase(m_Remaining.begin());
    size_t num = m_TotalSimulations - m_Remaining.size();
    Info("Starting simulation " + std::to_string(num) + "/" + std::to_string(m_TotalSimulations) + " : " + sim->m_BaseName);
  }
  return sim;
}

void PulseEngineThreadController::ControllerLoop()
{
  TimingProfile profiler;
  Simulation* sim = nullptr;
  while (true)
  {
    try
    {
      sim = GetNextSimulation();
      if (sim == nullptr)
        break;

      profiler.Start("Total");
      if (!sim->Execute())
        sim->m_Reports.push_back("Errors runnning simulation.");
      else
        sim->m_Reports.push_back("Completed simulation successfully.");
      Info("It took " + std::to_string(profiler.GetElapsedTime_s("Total")) + "s to run simulation " + sim->m_BaseName);
      profiler.Clear();
    }
    catch (CommonDataModelException& cdm_ex)
    {
      sim->m_Reports.push_back("Exception caught runnning simulation.");
      sim->m_Reports.push_back(cdm_ex.what());
    }
    catch (std::exception& ex)
    {
      sim->m_Reports.push_back("Exception caught runnning simulation");
      sim->m_Reports.push_back(ex.what());
    }
    catch (...)
    {
      sim->m_Reports.push_back("Unknown Exception caught runnning simulation.");
    }
    Complete(sim);
  }
  Info("Ending ControllerLoop. No more simulations to run.");
}

void PulseEngineThreadController::Complete(Simulation* sim)
{
  for (std::string r : sim->m_Reports)
    Info("["+sim->m_BaseName+"]" + r);
}

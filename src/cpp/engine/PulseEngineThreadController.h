/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once

#include "engine/CommonDefs.h"
#include <thread>

class PULSE_DECL PulseEngineThreadController : public Loggable
{
public:
  PulseEngineThreadController(const std::string& logFilename) : Loggable(logFilename) {}
  virtual ~PulseEngineThreadController() = default;

  class PULSE_DECL Simulation
  {
    friend PulseEngineThreadController;
  public:
    Simulation(Logger& status) : m_Status(status){}
    virtual ~Simulation() = default;

    virtual bool Execute() = 0;

  protected:

    bool AdvanceAndTrackTime_s(double time_s);
    static bool AdvanceAndTrackTime_s(double time_s, std::unique_ptr<PhysiologyEngine>& pe);

    Logger& m_Status; // Only used to pass status to controller log the as simulation is executing
    std::string                       m_BaseName;
    std::string                       m_OutputsDir  = "";
    std::string                       m_csvFilename = "";
    std::string                       m_logFilename = "";
    std::vector<std::string>          m_Reports; // Anything you want to tell the controller after a simulation
    std::unique_ptr<PhysiologyEngine> m_Pulse = nullptr;
  };

  bool Run(const std::vector<Simulation*>& PulseEngineThreads);

protected:
  void ControllerLoop();
  Simulation* GetNextSimulation();
  void Complete(Simulation*);

  size_t m_TotalSimulations=0;
  std::mutex  m_Mutex;
  std::vector<Simulation*> m_Remaining;
  std::vector<std::thread> m_Threads;
};

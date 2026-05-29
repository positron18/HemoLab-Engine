/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

using System;
using System.Collections.Generic;
using HowTo_UseEngine;
using Pulse;
using Pulse.CDM;

namespace HowTo_ThermalBurn
{
  class Example
  {
    public static void Run()
    {
      // Create our pulse engine
      PulseEngine pulse = new PulseEngine();
      pulse.LogToConsole(false);// We don't want C++ writing to console
      pulse.SetLogListener(new MyLogListener());
      pulse.SetLogFilename("./test_results/howto/HowTo_ThermalBurn.cs/HowTo_ThermalBurn.log");

      List<SEDataRequest> data_requests = new List<SEDataRequest>
      {
        // Vitals Monitor Data
        SEDataRequest.CreatePhysiologyDataRequest("HeartRate", FrequencyUnit.Per_min),
        SEDataRequest.CreatePhysiologyDataRequest("MeanArterialPressure", PressureUnit.mmHg),
        SEDataRequest.CreatePhysiologyDataRequest("RespirationRate", FrequencyUnit.Per_min),
        SEDataRequest.CreatePhysiologyDataRequest("CardiacOutput", VolumePerTimeUnit.mL_Per_min),
        SEDataRequest.CreatePhysiologyDataRequest("BloodVolume", VolumeUnit.mL),
        SEDataRequest.CreatePhysiologyDataRequest("TotalMetabolicRate", PowerUnit.W),
        SEDataRequest.CreatePhysiologyDataRequest("ExtracellularFluidVolume", VolumeUnit.L),
        SEDataRequest.CreateActionDataRequest("ThermalBurn", "TotalBodySurfaceArea"),
        SEDataRequest.CreateActionDataRequest("ThermalBurn", "TotalWeightedSeverity"),
      };
      SEDataRequestManager data_mgr = new SEDataRequestManager(data_requests);
      data_mgr.SetResultsFilename("./test_results/howto/HowTo_ThermalBurn.cs/HowTo_ThermalBurn.csv");
      // Create a reference to a double[] that will contain the data returned from Pulse
      double[] data_values;
      // data_values[0] is ALWAYS the simulation time in seconds
      // The rest of the data values are in order of the data_requests list provided

      if (!pulse.SerializeFromFile("./states/StandardMale@0s.json", data_mgr))
      {
        Console.WriteLine("Error Initializing Pulse!");
        return;
      }
      pulse.AdvanceTime_s(10);
      // Get the values of the data you requested at this time
      data_values = pulse.PullData();
      // And write it out to the console
      data_mgr.WriteData(data_values);

      SEThermalBurn burn = new SEThermalBurn();
      SEBurnWound w = burn.GetWound(eThermalBurn_Compartment.LeftHand);
      w.GetSeverity().SetValue(0.6);
      w.GetSurfaceAreaFraction().SetValue(0.5);
      pulse.ProcessAction(burn);

      pulse.AdvanceTime_s(300);
      // Get the values of the data you requested at this time
      data_values = pulse.PullData();
      // And write it out to the console
      data_mgr.WriteData(data_values);
    }
  }
}

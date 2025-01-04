/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

using System;
using System.Collections.Generic;
using Pulse;
using Pulse.CDM;

namespace HowTo_ExtracorporealMembraneOxygenationDevice
{
  class Example
  {
    public static void Run()
    {
      // Create our pulse engine
      PulseEngine pulse = new PulseEngine();
      pulse.LogToConsole(true);// Easily view what is happening

      List<SEDataRequest> data_requests = new List<SEDataRequest>
      {
        // Vitals Monitor Data
        SEDataRequest.CreatePhysiologyDataRequest("RespirationRate", FrequencyUnit.Per_min),
        SEDataRequest.CreatePhysiologyDataRequest("TidalVolume", VolumeUnit.mL),
        SEDataRequest.CreatePhysiologyDataRequest("TotalLungVolume", VolumeUnit.mL),
        SEDataRequest.CreatePhysiologyDataRequest("ExpiratoryRespiratoryResistance", PressureTimePerVolumeUnit.cmH2O_s_Per_L),
        SEDataRequest.CreatePhysiologyDataRequest("InspiratoryRespiratoryResistance", PressureTimePerVolumeUnit.cmH2O_s_Per_L),
        SEDataRequest.CreatePhysiologyDataRequest("RespiratoryCompliance", VolumePerPressureUnit.L_Per_cmH2O),
        SEDataRequest.CreatePhysiologyDataRequest("TotalPulmonaryVentilation", VolumePerTimeUnit.L_Per_min),
        SEDataRequest.CreateLiquidCompartmentDataRequest("ExtracorporealMembraneOxygenationDeviceOxygenator", "InFlow"),
        SEDataRequest.CreateLiquidCompartmentDataRequest("ExtracorporealMembraneOxygenationDeviceOxygenator", "OutFlow"),
        SEDataRequest.CreateLiquidCompartmentDataRequest("RightArmVasculature", "InFlow"),
        SEDataRequest.CreateLiquidCompartmentDataRequest("RightArmVasculature", "OutFlow"),
      };

      SEDataRequestManager data_mgr = new SEDataRequestManager(data_requests);
      data_mgr.SetResultsFilename("./test_results/howto/HowTo_ExtracorporealMembraneOxygenationDevice.cs.csv");

      double[] data_values;

      if (!pulse.SerializeFromFile("./states/StandardMale@0s.json", data_mgr))
      {
        Console.WriteLine("Error Initializing Pulse!");
        return;
      }

      // Let's run for 30s to get a normal baseline
      pulse.AdvanceTime_s(30);
      data_values = pulse.PullData();
      data_mgr.WriteData(data_values);

      // Setup a VV ECMO device for respiratory support
      SEExtracorporealMembraneOxygenationDeviceConfiguration cfg = new SEExtracorporealMembraneOxygenationDeviceConfiguration();
      SEExtracorporealMembraneOxygenationDeviceSettings settings = cfg.GetSettings();
      settings.SetInletLocation(eExtracorporealMembraneOxygenationDevice_CannulationLocation.RightFemoralVein);
      settings.SetOutletLocation(eExtracorporealMembraneOxygenationDevice_CannulationLocation.InternalJugular);
      settings.GetPumpFlow().SetValue(4.5, VolumePerTimeUnit.L_Per_min);
      settings.GetOxygenRate().SetValue(250, VolumePerTimeUnit.mL_Per_min);
      settings.GetCarbonDioxideRate().SetValue(200, VolumePerTimeUnit.mL_Per_min);
      settings.GetBagVolume().SetValue(500, VolumeUnit.mL);
      settings.GetInfuserRate().SetValue(100.0, VolumePerTimeUnit.mL_Per_hr);
      settings.SetSubstanceCompound("Blood");

      pulse.ProcessAction(cfg);

      // Advance time for ECMO operation
      pulse.AdvanceTime_s(60);
      data_values = pulse.PullData();
      data_mgr.WriteData(data_values);

      // Change to a VA ECMO device for cardiac and respiratory support
      settings.SetInletLocation(eExtracorporealMembraneOxygenationDevice_CannulationLocation.RightFemoralVein);
      settings.SetOutletLocation(eExtracorporealMembraneOxygenationDevice_CannulationLocation.RightSubclavianVein);
      settings.GetPumpFlow().SetValue(1.0, VolumePerTimeUnit.L_Per_min);
      settings.GetOxygenRate().SetValue(100, VolumePerTimeUnit.mL_Per_min);
      settings.GetCarbonDioxideRate().SetValue(50, VolumePerTimeUnit.mL_Per_min);
      settings.SetSubstanceCompound("Saline");

      pulse.ProcessAction(cfg);

      // Advance time for VA ECMO operation
      pulse.AdvanceTime_s(60);
      data_values = pulse.PullData();
      data_mgr.WriteData(data_values);

      Console.WriteLine("Finished");
    }
  }
}

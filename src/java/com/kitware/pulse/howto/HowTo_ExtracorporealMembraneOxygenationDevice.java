/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/
package com.kitware.pulse.howto;

import java.util.List;

import com.kitware.pulse.cdm.bind.ExtracorporealMembraneOxygenationDevice.eExtracorporealMembraneOxygenationDeviceCannulationLocation;
import com.kitware.pulse.cdm.engine.SEDataRequestManager;
import com.kitware.pulse.cdm.properties.CommonUnits.*;
import com.kitware.pulse.cdm.system.equipment.extracorporeal_membrane_oxygenation_device.SEExtracorporealMembraneOxygenationDeviceSettings;
import com.kitware.pulse.cdm.system.equipment.extracorporeal_membrane_oxygenation_device.actions.SEExtracorporealMembraneOxygenationDeviceConfiguration;
import com.kitware.pulse.cdm.substance.SESubstance;
import com.kitware.pulse.cdm.substance.SESubstanceCompound;
import com.kitware.pulse.cdm.substance.SESubstanceManager;
import com.kitware.pulse.engine.PulseEngine;
import com.kitware.pulse.utilities.JNIBridge;
import com.kitware.pulse.utilities.Log;
import com.kitware.pulse.utilities.LogListener;

public class HowTo_ExtracorporealMembraneOxygenationDevice
{
  protected static class MyListener extends LogListener
  {
    protected MyListener()
    {
      super();
      listen(false);
    }    
    @Override public void handleDebug(String msg) { Log.debug(msg); }
    @Override public void handleInfo(String msg)  { Log.info(msg); }
    @Override public void handleWarn(String msg)  { Log.warn(msg); }
    @Override public void handleError(String msg) { Log.error(msg); }
    @Override public void handleFatal(String msg) { Log.fatal(msg); }
  }
  
  public static void main(String[] args)
  {
    List<Double> data_values;
    
    JNIBridge.initialize();
    PulseEngine pulse = new PulseEngine();
    pulse.setLogListener(new MyListener());
    pulse.setLogFilename("./test_results/howto/HowTo_ExtracorporealMembraneOxygenationDevice.java.log");
    
    SEDataRequestManager dataRequests = new SEDataRequestManager();// Vitals Monitor Data
    dataRequests.createPhysiologyDataRequest("HeartRate", FrequencyUnit.Per_min);
    dataRequests.createPhysiologyDataRequest("ArterialPressure", PressureUnit.mmHg);
    dataRequests.createPhysiologyDataRequest("MeanArterialPressure", PressureUnit.mmHg);
    dataRequests.createPhysiologyDataRequest("SystolicArterialPressure", PressureUnit.mmHg);
    dataRequests.createPhysiologyDataRequest("DiastolicArterialPressure", PressureUnit.mmHg);
    dataRequests.createPhysiologyDataRequest("OxygenSaturation");
    dataRequests.createPhysiologyDataRequest("EndTidalCarbonDioxidePressure", PressureUnit.mmHg);
    dataRequests.createPhysiologyDataRequest("RespirationRate", FrequencyUnit.Per_min);
    dataRequests.createPhysiologyDataRequest("SkinTemperature", TemperatureUnit.C);
    dataRequests.createGasCompartmentDataRequest("Trachea", "CarbonDioxide", "PartialPressure", PressureUnit.mmHg);
    dataRequests.createPhysiologyDataRequest("BloodVolume", VolumeUnit.mL);
    dataRequests.createECGDataRequest("Lead3ElectricPotential", ElectricPotentialUnit.mV);
    // Equipment Data
    dataRequests.createLiquidCompartmentDataRequest("ExtracorporealMembraneOxygenationDeviceOxygenatorLiquid", "Inflow");
    dataRequests.createLiquidCompartmentDataRequest("ExtracorporealMembraneOxygenationDeviceOxygenatorLiquid", "Outflow");
    dataRequests.createLiquidCompartmentDataRequest("RightArmVasculature", "Inflow");
    dataRequests.createLiquidCompartmentDataRequest("RightArmVasculature", "Outflow");
    
    dataRequests.setResultsFilename("./test_results/howto/HowTo_ExtracorporealMembraneOxygenationDevice.java.csv");
    
    // Load the initial patient state
    pulse.serializeFromFile("./states/StandardMale@0s.json", dataRequests);
    
    // Run for 30s to establish baseline
    pulse.advanceTime_s(30);
    data_values = pulse.pullData();
    dataRequests.writeData(data_values);

    // Setup a VV ECMO device for respiratory support
    SEExtracorporealMembraneOxygenationDeviceConfiguration cfg = new SEExtracorporealMembraneOxygenationDeviceConfiguration();
    SEExtracorporealMembraneOxygenationDeviceSettings settings = cfg.getSettings();
    settings.setInletLocation(eExtracorporealMembraneOxygenationDeviceCannulationLocation.RightFemoralVein);
    settings.setOutletLocation(eExtracorporealMembraneOxygenationDeviceCannulationLocation.InternalJugular);
    settings.getPumpFlow().setValue(4.5, VolumePerTimeUnit.L_Per_min);
    settings.getOxygenRate().setValue(250, VolumePerTimeUnit.mL_Per_min);
    settings.getCarbonDioxideRate().setValue(200, VolumePerTimeUnit.mL_Per_min);
    //Aaron - Why won't this compile?
    //SESubstanceCompound blood = pulse.getSubstanceManager().getCompound("Blood");
    //settings.setSubstanceCompound(blood);
    
    pulse.processAction(cfg);
    
    // Run for 60s with VV ECMO
    pulse.advanceTime_s(60);
    data_values = pulse.pullData();
    dataRequests.writeData(data_values);

    // Change to a VA ECMO device for cardiac and respiratory support
    settings.setInletLocation(eExtracorporealMembraneOxygenationDeviceCannulationLocation.RightFemoralVein);
    settings.setOutletLocation(eExtracorporealMembraneOxygenationDeviceCannulationLocation.RightSubclavianVein);
    settings.getPumpFlow().setValue(1.0, VolumePerTimeUnit.L_Per_min);
    settings.getOxygenRate().setValue(100, VolumePerTimeUnit.mL_Per_min);
    settings.getCarbonDioxideRate().setValue(50, VolumePerTimeUnit.mL_Per_min);
    //Aaron - Why won't this compile?
    //SESubstanceCompound saline = pulse.getSubstanceManager().getCompound("Saline");
    //settings.setSubstanceCompound(saline);
    
    pulse.processAction(cfg);
    
    // Run for 60s with VA ECMO
    pulse.advanceTime_s(60);
    data_values = pulse.pullData();
    dataRequests.writeData(data_values);
    
    System.out.println("Simulation Completed");
  }
}

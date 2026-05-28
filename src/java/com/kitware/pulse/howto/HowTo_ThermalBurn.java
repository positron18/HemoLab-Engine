/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/
package com.kitware.pulse.howto;

import java.util.List;

import com.kitware.pulse.cdm.bind.PatientActions.ThermalBurnData.eCompartment;
import com.kitware.pulse.cdm.engine.SEDataRequestManager;
import com.kitware.pulse.cdm.patient.actions.SEThermalBurn;
import com.kitware.pulse.cdm.patient.actions.SEThermalBurn.SEBurnWound;
import com.kitware.pulse.cdm.properties.CommonUnits.FrequencyUnit;
import com.kitware.pulse.cdm.properties.CommonUnits.PowerUnit;
import com.kitware.pulse.cdm.properties.CommonUnits.PressureUnit;
import com.kitware.pulse.cdm.properties.CommonUnits.VolumeUnit;
import com.kitware.pulse.engine.PulseEngine;
import com.kitware.pulse.utilities.Log;
import com.kitware.pulse.utilities.JNIBridge;

/**
 * How to use the Java interface to the Pulse Physiology Engine
 */
public class HowTo_ThermalBurn
{
  public static void main(String[] args)
  {
    example();
  }

  public static void example()
  {
    JNIBridge.initialize();
    // Create a Pulse Engine
    PulseEngine pe = new PulseEngine();
    Log.output2Console = true;
    pe.setLogFilename("./test_results/howto/HowTo_ThermalBurn.java/HowTo_ThermalBurn.log");

    // Here is how to specify the data to get back from the engine
    SEDataRequestManager dataRequests = new SEDataRequestManager();
    dataRequests.createPhysiologyDataRequest("HeartRate", FrequencyUnit.Per_min);
    dataRequests.createPhysiologyDataRequest("MeanArterialPressure", PressureUnit.mmHg);
    dataRequests.createPhysiologyDataRequest("OxygenSaturation");
    dataRequests.createPhysiologyDataRequest("RespirationRate", FrequencyUnit.Per_min);
    dataRequests.createPhysiologyDataRequest("BloodVolume", VolumeUnit.mL);
    dataRequests.createPhysiologyDataRequest("TotalMetabolicRate", PowerUnit.W);
    dataRequests.createPhysiologyDataRequest("ExtracellularFluidVolume", VolumeUnit.L);
    dataRequests.createActionDataRequest("ThermalBurn", "TotalBodySurfaceArea");
    dataRequests.createActionDataRequest("ThermalBurn", "TotalWeightedSeverity");
    dataRequests.setResultsFilename("./test_results/howto/HowTo_ThermalBurn.java/HowTo_ThermalBurn.csv");
    
    List<Double> dataValues;
    pe.serializeFromFile("./states/StandardMale@0s.json", dataRequests);
    
    dataValues = pe.pullData();
    dataRequests.writeData(dataValues);
    Log.info("");
    
    SEThermalBurn burn = new SEThermalBurn();
    SEBurnWound w = burn.getWound(eCompartment.LeftHand);
    w.getSeverity().setValue(0.6);
    w.getSurfaceAreaFraction().setValue(0.5);
    pe.processAction(burn);
    
    pe.advanceTime_s(300);
    
    dataValues = pe.pullData();
    dataRequests.writeData(dataValues);
    
    pe.cleanUp();
  }
}

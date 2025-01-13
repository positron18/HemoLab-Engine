/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "engine/PulseConfiguration.h"
#include "engine/common/controller/CircuitManager.h"
#include "engine/common/controller/CompartmentManager.h"
#include "engine/common/controller/SubstanceManager.h"
#include "engine/common/system/equipment/ExtracorporealMembraneOxygenationDeviceModel.h"
#include "engine/common/system/physiology/Saturation.h"

#include "cdm/system/equipment/extracorporeal_membrane_oxygenation_device/actions/SEExtracorporealMembraneOxygenationDeviceConfiguration.h"
#include "cdm/engine/SEActionManager.h"
#include "cdm/engine/SEEquipmentActionCollection.h"
#include "cdm/engine/SEPatientActionCollection.h"
#include "cdm/circuit/fluid/SEFluidCircuit.h"
#include "cdm/compartment/fluid/SELiquidCompartment.h"
#include "cdm/compartment/fluid/SELiquidCompartmentGraph.h"
#include "cdm/compartment/substances/SELiquidSubstanceQuantity.h"
#include "cdm/substance/SESubstance.h"
#include "cdm/substance/SESubstanceCompound.h"
#include "cdm/substance/SESubstanceConcentration.h"
#include "cdm/properties/SEScalar0To1.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarMass.h"
#include "cdm/properties/SEScalarMassPerAmount.h"
#include "cdm/properties/SEScalarMassPerVolume.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarPressureTimePerVolume.h"
#include "cdm/properties/SEScalarVolumePerTime.h"
#include "cdm/properties/SEScalarTime.h"

namespace pulse
{
  /*
  ========================
    Constructors
  ========================
  */
  ExtracorporealMembraneOxygenationDeviceModel::ExtracorporealMembraneOxygenationDeviceModel(Data& data) : ExtracorporealMembraneOxygenationDeviceSystem(data.GetLogger()), Model(data)
  {
    Clear();
  }

  ExtracorporealMembraneOxygenationDeviceModel::~ExtracorporealMembraneOxygenationDeviceModel()
  {
    Clear();
  }

  void ExtracorporealMembraneOxygenationDeviceModel::Clear()
  {
    ExtracorporealMembraneOxygenationDeviceSystem::Clear();
    m_CurrentInletLocation = eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation;
    m_CurrentOutletLocation = eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation;

    // Compartments
    m_cDrainageCannula = nullptr;
    m_cReturnCannula = nullptr;
    m_cDrainageLimb = nullptr;
    m_cReturnLimb = nullptr;
    m_cInfuser = nullptr;
    m_cPump = nullptr;
    m_cOxygenator = nullptr;
    m_cInletProbe = nullptr;
    m_cOutletProbe = nullptr;
    m_cBag = nullptr;
    // Dyanmic
    m_cInletConnection = nullptr;
    m_cOutletConnection = nullptr;

    // Links
    // Dynamic
    m_lInletConnection = nullptr;
    m_lOutletConnection = nullptr;

    // Nodes
    m_nDrainageCannula = nullptr;
    m_nReturnCannula = nullptr;
    m_nDrainageLimb = nullptr;
    m_nReturnLimb = nullptr;
    m_nInfuser = nullptr;
    m_nPump = nullptr;
    m_nOxygenator = nullptr;
    m_nInletProbe = nullptr;
    m_nOutletProbe = nullptr;
    m_nBag = nullptr;
    // Dyanmic
    m_nInletConnection = nullptr;
    m_nOutletConnection = nullptr;

    // Paths
    m_pDrainageCannulaToDrainageLimb = nullptr;
    m_pDrainageLimbToInfuser = nullptr;
    m_pInfuserToPump = nullptr;
    m_pOxygenatorToOutletProbe = nullptr;
    m_pOutletProbeToReturnLimb = nullptr;
    m_pReturnLimbToReturnCannula = nullptr;
    m_pGroundToBag = nullptr;
    m_pBagToInfuser = nullptr;
    // Dyanmic
    m_pInletConnection = nullptr;
    m_pOutletConnection = nullptr;
  }

  //--------------------------------------------------------------------------------------------------
  /// \brief
  /// Initializes system properties to valid homeostatic values.
  //--------------------------------------------------------------------------------------------------
  void ExtracorporealMembraneOxygenationDeviceModel::Initialize()
  {
    Model::Initialize();

    // System Data
    GetBagVolume().SetValue(0.0, VolumeUnit::mL);
    GetBloodFlow().SetValue(0.0, VolumePerTimeUnit::mL_Per_s);
    GetDrainagePressure().SetValue(0.0, PressureUnit::cmH2O);
    GetHemoglobinConcentration().SetValue(0.0, MassPerVolumeUnit::g_Per_dL);
    GetInletOxygenSaturation().SetValue(0.0);
    GetInletPressure().SetValue(0.0, PressureUnit::cmH2O);
    GetMembraneLungOxygenContribution().SetValue(0.0, VolumePerTimeUnit::mL_Per_s);
    GetMembraneLungCarbonDioxideContribution().SetValue(0.0, VolumePerTimeUnit::mL_Per_s);
    GetOutletOxygenSaturation().SetValue(0.0);
    GetOutletPressure().SetValue(0.0, PressureUnit::cmH2O);
    GetTransmembranePressureGradient().SetValue(0.0, PressureUnit::cmH2O);

    //StateChange(); // TODO should not need, even when serializing a state with ExtracorporealMembraneOxygenationDevice on
  }

  //--------------------------------------------------------------------------------------------------
  /// \brief
  /// Initializes parameters for the ECMO class
  ///
  /// \details
  /// Initializes member variables and system level values on the common data model.
  //--------------------------------------------------------------------------------------------------
  void ExtracorporealMembraneOxygenationDeviceModel::SetUp()
  {
    // Compartments
    m_cDrainageCannula = m_data.GetCompartments().GetLiquidCompartment(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::DrainageCannula);
    m_cReturnCannula = m_data.GetCompartments().GetLiquidCompartment(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::ReturnCannula);
    m_cDrainageLimb = m_data.GetCompartments().GetLiquidCompartment(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::DrainageLimb);
    m_cReturnLimb = m_data.GetCompartments().GetLiquidCompartment(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::ReturnLimb);
    m_cInfuser = m_data.GetCompartments().GetLiquidCompartment(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::Infuser);
    m_cPump = m_data.GetCompartments().GetLiquidCompartment(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::Pump);
    m_cOxygenator = m_data.GetCompartments().GetLiquidCompartment(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::Oxygenator);
    m_cInletProbe = m_data.GetCompartments().GetLiquidCompartment(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::InletProbe);
    m_cOutletProbe = m_data.GetCompartments().GetLiquidCompartment(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe);
    m_cBag = m_data.GetCompartments().GetLiquidCompartment(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::Bag);

    // Nodes
    m_nDrainageCannula = m_data.GetCircuits().GetExtracorporealMembraneOxygenationDeviceCircuit().GetNode(pulse::ExtracorporealMembraneOxygenationDeviceNode::DrainageCannula);
    m_nReturnCannula = m_data.GetCircuits().GetExtracorporealMembraneOxygenationDeviceCircuit().GetNode(pulse::ExtracorporealMembraneOxygenationDeviceNode::ReturnCannula);
    m_nDrainageLimb = m_data.GetCircuits().GetExtracorporealMembraneOxygenationDeviceCircuit().GetNode(pulse::ExtracorporealMembraneOxygenationDeviceNode::DrainageLimb);
    m_nReturnLimb = m_data.GetCircuits().GetExtracorporealMembraneOxygenationDeviceCircuit().GetNode(pulse::ExtracorporealMembraneOxygenationDeviceNode::ReturnLimb);
    m_nInfuser = m_data.GetCircuits().GetExtracorporealMembraneOxygenationDeviceCircuit().GetNode(pulse::ExtracorporealMembraneOxygenationDeviceNode::Infuser);
    m_nPump = m_data.GetCircuits().GetExtracorporealMembraneOxygenationDeviceCircuit().GetNode(pulse::ExtracorporealMembraneOxygenationDeviceNode::Pump);
    m_nOxygenator = m_data.GetCircuits().GetExtracorporealMembraneOxygenationDeviceCircuit().GetNode(pulse::ExtracorporealMembraneOxygenationDeviceNode::Oxygenator);
    m_nInletProbe = m_data.GetCircuits().GetExtracorporealMembraneOxygenationDeviceCircuit().GetNode(pulse::ExtracorporealMembraneOxygenationDeviceNode::InletProbe);
    m_nOutletProbe = m_data.GetCircuits().GetExtracorporealMembraneOxygenationDeviceCircuit().GetNode(pulse::ExtracorporealMembraneOxygenationDeviceNode::OutletProbe);
    m_nBag = m_data.GetCircuits().GetExtracorporealMembraneOxygenationDeviceCircuit().GetNode(pulse::ExtracorporealMembraneOxygenationDeviceNode::Bag);

    // Paths
    m_pDrainageCannulaToDrainageLimb = m_data.GetCircuits().GetExtracorporealMembraneOxygenationDeviceCircuit().GetPath(pulse::ExtracorporealMembraneOxygenationDevicePath::DrainageCannulaToDrainageLimb);
    m_pDrainageLimbToInfuser = m_data.GetCircuits().GetExtracorporealMembraneOxygenationDeviceCircuit().GetPath(pulse::ExtracorporealMembraneOxygenationDevicePath::DrainageLimbToInfuser);
    m_pInfuserToPump = m_data.GetCircuits().GetExtracorporealMembraneOxygenationDeviceCircuit().GetPath(pulse::ExtracorporealMembraneOxygenationDevicePath::InfuserToPump);
    m_pOxygenatorToOutletProbe = m_data.GetCircuits().GetExtracorporealMembraneOxygenationDeviceCircuit().GetPath(pulse::ExtracorporealMembraneOxygenationDevicePath::OxygenatorToOutletProbe);
    m_pOutletProbeToReturnLimb = m_data.GetCircuits().GetExtracorporealMembraneOxygenationDeviceCircuit().GetPath(pulse::ExtracorporealMembraneOxygenationDevicePath::OutletProbeToReturnLimb);
    m_pReturnLimbToReturnCannula = m_data.GetCircuits().GetExtracorporealMembraneOxygenationDeviceCircuit().GetPath(pulse::ExtracorporealMembraneOxygenationDevicePath::ReturnLimbToReturnCannula);
    m_pGroundToBag = m_data.GetCircuits().GetExtracorporealMembraneOxygenationDeviceCircuit().GetPath(pulse::ExtracorporealMembraneOxygenationDevicePath::GroundToBag);
    m_pBagToInfuser = m_data.GetCircuits().GetExtracorporealMembraneOxygenationDeviceCircuit().GetPath(pulse::ExtracorporealMembraneOxygenationDevicePath::BagToInfuser);
  }

  void ExtracorporealMembraneOxygenationDeviceModel::StateChange()
  {
    SEExtracorporealMembraneOxygenationDeviceSettings& settings = GetSettings();

    // Check our Off states
    if (settings.GetInletLocation() == eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation ||
      settings.GetOutletLocation() == eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation)
    {
      // Disconnect ECMO
      settings.SetInletLocation(eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation);
      settings.SetOutletLocation(eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation);

      Disconnect();
      return;
    }

    // Update these settings if we are connected or not
    if (!settings.HasPumpFlow())
    {
      settings.GetPumpFlow().SetValue(0.0, VolumePerTimeUnit::mL_Per_s);
      Warning("PumpFlow not provided an initial value, defaulting to 0.0 mL/s");
    }
    if (!settings.HasCarbonDioxideRate())
    {
      settings.GetCarbonDioxideRate().SetValue(0.0, VolumePerTimeUnit::mL_Per_s);
      Warning("CarbonDioxideRate not provided an initial value, defaulting to 0.0 mL/s");
    }
    if (!settings.HasOxygenRate())
    {
      settings.GetOxygenRate().SetValue(0.0, VolumePerTimeUnit::mL_Per_s);
      Warning("OxygenRate not provided an initial value, defaulting to 0.0 mL/s");
    }
    if (!settings.HasBagCompound())
    {
      settings.SetBagCompound(*m_data.GetSubstances().GetCompound("Blood"));
      Warning("BagComppount not provided an initial value, defaulting to blood");
    }
    if (!settings.HasBagVolume())
    {
      settings.GetBagVolume().Set(m_nBag->GetVolumeBaseline());
      Warning("BagVolume not provided an initial volume, defaulting to " + m_nBag->GetVolumeBaseline().ToString());
    }
    if (!settings.HasInfuserRate())
    {
      settings.GetInfuserRate().SetValue(0.0, VolumePerTimeUnit::mL_Per_s);
      Warning("InfuserRate not provided an initial value, defaulting to 0.0 mL/s");
    }
    if (!settings.HasDrainageCannulaVolume())
    {
      settings.GetDrainageCannulaVolume().Set(m_nDrainageCannula->GetVolumeBaseline());
      Warning("DrainageCannulaVolume not provided an initial volume, defaulting to " + m_nDrainageCannula->GetVolumeBaseline().ToString());
    }
    if (!settings.HasDrainageLimbVolume())
    {
      settings.GetDrainageLimbVolume().Set(m_nDrainageLimb->GetVolumeBaseline());
      Warning("DrainageLimbVolume not provided an initial volume, defaulting to " + m_nDrainageLimb->GetVolumeBaseline().ToString());
    }
    if (!settings.HasInfuserVolume())
    {
      settings.GetInfuserVolume().Set(m_nInfuser->GetVolumeBaseline());
      Warning("InfuserVolume not provided an initial volume, defaulting to " + m_nInfuser->GetVolumeBaseline().ToString());
    }
    if (!settings.HasInletProbeVolume())
    {
      settings.GetInletProbeVolume().Set(m_nInletProbe->GetVolumeBaseline());
      Warning("InletProbeVolume not provided an initial volume, defaulting to " + m_nInletProbe->GetVolumeBaseline().ToString());
    }
    if (!settings.HasOutletProbeVolume())
    {
      settings.GetOutletProbeVolume().Set(m_nOutletProbe->GetVolumeBaseline());
      Warning("OutletProbeVolume not provided an initial volume, defaulting to " + m_nOutletProbe->GetVolumeBaseline().ToString());
    }
    if (!settings.HasOxygenatorVolume())
    {
      settings.GetOxygenatorVolume().Set(m_nOxygenator->GetVolumeBaseline());
      Warning("OxygenatorVolume not provided an initial volume, defaulting to " + m_nOxygenator->GetVolumeBaseline().ToString());
    }
    if (!settings.HasPumpVolume())
    {
      settings.GetPumpVolume().Set(m_nPump->GetVolumeBaseline());
      Warning("PumpVolume not provided an initial volume, defaulting to " + m_nPump->GetVolumeBaseline().ToString());
    }
    if (!settings.HasReturnCannulaVolume())
    {
      settings.GetReturnCannulaVolume().Set(m_nReturnCannula->GetVolumeBaseline());
      Warning("ReturnCannulaVolume not provided an initial volume, defaulting to " + m_nReturnCannula->GetVolumeBaseline().ToString());
    }
    if (!settings.HasReturnLimbVolume())
    {
      settings.GetReturnLimbVolume().Set(m_nReturnLimb->GetVolumeBaseline());
      Warning("ReturnLimbVolume not provided an initial volume, defaulting to " + m_nReturnLimb->GetVolumeBaseline().ToString());
    }
    if (!settings.HasDrainageCannulaResistance())
    {
      settings.GetDrainageCannulaResistance().Set(m_pDrainageCannulaToDrainageLimb->GetResistanceBaseline());
      Warning("DrainageCannulaResistance not provided an initial resistance, defaulting to " + m_pDrainageCannulaToDrainageLimb->GetResistanceBaseline().ToString());
    }
    if (!settings.HasDrainageLimbResistance())
    {
      settings.GetDrainageLimbResistance().Set(m_pDrainageLimbToInfuser->GetResistanceBaseline());
      Warning("DrainageLimbResistance not provided an initial resistance, defaulting to " + m_pDrainageLimbToInfuser->GetResistanceBaseline().ToString());
    }
    if (!settings.HasOxygenatorResistance())
    {
      settings.GetOxygenatorResistance().Set(m_pOxygenatorToOutletProbe->GetResistanceBaseline());
      Warning("OxygenatorResistance not provided an initial resistance, defaulting to " + m_pOxygenatorToOutletProbe->GetResistanceBaseline().ToString());
    }
    if (!settings.HasReturnCannulaResistance())
    {
      settings.GetReturnCannulaResistance().Set(m_pReturnLimbToReturnCannula->GetResistanceBaseline());
      Warning("ReturnCannulaResistance not provided an initial resistance, defaulting to " + m_pReturnLimbToReturnCannula->GetResistanceBaseline().ToString());
    }
    if (!settings.HasReturnLimbResistance())
    {
      settings.GetReturnLimbResistance().Set(m_pOutletProbeToReturnLimb->GetResistanceBaseline());
      Warning("ReturnLimbResistance not provided an initial resistance, defaulting to " + m_pOutletProbeToReturnLimb->GetResistanceBaseline().ToString());
    }

    // Connect to the circuit/graph
    if (settings.GetInletLocation()  != m_CurrentInletLocation ||
        settings.GetOutletLocation() != m_CurrentOutletLocation)
    {
      Disconnect();

      switch (settings.GetInletLocation())
      {
      case eExtracorporealMembraneOxygenationDevice_CannulationLocation::InternalJugular:
        m_nInletConnection = m_data.GetCircuits().GetFluidNode(pulse::CardiovascularNode::VenaCava1);
        m_cInletConnection = m_data.GetCompartments().GetLiquidCompartment(pulse::VascularCompartment::VenaCava);
        break;
      case eExtracorporealMembraneOxygenationDevice_CannulationLocation::LeftFemoralVein:
        m_nInletConnection = m_data.GetCircuits().GetFluidNode(pulse::CardiovascularNode::LeftLeg2);
        m_cInletConnection = m_data.GetCompartments().GetLiquidCompartment(pulse::VascularCompartment::LeftLeg);
        break;
      case eExtracorporealMembraneOxygenationDevice_CannulationLocation::LeftSubclavianVein:
        m_nInletConnection = m_data.GetCircuits().GetFluidNode(pulse::CardiovascularNode::LeftArm2);
        m_cInletConnection = m_data.GetCompartments().GetLiquidCompartment(pulse::VascularCompartment::LeftArm);
        break;
      case eExtracorporealMembraneOxygenationDevice_CannulationLocation::RightFemoralVein:
        m_nInletConnection = m_data.GetCircuits().GetFluidNode(pulse::CardiovascularNode::RightLeg2);
        m_cInletConnection = m_data.GetCompartments().GetLiquidCompartment(pulse::VascularCompartment::RightLeg);
        break;
      case eExtracorporealMembraneOxygenationDevice_CannulationLocation::RightSubclavianVein:
        m_nInletConnection = m_data.GetCircuits().GetFluidNode(pulse::CardiovascularNode::RightArm2);
        m_cInletConnection = m_data.GetCompartments().GetLiquidCompartment(pulse::VascularCompartment::RightArm);
        break;
      case eExtracorporealMembraneOxygenationDevice_CannulationLocation::CarotidArtery:
        m_nInletConnection = m_data.GetCircuits().GetFluidNode(pulse::CardiovascularNode::Aorta1);
        m_cInletConnection = m_data.GetCompartments().GetLiquidCompartment(pulse::VascularCompartment::Aorta);
        break;
      case eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation:
        Error("Cannot connect ECMO to body, inlet location not specified");
        return;
      default:
        Error("Unknown InletLocation not specified");
        return;
      }
      
      switch (settings.GetOutletLocation())
      {
      case eExtracorporealMembraneOxygenationDevice_CannulationLocation::InternalJugular:
        m_nOutletConnection = m_data.GetCircuits().GetFluidNode(pulse::CardiovascularNode::VenaCava1);
        m_cOutletConnection = m_data.GetCompartments().GetLiquidCompartment(pulse::VascularCompartment::VenaCava);
        break;
      case eExtracorporealMembraneOxygenationDevice_CannulationLocation::LeftFemoralVein:
        m_nOutletConnection = m_data.GetCircuits().GetFluidNode(pulse::CardiovascularNode::LeftLeg2);
        m_cOutletConnection = m_data.GetCompartments().GetLiquidCompartment(pulse::VascularCompartment::LeftLeg);
        break;
      case eExtracorporealMembraneOxygenationDevice_CannulationLocation::LeftSubclavianVein:
        m_nOutletConnection = m_data.GetCircuits().GetFluidNode(pulse::CardiovascularNode::LeftArm2);
        m_cOutletConnection = m_data.GetCompartments().GetLiquidCompartment(pulse::VascularCompartment::LeftArm);
        break;
      case eExtracorporealMembraneOxygenationDevice_CannulationLocation::RightFemoralVein:
        m_nOutletConnection = m_data.GetCircuits().GetFluidNode(pulse::CardiovascularNode::RightLeg2);
        m_cOutletConnection = m_data.GetCompartments().GetLiquidCompartment(pulse::VascularCompartment::RightLeg);
        break;
      case eExtracorporealMembraneOxygenationDevice_CannulationLocation::RightSubclavianVein:
        m_nOutletConnection = m_data.GetCircuits().GetFluidNode(pulse::CardiovascularNode::RightArm2);
        m_cOutletConnection = m_data.GetCompartments().GetLiquidCompartment(pulse::VascularCompartment::RightArm);
        break;
      case eExtracorporealMembraneOxygenationDevice_CannulationLocation::CarotidArtery:
        m_nOutletConnection = m_data.GetCircuits().GetFluidNode(pulse::CardiovascularNode::Aorta1);
        m_cOutletConnection = m_data.GetCompartments().GetLiquidCompartment(pulse::VascularCompartment::Aorta);
        break;
      case eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation:
        Error("Cannot connect ECMO to body, outlet location not specified");
        return;
      default:
        Error("Unknown InletLocation not specified");
        return;
      }

      m_data.GetCircuits().GetActiveCardiovascularCircuit().AddCircuit(m_data.GetCircuits().GetExtracorporealMembraneOxygenationDeviceCircuit());
      m_data.GetCompartments().GetActiveCardiovascularGraph().AddGraph(m_data.GetCompartments().GetExtracorporealMembraneOxygenationDeviceGraph());

      m_pInletConnection = &m_data.GetCircuits().GetActiveCardiovascularCircuit().CreatePath(*m_nInletConnection, *m_nDrainageCannula, "ExtracorporealMembraneOxygenationDeviceInletConnection");
      m_pOutletConnection = &m_data.GetCircuits().GetActiveCardiovascularCircuit().CreatePath(*m_nReturnCannula, *m_nOutletConnection, "ExtracorporealMembraneOxygenationDeviceOutletConnection");

      m_lInletConnection = &m_data.GetCompartments().CreateLiquidLink(*m_cInletConnection, *m_cDrainageCannula, "ExtracorporealMembraneOxygenationDeviceInletConnection");
      m_lInletConnection->MapPath(*m_pInletConnection);
      m_data.GetCompartments().GetActiveCardiovascularGraph().AddLink(*m_lInletConnection);

      m_lOutletConnection = &m_data.GetCompartments().CreateLiquidLink(*m_cReturnCannula, *m_cOutletConnection, "ExtracorporealMembraneOxygenationDeviceOutletConnection");
      m_lOutletConnection->MapPath(*m_pOutletConnection);
      m_data.GetCompartments().GetActiveCardiovascularGraph().AddLink(*m_lOutletConnection);

      m_data.GetCompartments().StateChange();
      m_data.GetCircuits().GetActiveCardiovascularCircuit().StateChange();
      m_data.GetCompartments().GetActiveCardiovascularGraph().StateChange();

      // Apply settings that require initialization and are not updated from baselines each time-step
      m_nBag->GetNextVolume().Set(settings.GetBagVolume());
      m_nDrainageCannula->GetNextVolume().Set(settings.GetDrainageCannulaVolume());
      m_nReturnCannula->GetNextVolume().Set(settings.GetReturnCannulaVolume());
      m_nDrainageLimb->GetNextVolume().Set(settings.GetDrainageLimbVolume());
      m_nReturnLimb->GetNextVolume().Set(settings.GetReturnLimbVolume());
      m_nInfuser->GetNextVolume().Set(settings.GetInfuserVolume());
      m_nPump->GetNextVolume().Set(settings.GetPumpVolume());
      m_nOxygenator->GetNextVolume().Set(settings.GetOxygenatorVolume());
      m_nInletProbe->GetNextVolume().Set(settings.GetInletProbeVolume());
      m_nOutletProbe->GetNextVolume().Set(settings.GetOutletProbeVolume());

      // Initialize substance values by copying from the vasulature connection
      for (SELiquidSubstanceQuantity* srcSubQ : m_cInletConnection->GetSubstanceQuantities())
      {
        if (!srcSubQ->HasConcentration())
          continue;
        Info("Initial ECMO Concentration: " + srcSubQ->GetSubstance().GetName() + " " + srcSubQ->GetConcentration().ToString());

        for (SELiquidCompartment* tgtCompartment : m_data.GetCompartments().GetExtracorporealMembraneOxygenationDeviceGraph().GetCompartments())
        {
          SELiquidSubstanceQuantity* tgtSubQ = tgtCompartment->GetSubstanceQuantity(srcSubQ->GetSubstance());
          tgtSubQ->GetConcentration().Set(srcSubQ->GetConcentration());
          tgtSubQ->Balance(BalanceLiquidBy::Concentration);
          tgtCompartment->GetPH().Set(m_cInletConnection->GetPH());
          m_data.GetSaturationCalculator().CalculateBloodGasDistribution(*tgtCompartment);
        }
      }

      // The bag concentrations are explicitly set
      // First, remove any existing substances
      for (SELiquidSubstanceQuantity* sq : m_cBag->GetSubstanceQuantities())
      {
        sq->GetConcentration().SetValue(0.0, MassPerVolumeUnit::g_Per_mL);
        sq->Balance(BalanceLiquidBy::Concentration);
      }
      // Now apply the setting
      for (const SESubstanceConcentration* sc : settings.GetBagCompound()->GetComponents())
      {
        m_data.GetSubstances().AddActiveSubstance(sc->GetSubstance());
        SELiquidSubstanceQuantity* sq = m_cBag->GetSubstanceQuantity(sc->GetSubstance());
        sq->GetConcentration().Set(*sc->GetConcentration());
        sq->Balance(BalanceLiquidBy::Concentration);
      }

      m_CurrentInletLocation = settings.GetInletLocation();
      m_CurrentOutletLocation = settings.GetOutletLocation();
      Info("ECMO Attached. Moving blood from the "+eExtracorporealMembraneOxygenationDevice_CannulationLocation_Name(settings.GetInletLocation())+" to the "+eExtracorporealMembraneOxygenationDevice_CannulationLocation_Name(settings.GetOutletLocation()));
    }
  }

  void ExtracorporealMembraneOxygenationDeviceModel::Disconnect()
  {
    m_data.GetCircuits().GetActiveCardiovascularCircuit().RemoveCircuit(m_data.GetCircuits().GetExtracorporealMembraneOxygenationDeviceCircuit());
    m_data.GetCompartments().GetActiveCardiovascularGraph().RemoveGraph(m_data.GetCompartments().GetExtracorporealMembraneOxygenationDeviceGraph());

    if (m_lInletConnection != nullptr)
    {
      m_cInletConnection->RemoveLink(*m_lInletConnection);
      m_cDrainageCannula->RemoveLink(*m_lInletConnection);
      m_data.GetCompartments().GetActiveCardiovascularGraph().RemoveLink(*m_lInletConnection);
      m_data.GetCompartments().DeleteLiquidLink(m_lInletConnection->GetName());
      m_lInletConnection = nullptr;
    }
    if (m_lOutletConnection != nullptr)
    {
      m_cOutletConnection->RemoveLink(*m_lOutletConnection);
      m_cReturnCannula->RemoveLink(*m_lOutletConnection);
      m_data.GetCompartments().GetActiveCardiovascularGraph().RemoveLink(*m_lOutletConnection);
      m_data.GetCompartments().DeleteLiquidLink(m_lOutletConnection->GetName());
      m_lOutletConnection = nullptr;
    }

    if (m_pInletConnection != nullptr)
    {
      m_data.GetCircuits().GetActiveCardiovascularCircuit().RemovePath(*m_pInletConnection);
      m_data.GetCircuits().DeleteFluidPath(m_pInletConnection->GetName());
      m_pInletConnection = nullptr;
    }
    if (m_pOutletConnection != nullptr)
    {
      m_data.GetCircuits().GetActiveCardiovascularCircuit().RemovePath(*m_pOutletConnection);
      m_data.GetCircuits().DeleteFluidPath(m_pOutletConnection->GetName());
      m_pOutletConnection = nullptr;
    }

    m_data.GetCompartments().StateChange();
    m_data.GetCircuits().GetActiveCardiovascularCircuit().StateChange();
    m_data.GetCompartments().GetActiveCardiovascularGraph().StateChange();
  }

  //--------------------------------------------------------------------------------------------------
  /// \brief
  /// Apply the ECMO settings.
  ///
  /// \details
  /// Apply all the ECMO settings that change or are updated from baselines each time-step.
  //--------------------------------------------------------------------------------------------------
  void ExtracorporealMembraneOxygenationDeviceModel::ApplySettings()
  {
    SEExtracorporealMembraneOxygenationDeviceSettings& settings = GetSettings();

    // Pump
    m_pInfuserToPump->GetNextFlowSource().Set(settings.GetPumpFlow());

    // Fluid Administration
    double bagVolumeIncrement_mL = settings.GetInfuserRate(VolumePerTimeUnit::mL_Per_s) * m_data.GetTimeStep_s();
    if (bagVolumeIncrement_mL > m_nBag->GetNextVolume(VolumeUnit::mL))
    {
      Info("The fluid administration bag is exhausted. Setting the infuser rate to zero.");
      m_nBag->GetNextVolume().SetValue(0.0, VolumeUnit::mL);
      settings.GetInfuserRate().SetValue(0.0, VolumePerTimeUnit::mL_Per_s);
    }
    else
    {
      m_nBag->GetNextVolume().Increment(-bagVolumeIncrement_mL, VolumeUnit::mL);
      m_cBag->Balance(BalanceLiquidBy::Concentration);
    }
    m_pBagToInfuser->GetNextFlowSource().Set(settings.GetInfuserRate());

    // Oxygenator
    double O2VolumeRate_mL_Per_s = settings.GetOxygenRate(VolumePerTimeUnit::mL_Per_s);
    double O2MassRate_g_Per_s = O2VolumeRate_mL_Per_s * m_data.GetSubstances().GetO2().GetDensity(MassPerVolumeUnit::g_Per_mL);
    double O2MassChange_g = O2MassRate_g_Per_s * m_data.GetTimeStep_s();
    m_cOxygenator->GetSubstanceQuantity(m_data.GetSubstances().GetO2())->GetMass().Increment(O2MassChange_g, MassUnit::g);

    double CO2VolumeRate_mL_Per_s = settings.GetCarbonDioxideRate(VolumePerTimeUnit::mL_Per_s);
    double CO2MassRate_g_Per_s = CO2VolumeRate_mL_Per_s * m_data.GetSubstances().GetCO2().GetDensity(MassPerVolumeUnit::g_Per_mL);
    double CO2MassChange_g = CO2MassRate_g_Per_s * m_data.GetTimeStep_s();
    double CO2CurrentMass_g = m_cOxygenator->GetSubstanceQuantity(m_data.GetSubstances().GetCO2())->GetMass(MassUnit::g);
    if (CO2MassChange_g > CO2CurrentMass_g)
    {
      // Prevent it from going negative if there isn't enough mass to take out
      m_cOxygenator->GetSubstanceQuantity(m_data.GetSubstances().GetCO2())->GetMass().SetValue(0.0, MassUnit::g);
      CO2VolumeRate_mL_Per_s = CO2CurrentMass_g / m_data.GetTimeStep_s() / m_data.GetSubstances().GetCO2().GetDensity(MassPerVolumeUnit::g_Per_mL);
    }
    else
    {
      m_cOxygenator->GetSubstanceQuantity(m_data.GetSubstances().GetCO2())->GetMass().Increment(-CO2MassChange_g, MassUnit::g);
    }

    m_cOxygenator->Balance(BalanceLiquidBy::Mass);

    // Volumes are updated in StateChange method

    // Resistances
    m_pDrainageCannulaToDrainageLimb->GetNextResistance().Set(settings.GetDrainageCannulaResistance());
    m_pDrainageLimbToInfuser->GetNextResistance().Set(settings.GetDrainageLimbResistance());
    m_pOxygenatorToOutletProbe->GetNextResistance().Set(settings.GetOxygenatorResistance());
    m_pReturnLimbToReturnCannula->GetNextResistance().Set(settings.GetReturnCannulaResistance());
    m_pOutletProbeToReturnLimb->GetNextResistance().Set(settings.GetReturnLimbResistance());

    // We'll set this output here instead of CalculateOutputs so we don't have to use member variables
    GetMembraneLungOxygenContribution().SetValue(O2VolumeRate_mL_Per_s, VolumePerTimeUnit::mL_Per_s);
    GetMembraneLungCarbonDioxideContribution().SetValue(CO2VolumeRate_mL_Per_s, VolumePerTimeUnit::mL_Per_s);
  }

  //--------------------------------------------------------------------------------------------------
  /// \brief
  /// Set the ECMO Outputs.
  ///
  /// \details
  /// Calculate and set all ECMO system data parameter values.
  //--------------------------------------------------------------------------------------------------
  void ExtracorporealMembraneOxygenationDeviceModel::CalculateOutputs()
  {
    GetBloodFlow().Set(m_pOutletProbeToReturnLimb->GetNextFlow());
    GetBagVolume().Set(m_nBag->GetNextVolume());

    GetInletPressure().Set(m_nInletProbe->GetNextPressure());
    GetOutletPressure().Set(m_nOutletProbe->GetNextPressure());
    GetTransmembranePressureGradient().SetValue(GetInletPressure().GetValue(PressureUnit::mmHg) -
      GetOutletPressure().GetValue(PressureUnit::mmHg), PressureUnit::mmHg);
    GetDrainagePressure().Set(m_nDrainageLimb->GetNextPressure());

    GetInletOxygenSaturation().SetValue(m_cInletProbe->GetSubstanceQuantity(m_data.GetSubstances().GetO2())->GetSaturation().GetValue());
    GetOutletOxygenSaturation().SetValue(m_cOutletProbe->GetSubstanceQuantity(m_data.GetSubstances().GetO2())->GetSaturation().GetValue());

    // This Hemoglobin Content is the mass of the hemoglobin only, not the hemoglobin and bound gas.
    // So we have to take our 4 Hb species masses and remove the mass of the gas.
    // Step 1) Get the mass of the bound species, which includes the mass of the bound gas.
    // Step 2) Convert to moles using the molar weight of the bound species (molar mass of bound species includes the mass of the bound gas and the mass of the unbound species).
    // Step 3) Covert moles of the bound species to moles of the unbound species. i.e.multiply by 1 (this step is implied)
    // Step 4) Convert moles of the unbound species to mass in order to get a total mass of hemoglobin (as opposed to a total mass of hemoglobin plus the bound gases).
    double totalHb_g = m_cDrainageLimb->GetSubstanceQuantity(m_data.GetSubstances().GetHb())->GetMass(MassUnit::g);
    double totalHbO2_g = (m_cDrainageLimb->GetSubstanceQuantity(m_data.GetSubstances().GetHbO2())->GetMass(MassUnit::g) / m_data.GetSubstances().GetHbO2().GetMolarMass(MassPerAmountUnit::g_Per_mol)) * m_data.GetSubstances().GetHb().GetMolarMass(MassPerAmountUnit::g_Per_mol);
    double totalHbCO2_g = (m_cDrainageLimb->GetSubstanceQuantity(m_data.GetSubstances().GetHbCO2())->GetMass(MassUnit::g) / m_data.GetSubstances().GetHbCO2().GetMolarMass(MassPerAmountUnit::g_Per_mol)) * m_data.GetSubstances().GetHb().GetMolarMass(MassPerAmountUnit::g_Per_mol);
    double totalHBO2CO2_g = (m_cDrainageLimb->GetSubstanceQuantity(m_data.GetSubstances().GetHbO2CO2())->GetMass(MassUnit::g) / m_data.GetSubstances().GetHbO2CO2().GetMolarMass(MassPerAmountUnit::g_Per_mol)) * m_data.GetSubstances().GetHb().GetMolarMass(MassPerAmountUnit::g_Per_mol);
    // We're ignoring HBCO
    double totalHemoglobinO2Hemoglobin_g = totalHb_g + totalHbO2_g + totalHbCO2_g + totalHBO2CO2_g;
    // Now grab the volume to determine the concentration
    double drainageLimbVolume_dL = m_cDrainageLimb->GetVolume(VolumeUnit::dL);
    GetHemoglobinConcentration().SetValue(totalHemoglobinO2Hemoglobin_g / drainageLimbVolume_dL, MassPerVolumeUnit::g_Per_dL);
  }

  //--------------------------------------------------------------------------------------------------
  /// \brief
  /// ECMO preprocess function
  ///
  /// \details
  /// Applies all the settings and calculates the output parameters.
  //--------------------------------------------------------------------------------------------------
  void ExtracorporealMembraneOxygenationDeviceModel::PreProcess()
  {
    if (m_data.GetActions().GetEquipmentActions().HasExtracorporealMembraneOxygenationDeviceConfiguration())
    {
      GetSettings().ProcessConfiguration(m_data.GetActions().GetEquipmentActions().GetExtracorporealMembraneOxygenationDeviceConfiguration(), m_data.GetSubstances());
      m_data.GetActions().GetEquipmentActions().RemoveExtracorporealMembraneOxygenationDeviceConfiguration();
      StateChange();
    }

    SEExtracorporealMembraneOxygenationDeviceSettings& settings = GetSettings();
    if (settings.GetInletLocation() != eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation &&
      settings.GetOutletLocation() != eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation)
    {
      ApplySettings();

      //TODO: Why are these needed? They should be vascular leaf compartments and automatically calculated.
      for (SELiquidCompartment* cmpt : m_data.GetCompartments().GetExtracorporealMembraneOxygenationDeviceGraph().GetCompartments())
      {
        if (cmpt == m_cBag)
        {
          continue;
        }
        m_data.GetSaturationCalculator().CalculateBloodGasDistribution(*cmpt);
      }

      CalculateOutputs();
    }
  }

  //--------------------------------------------------------------------------------------------------
  /// \brief
  /// ECMO process function
  ///
  /// \details
  /// The current Pulse implementation has no specific process functionality for the ECMO device.
  /// ECMO processing is currently done as part of the combined circuit methodology.
  //--------------------------------------------------------------------------------------------------
  void ExtracorporealMembraneOxygenationDeviceModel::Process(bool /*solve_and_transport*/)
  {
    ComputeExposedModelParameters();
  }

  //--------------------------------------------------------------------------------------------------
  /// \brief
  /// ECMO postprocess function
  ///
  /// \details
  /// The substance masses and the concentrations are updated for all of the nodes in the ECMO device
  /// circuit during post process. 
  /// The ECMO volumes are updated based on the previously calculated nodal analysis.
  /// ECMO postprocessing is currently done as part of the combined circuit methodology.
  //--------------------------------------------------------------------------------------------------
  void ExtracorporealMembraneOxygenationDeviceModel::PostProcess(bool /*solve_and_transport*/)
  {
  }

  void ExtracorporealMembraneOxygenationDeviceModel::ComputeExposedModelParameters()
  {
  }

END_NAMESPACE

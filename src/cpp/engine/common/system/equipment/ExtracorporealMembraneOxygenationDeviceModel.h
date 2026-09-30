/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once

#include "engine/common/system/Model.h"
#include "engine/common/system/Systems.h"
#include "cdm/circuit/fluid/SEFluidCircuitCalculator.h"
#include "cdm/compartment/fluid/SEGasCompartmentGraph.h"

class SEEquipmentActionCollection;
class SEGasCompartment;
class SELiquidCompartment;
class SEGasSubstanceQuantity;
class SEFluidCircuitNode;
class SEFluidCircuitPath;

namespace pulse
{
  class PBEquipment;
  class EngineTest;
  /**
   * @brief
   * Generic ECMO.
   */
  class PULSE_DECL ExtracorporealMembraneOxygenationDeviceModel : public ExtracorporealMembraneOxygenationDeviceSystem, public Model
  {
    friend PBEquipment;//friend the serialization class
    friend EngineTest;
  public:
    ExtracorporealMembraneOxygenationDeviceModel(Data& pc);
    virtual ~ExtracorporealMembraneOxygenationDeviceModel();

    void Clear() override;

    // Set members to a stable homeostatic state
    void Initialize() override;
    // Set pointers and other member varialbes common to both homeostatic initialization and loading a state
    void SetUp() override;

    void StateChange() override;

    void AtSteadyState() override {}
    void PreProcess() override;
    void Process(bool solve_and_transport = true) override;
    void PostProcess(bool solve_and_transport = true) override;

  protected:
    void ComputeExposedModelParameters() override;
    void Disconnect();
    void ApplySettings();
    void CalculateOutputs();
    double MembranePartialPressureGradientDiffusion(SEGasCompartment& pulmonary, SELiquidCompartment& vascular, SESubstance& sub, double diffusingCapacity_mL_Per_s_mmHg, double timestep_s);

    // Serializable member variables (Set in Initialize and in schema)

    // Stateless member variable (Set in SetUp())
    eExtracorporealMembraneOxygenationDevice_CannulationLocation m_CurrentInletLocation;
    eExtracorporealMembraneOxygenationDevice_CannulationLocation m_CurrentOutletLocation;

    // Liquid Compartments
    SELiquidCompartment* m_cDrainageCannula;
    SELiquidCompartment* m_cReturnCannula;
    SELiquidCompartment* m_cDrainageLimb;
    SELiquidCompartment* m_cReturnLimb;
    SELiquidCompartment* m_cInfuser;
    SELiquidCompartment* m_cPump;
    SELiquidCompartment* m_cOxygenatorLiquid;
    SELiquidCompartment* m_cInletProbe;
    SELiquidCompartment* m_cOutletProbe;
    SELiquidCompartment* m_cBag;
    // Dyanmic
    SELiquidCompartment* m_cInletConnection;
    SELiquidCompartment* m_cOutletConnection;

    // Gas Compartments
    SEGasCompartment* m_Environment;
    SEGasCompartment* m_cBlender;
    SEGasCompartment* m_cOxygenatorGas;

    // Liquid Links
    // Dynamic
    SELiquidCompartmentLink* m_lInletConnection;
    SELiquidCompartmentLink* m_lOutletConnection;

    // Gas Links
    SEGasCompartmentLink* m_lBlenderToOxygenator;
    SEGasCompartmentLink* m_lAmbientToOxygenator;

    // Nodes
    SEFluidCircuitNode* m_nDrainageCannula;
    SEFluidCircuitNode* m_nReturnCannula;
    SEFluidCircuitNode* m_nDrainageLimb;
    SEFluidCircuitNode* m_nReturnLimb;
    SEFluidCircuitNode* m_nInfuser;
    SEFluidCircuitNode* m_nPump;
    SEFluidCircuitNode* m_nOxygenatorLiquid;
    SEFluidCircuitNode* m_nInletProbe;
    SEFluidCircuitNode* m_nOutletProbe;
    SEFluidCircuitNode* m_nBag;
    // Dyanmic
    SEFluidCircuitNode* m_nInletConnection;
    SEFluidCircuitNode* m_nOutletConnection;

    // Gas Nodes
    SEFluidCircuitNode* m_nBlender;
    SEFluidCircuitNode* m_nOxygenatorGas;

    // Liquid Paths
    SEFluidCircuitPath* m_pDrainageCannulaToDrainageLimb;
    SEFluidCircuitPath* m_pDrainageLimbToInfuser;
    SEFluidCircuitPath* m_pInfuserToPump;
    SEFluidCircuitPath* m_pOxygenatorToOutletProbe;
    SEFluidCircuitPath* m_pOutletProbeToReturnLimb;
    SEFluidCircuitPath* m_pReturnLimbToReturnCannula;
    SEFluidCircuitPath* m_pGroundToBag;
    SEFluidCircuitPath* m_pBagToInfuser;
    // Dyanmic
    SEFluidCircuitPath* m_pInletConnection;
    SEFluidCircuitPath* m_pOutletConnection;

    // Gas Paths
    SEFluidCircuitPath* m_pBlenderToOxygenator;
    SEFluidCircuitPath* m_pAmbientToOxygenator;

    // Solvers
    SEFluidCircuitCalculator* m_Calculator;
    SEGasTransporter* m_GasTransporter;
  };
END_NAMESPACE

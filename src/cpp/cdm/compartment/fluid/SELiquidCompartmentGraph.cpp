/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "cdm/CommonDefs.h"
#include "cdm/compartment/fluid/SELiquidCompartmentGraph.h"

#include "cdm/properties/SEScalarMass.h"
#include "cdm/properties/SEScalarMassPerVolume.h"

void SELiquidCompartmentGraph::BalanceByIntensive()
{
  for (auto cmpt : GetCompartments())
    cmpt->Balance(BalanceLiquidBy::Concentration);
}

void SELiquidCompartmentGraph::AddGraph(SELiquidCompartmentGraph& graph)
{
  for (SELiquidCompartment* cmpt : graph.GetCompartments())
    AddCompartment(*cmpt);
  for (SELiquidCompartmentLink* lnk : graph.GetLinks())
    AddLink(*lnk);
}

void SELiquidCompartmentGraph::RemoveGraph(SELiquidCompartmentGraph& graph)
{
  for (SELiquidCompartmentLink* link : graph.GetLinks())
  {
    auto it = std::find(m_CompartmentLinks.begin(), m_CompartmentLinks.end(), link);
    if (it != m_CompartmentLinks.end())
    {
      RemoveLink(*link);
    }
  }
  for (SELiquidCompartment* cmpt : graph.GetCompartments())
  {
    auto it = std::find(m_Compartments.begin(), m_Compartments.end(), cmpt);
    if (it != m_Compartments.end())
    {
      RemoveCompartment(*cmpt);
    }
  }
}

template class SECompartmentGraph<SELiquidCompartment, SELiquidCompartmentLink>;

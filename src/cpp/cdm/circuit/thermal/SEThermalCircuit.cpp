/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "cdm/CommonDefs.h"
#include "cdm/circuit/thermal/SEThermalCircuit.h"
#include "cdm/circuit/SECircuitManager.h"

SEThermalCircuit::SEThermalCircuit(const std::string& name, SECircuitManager& mgr) : SECircuit<SEThermalCircuitNode, SEThermalCircuitPath>(name, mgr.GetLogger()), m_Mgr(mgr)
{

}
SEThermalCircuit::~SEThermalCircuit()
{
  Clear();
}

SEThermalCircuitNode& SEThermalCircuit::CreateNode(const std::string& name)
{
  SEThermalCircuitNode* node = m_Mgr.GetThermalNode(name);
  if (node == nullptr)
    node = &m_Mgr.CreateThermalNode(name);
  AddNode(*node);
  return *node;
}
SEThermalCircuitPath& SEThermalCircuit::CreatePath(SEThermalCircuitNode& src, SEThermalCircuitNode& tgt, const std::string& name)
{
  SEThermalCircuitPath* path = m_Mgr.GetThermalPath(name);
  if (path == nullptr)
    path = &m_Mgr.CreateThermalPath(src, tgt, name);
  AddPath(*path);
  return *path;
}

void SEThermalCircuit::AddCircuit(SEThermalCircuit& circuit)
{
  for (SEThermalCircuitNode* node : circuit.GetNodes())
    AddNode(*node);
  for (SEThermalCircuitPath* path : circuit.GetPaths())
    AddPath(*path);
}

void SEThermalCircuit::RemoveCircuit(SEThermalCircuit& circuit)
{
  for (SEThermalCircuitPath* path : circuit.GetPaths())
  {
    auto it = std::find(m_Paths.begin(), m_Paths.end(), path);
    if (it != m_Paths.end())
    {
      RemovePath(*path);
    }
  }
  for (SEThermalCircuitNode* node : circuit.GetNodes())
  {
    if (node->IsReferenceNode())
      continue;
    auto it = std::find(m_Nodes.begin(), m_Nodes.end(), node);
    if (it != m_Nodes.end())
    {
      RemoveNode(*node);
    }
  }
}

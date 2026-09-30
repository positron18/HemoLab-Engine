/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once
#include "engine/common/system/equipment/ExtracorporealMembraneOxygenationDeviceModel.h"
#include "engine/human_adult/whole_body/controller/Controller.h"

namespace pulse { namespace human_adult_whole_body
{
  class PULSE_DECL ExtracorporealMembraneOxygenationDeviceModel : public pulse::ExtracorporealMembraneOxygenationDeviceModel
  {
    friend class EngineTest;
  public:
    ExtracorporealMembraneOxygenationDeviceModel(pulse::Data& data) : pulse::ExtracorporealMembraneOxygenationDeviceModel(data) {}
    virtual ~ExtracorporealMembraneOxygenationDeviceModel() = default;
  };
END_NAMESPACE_EX

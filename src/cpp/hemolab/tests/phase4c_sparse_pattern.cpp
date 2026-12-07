#include "engine/PulseEngine.h"
#include "cdm/circuit/SECircuitManager.h"
#include "cdm/circuit/fluid/SEFluidCircuit.h"
#include "cdm/circuit/fluid/SEFluidCircuitCalculator.h"

#include <iostream>

namespace {
const auto& pressure = PressureUnit::mmHg;
const auto& volume = VolumeUnit::mL;
const auto& flow = VolumePerTimeUnit::mL_Per_s;
const auto& capacitance = VolumePerPressureUnit::mL_Per_mmHg;
const auto& resistance = PressureTimePerVolumeUnit::mmHg_s_Per_mL;
const auto& inertance = PressureTimeSquaredPerVolumeUnit::mmHg_s2_Per_mL;

struct Fixture {
  Logger log;
  SECircuitManager manager{&log};
  SEFluidCircuit& circuit = manager.CreateFluidCircuit("cache test");
  SEFluidCircuitNode& ground = circuit.CreateNode("ground");
  SEFluidCircuitNode& supply = circuit.CreateNode("supply");
  SEFluidCircuitNode& secondary = circuit.CreateNode("secondary");
  SEFluidCircuitNode& outlet = circuit.CreateNode("outlet");
  SEFluidCircuitPath& feed = circuit.CreatePath(ground, supply, "driver");
  SEFluidCircuitPath& secondaryFeed = circuit.CreatePath(ground, secondary, "secondary driver");
  SEFluidCircuitPath& bypass = circuit.CreatePath(secondary, outlet, "bypass");

  Fixture()
  {
    log.LogToConsole(false);
    ground.SetAsReferenceNode();
    ground.GetPressure().SetValue(0, pressure);
    supply.GetPressure().SetValue(0, pressure);
    secondary.GetPressure().SetValue(0, pressure);
    outlet.GetPressure().SetValue(0, pressure);
    outlet.GetVolumeBaseline().SetValue(20, volume);
    feed.GetPressureSourceBaseline().SetValue(0, pressure);
    secondaryFeed.GetPressureSourceBaseline().SetValue(0, pressure);
    bypass.GetResistanceBaseline().SetValue(.3, resistance);
    circuit.CreatePath(supply, outlet, "load").GetResistanceBaseline().SetValue(.4, resistance);
    circuit.CreatePath(outlet, ground, "storage").GetComplianceBaseline().SetValue(1, capacitance);
    circuit.SetNextAndCurrentFromBaselines();
    circuit.StateChange();
  }

  void step(SEFluidCircuitCalculator& solver, int index)
  {
    if (index == 3 || index == 9) {
      circuit.RemovePath(bypass);
      circuit.StateChange();
    } else if (index == 6) {
      circuit.AddPath(bypass);
      circuit.StateChange();
    }
    feed.GetNextPressureSource().SetValue(3 + .8 * index, pressure);
    secondaryFeed.GetNextPressureSource().SetValue(8 - .1 * index, pressure);
    if (index < 3 || (index >= 6 && index < 9))
      bypass.GetNextResistance().SetValue(.3 + .1*index, resistance);
    solver.Process(circuit, index % 2 == 0 ? .005 : .002);
    solver.PostProcess(circuit);
  }
};
}

int main()
{
  Fixture cached, cold;
  SEFluidCircuitCalculator persistent{capacitance, flow, inertance, pressure, volume, resistance, &cached.log};
  for (int i = 0; i < 12; ++i) {
    SEFluidCircuitCalculator fresh{capacitance, flow, inertance, pressure, volume, resistance, &cold.log};
    cached.step(persistent, i);
    cold.step(fresh, i);
    if (cached.outlet.GetVolume(volume) != cold.outlet.GetVolume(volume) ||
        cached.outlet.GetPressure(pressure) != cold.outlet.GetPressure(pressure) ||
        cached.feed.GetFlow(flow) != cold.feed.GetFlow(flow) ||
        cached.secondaryFeed.GetFlow(flow) != cold.secondaryFeed.GetFlow(flow)) {
      std::cerr << "Cached SparseLU differs from cold solve at step " << i << '\n';
      return 1;
    }
  }
  return 0;
}

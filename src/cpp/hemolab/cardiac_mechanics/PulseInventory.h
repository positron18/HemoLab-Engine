#pragma once

class SELiquidCompartmentGraph;

namespace hemolab::cardiac {

struct TracerInventory {
    double sodium_mg = 0;
    double hemoglobin_mg = 0;
    double oxygen_mmol = 0;
};

[[nodiscard]] TracerInventory inventory(const SELiquidCompartmentGraph& graph, bool include_oxygen = false);

} // namespace hemolab::cardiac

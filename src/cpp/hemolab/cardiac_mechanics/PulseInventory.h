#pragma once

class SELiquidCompartmentGraph;

namespace hemolab::cardiac {

struct TracerInventory {
    double sodium_mg = 0;
    double hemoglobin_mg = 0;
};

[[nodiscard]] TracerInventory inventory(const SELiquidCompartmentGraph& graph);

} // namespace hemolab::cardiac

#include "PulseInventory.h"

#include "engine/PulseEngine.h"
#include "cdm/compartment/fluid/SELiquidCompartmentGraph.h"
#include "cdm/compartment/substances/SELiquidSubstanceQuantity.h"
#include "cdm/properties/SEScalarMass.h"
#include "cdm/properties/SEScalarMassPerAmount.h"
#include "cdm/substance/SESubstance.h"

namespace hemolab::cardiac {

TracerInventory inventory(const SELiquidCompartmentGraph& graph, bool include_oxygen)
{
    TracerInventory total;
    for (const auto* c : graph.GetCompartments()) {
        if (c->HasChildren())
            continue;
        for (const auto* quantity : c->GetSubstanceQuantities()) {
            if (!quantity->HasMass())
                continue;
            const auto name = quantity->GetSubstance().GetName();
            if (name == "Sodium")
                total.sodium_mg += quantity->GetMass(MassUnit::mg);
            else if (name == "Hemoglobin" || name == "Oxyhemoglobin" ||
                     name == "Carbaminohemoglobin" || name == "OxyCarbaminohemoglobin")
                total.hemoglobin_mg += quantity->GetMass(MassUnit::mg);
            if (include_oxygen && (name == "Oxygen" || name == "Oxyhemoglobin" || name == "OxyCarbaminohemoglobin")) {
                const double molecules = name == "Oxygen" ? 1 : 4;
                total.oxygen_mmol += molecules * quantity->GetMass(MassUnit::g) /
                    quantity->GetSubstance().GetMolarMass(MassPerAmountUnit::g_Per_mmol);
            }
        }
    }
    return total;
}

} // namespace hemolab::cardiac

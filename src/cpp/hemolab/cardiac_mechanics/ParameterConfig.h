#pragma once

#include "PulseBiventricular.h"

#include <filesystem>
#include <string>
#include <string_view>

namespace hemolab::cardiac {

struct CalibrationConfig {
    CardiacMode mode = CardiacMode::Coronary;
    BiventricularParameters parameters{};
};

void validate_biventricular_parameters(const BiventricularParameters& parameters);

[[nodiscard]] CalibrationConfig parse_calibration_config(std::string_view json);
[[nodiscard]] CalibrationConfig load_calibration_config(const std::filesystem::path& file);
[[nodiscard]] std::string serialize_calibration_config(const CalibrationConfig& config);
void save_calibration_config(const std::filesystem::path& file, const CalibrationConfig& config);

[[nodiscard]] BiventricularParameters parse_biventricular_parameters(
    std::string_view json, BiventricularParameters base = {});
[[nodiscard]] std::string serialize_biventricular_parameters(const BiventricularParameters& parameters);

[[nodiscard]] std::string_view to_string(CardiacMode mode);
[[nodiscard]] CardiacMode cardiac_mode_from_string(std::string_view text);
[[nodiscard]] std::string_view to_string(CouplingMode mode);
[[nodiscard]] CouplingMode coupling_mode_from_string(std::string_view text);
[[nodiscard]] std::string_view to_string(PassiveLaw law);
[[nodiscard]] PassiveLaw passive_law_from_string(std::string_view text);

} // namespace hemolab::cardiac

# ============================================
# Hemorrhage Validation Study
# ============================================
# Purpose: Validate hemorrhagic shock simulation against experimental animal data
# Protocol: 40% blood volume loss (20% over 10 min + 20% over 30 min)
# Groups: No resuscitation, Crystalloid resuscitation, RBC resuscitation
#
# Note: main.cpp is self-contained and implements the entire hemorrhage testing framework
# without external dependencies. Support files (ControllerBase, InjuryProtocol, ScenarioConfig)
# are kept for potential future use but not currently compiled.
#
# VS_DEBUGGER_WORKING_DIRECTORY is set to ${CMAKE_INSTALL_PREFIX}/bin for all executables.
# This ensures Visual Studio automatically sets the working directory to the install/bin folder,
# where all Pulse data files (substances, config, patients, etc.) are located.
# This way relative paths in code (e.g., ./states/..., ./substances/) work correctly.

# --- Driver executable (Hemorrhage testing) ---
add_executable_ex(HemorrhageValidationDriver
  main.cpp
)

target_link_libraries(HemorrhageValidationDriver
  PRIVATE Pulse
)

set_target_properties(HemorrhageValidationDriver PROPERTIES
  FOLDER "Studies/HemorrhageValidation"
  VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_INSTALL_PREFIX}/bin"
)

# --- Swine profile generator (Creates patient state files) ---
add_executable_ex(SwineProfileGenerator
  generate_swine_profiles.cpp
)

target_link_libraries(SwineProfileGenerator
  PRIVATE Pulse
)

set_target_properties(SwineProfileGenerator PROPERTIES
  FOLDER "Studies/HemorrhageValidation"
  VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_INSTALL_PREFIX}/bin"
)

# --- Sensitivity analysis runner (Parameter perturbation for V&V) ---
add_executable_ex(SensitivityAnalysisRunner
  sensitivity_analysis_runner.cpp
)

target_link_libraries(SensitivityAnalysisRunner
  PRIVATE Pulse
)

set_target_properties(SensitivityAnalysisRunner PROPERTIES
  FOLDER "Studies/HemorrhageValidation"
  VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_INSTALL_PREFIX}/bin"
)

# --- Parameter extraction utility (Documents engine parameters) ---
add_executable_ex(ParameterExtractionUtility
  parameter_extraction_utility.cpp
)

target_link_libraries(ParameterExtractionUtility
  PRIVATE Pulse
)

set_target_properties(ParameterExtractionUtility PROPERTIES
  FOLDER "Studies/HemorrhageValidation"
  VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_INSTALL_PREFIX}/bin"
)

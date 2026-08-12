# ============================================
# Hemorrhage Validation Study
# ============================================
# Purpose: Validate hemorrhagic shock simulation against experimental animal data
# Protocol: 40% blood volume loss (20% over 10 min + 20% over 30 min)
# Groups: No resuscitation, Crystalloid resuscitation, RBC resuscitation
#
# Note: comprehensive_study_runner.cpp is the primary study driver implementing all
# hemorrhage scenarios (monophasic matrix, biphasic series, and validation studies).
# Obsolete files are retained for reference but not compiled:
#   - obsolete_main.cpp, obsolete_extended_study_runner.cpp (legacy runners)
#   - generate_swine_profiles.cpp, sensitivity_analysis_runner.cpp (no longer needed)
#
# VS_DEBUGGER_WORKING_DIRECTORY is set to ${CMAKE_INSTALL_PREFIX}/bin for all executables.
# This ensures Visual Studio automatically sets the working directory to the install/bin folder,
# where all Pulse data files (substances, config, patients, etc.) are located.
# This way relative paths in code (e.g., ./states/..., ./substances/) work correctly.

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

# --- Comprehensive study runner (All scenarios: monophasic, biphasic, validation) ---
add_executable_ex(ComprehensiveStudyRunner
  comprehensive_study_runner.cpp
)

target_link_libraries(ComprehensiveStudyRunner
  PRIVATE Pulse
)

set_target_properties(ComprehensiveStudyRunner PROPERTIES
  FOLDER "Studies/HemorrhageValidation"
  VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_INSTALL_PREFIX}/bin"
)

# ============================================
# PolytraumaResuscitation (Engine + Driver)
# ============================================

# --- Engine library ---
add_library_ex(PolytraumaResuscitationEngine STATIC
  H_FILES
    ControllerBase.h
    InjuryProtocol.h
    ScenarioConfig.h
    ScenarioFactory.h
    TherapyManager.h
    HemorrhageResuscitationAlgorithms.h
    Objective2Config.h
    Objective3Config.h
    polytraumaresuscitationengine_export.h
  CPP_FILES
    ControllerBase.cpp
    InjuryProtocol.cpp
    ScenarioConfig.cpp
    ScenarioFactory.cpp
    TherapyManager.cpp
    HemorrhageResuscitationAlgorithms.cpp
    Objective2Config.cpp
    Objective3Config.cpp
  PUBLIC_DEPENDS
    Pulse
  INSTALL_HEADER_DIR
    study/polytrauma_resuscitation
  NO_INSTALL
)
set_target_properties(PolytraumaResuscitationEngine PROPERTIES
  FOLDER "Studies/PolytraumaResuscitation"
)

# --- Driver executable ---
add_executable_ex(PolytraumaResuscitationDriver
  main.cpp
)

target_link_libraries(PolytraumaResuscitationDriver
  PRIVATE PolytraumaResuscitationEngine
)

set_target_properties(PolytraumaResuscitationDriver PROPERTIES
  FOLDER "Studies/PolytraumaResuscitation"
)

# --- Injury Testing executable (Hemorrhage Only, No Resuscitation) ---
add_executable_ex(InjuryTestingDriver
  main_injury.cpp
)

target_link_libraries(InjuryTestingDriver
  PRIVATE PolytraumaResuscitationEngine
)

set_target_properties(InjuryTestingDriver PROPERTIES
  FOLDER "Studies/PolytraumaResuscitation"
)

# --- Objective 2 executable (Injury Diversity - LHS Parameter Space) ---
add_executable_ex(Objective2Driver
  main_objective2.cpp
)

target_link_libraries(Objective2Driver
  PRIVATE PolytraumaResuscitationEngine
)

set_target_properties(Objective2Driver PROPERTIES
  FOLDER "Studies/PolytraumaResuscitation"
)

# --- Objective 3 executable (Biological Variability - eFAST Sensitivity Analysis) ---
add_executable_ex(Objective3Driver
  main_objective3.cpp
)

target_link_libraries(Objective3Driver
  PRIVATE PolytraumaResuscitationEngine
)

set_target_properties(Objective3Driver PROPERTIES
  FOLDER "Studies/PolytraumaResuscitation"
)
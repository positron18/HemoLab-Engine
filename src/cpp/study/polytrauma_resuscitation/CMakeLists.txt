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
    polytraumaresuscitationengine_export.h
  CPP_FILES
    ControllerBase.cpp
    InjuryProtocol.cpp
    ScenarioConfig.cpp
    ScenarioFactory.cpp
    TherapyManager.cpp
    HemorrhageResuscitationAlgorithms.cpp
  PUBLIC_DEPENDS
    Pulse
  INSTALL_HEADER_DIR
    study/polytrauma_resuscitation
  NO_INSTALL
)

target_include_directories(PolytraumaResuscitationEngine
  PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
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

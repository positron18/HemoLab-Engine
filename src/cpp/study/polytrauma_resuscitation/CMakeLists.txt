add_library_ex(PolytraumaResuscitationEngine STATIC
  H_FILES
    HemorrhageResuscitationAlgorithms.h
  CPP_FILES
    HemorrhageResuscitationAlgorithms.cpp
  PUBLIC_DEPENDS
    Pulse
  INSTALL_HEADER_DIR
    study/polytrauma_resuscitation
  NO_INSTALL
  )
set_target_properties(PolytraumaResuscitationEngine PROPERTIES FOLDER "Studies//PolytraumaResuscitation")

add_executable_ex(PolytraumaResuscitationDriver main.cpp)
set_target_properties(PolytraumaResuscitationDriver PROPERTIES FOLDER "Studies//PolytraumaResuscitation")
target_link_libraries(PolytraumaResuscitationDriver PolytraumaResuscitationEngine)
add_executable(test_hemolab_phase2a phase2a_cardiac_mechanics.cpp)
target_include_directories(test_hemolab_phase2a PRIVATE "${CMAKE_SOURCE_DIR}/src/cpp" "${DST_ROOT}/cpp")
target_compile_features(test_hemolab_phase2a PRIVATE cxx_std_20)
target_link_libraries(test_hemolab_phase2a PRIVATE Pulse)

add_executable(test_hemolab_phase2d phase2d_interdependence.cpp)
target_include_directories(test_hemolab_phase2d PRIVATE "${CMAKE_SOURCE_DIR}/src/cpp" "${DST_ROOT}/cpp")
target_compile_features(test_hemolab_phase2d PRIVATE cxx_std_20)
target_link_libraries(test_hemolab_phase2d PRIVATE Pulse)

add_test(NAME hemolab_phase2a_regression COMMAND test_hemolab_phase2a)
add_test(NAME hemolab_phase2d_unit COMMAND test_hemolab_phase2d --unit)

if(HemoLab_TEST_CHECKPOINT AND EXISTS "${HemoLab_TEST_CHECKPOINT}")
  set(_py "${HemoLab_TEST_PYTHON}")
  if(NOT _py)
    if(Python3_EXECUTABLE)
      set(_py "${Python3_EXECUTABLE}")
    else()
      find_package(Python3 COMPONENTS Interpreter QUIET)
      set(_py "${Python3_EXECUTABLE}")
    endif()
  endif()
  set(_workdir "${HemoLab_TEST_WORKDIR}")
  if(NOT _workdir)
    set(_workdir "${CMAKE_INSTALL_PREFIX}/bin")
  endif()

  if(_py)
    add_test(NAME hemolab_phase2d_rollback_septum_lv
      COMMAND "${_py}" "${CMAKE_CURRENT_SOURCE_DIR}/compare_rollback.py"
        "$<TARGET_FILE:test_hemolab_phase2d>" --rollback "${HemoLab_TEST_CHECKPOINT}" SeptumOnly LV
      WORKING_DIRECTORY "${_workdir}")
    add_test(NAME hemolab_phase2d_rollback_coupled_rv
      COMMAND "${_py}" "${CMAKE_CURRENT_SOURCE_DIR}/compare_rollback.py"
        "$<TARGET_FILE:test_hemolab_phase2d>" --rollback "${HemoLab_TEST_CHECKPOINT}" SeptumAndPericardium RV
      WORKING_DIRECTORY "${_workdir}")
  endif()

  add_test(NAME hemolab_phase2d_checkpoint_roundtrip
    COMMAND test_hemolab_phase2d --checkpoint "${HemoLab_TEST_CHECKPOINT}" "${CMAKE_CURRENT_BINARY_DIR}/ckpt_test"
    WORKING_DIRECTORY "${_workdir}")
  add_test(NAME hemolab_phase2d_effusion_guard
    COMMAND test_hemolab_phase2d --effusion-guard "${HemoLab_TEST_CHECKPOINT}"
    WORKING_DIRECTORY "${_workdir}")
endif()

add_executable(test_hemolab_phase3a phase3a_atrial_mechanics.cpp)
target_include_directories(test_hemolab_phase3a PRIVATE "${CMAKE_SOURCE_DIR}/src/cpp" "${DST_ROOT}/cpp")
target_compile_features(test_hemolab_phase3a PRIVATE cxx_std_20)
target_link_libraries(test_hemolab_phase3a PRIVATE Pulse)

if(HemoLab_TEST_CHECKPOINT AND EXISTS "${HemoLab_TEST_CHECKPOINT}")
  add_test(NAME hemolab_phase3a_integration
    COMMAND test_hemolab_phase3a "${HemoLab_TEST_CHECKPOINT}" "${CMAKE_CURRENT_BINARY_DIR}/phase3a.state"
    WORKING_DIRECTORY "${_workdir}")
  if(_py)
    add_test(NAME hemolab_phase3a_rollback
      COMMAND "${_py}" "${CMAKE_CURRENT_SOURCE_DIR}/compare_rollback.py"
        "$<TARGET_FILE:test_hemolab_phase3a>" "${HemoLab_TEST_CHECKPOINT}" --rollback
      WORKING_DIRECTORY "${_workdir}")
  endif()
endif()

add_executable(test_hemolab_phase3b phase3b_cardiopulmonary_mechanics.cpp)
target_include_directories(test_hemolab_phase3b PRIVATE "${CMAKE_SOURCE_DIR}/src/cpp" "${DST_ROOT}/cpp")
target_compile_features(test_hemolab_phase3b PRIVATE cxx_std_20)
target_link_libraries(test_hemolab_phase3b PRIVATE Pulse)
add_test(NAME hemolab_phase3b_laws COMMAND test_hemolab_phase3b --laws)

if(HemoLab_TEST_CHECKPOINT AND EXISTS "${HemoLab_TEST_CHECKPOINT}")
  add_test(NAME hemolab_phase3b_integration
    COMMAND test_hemolab_phase3b "${HemoLab_TEST_CHECKPOINT}" "${CMAKE_CURRENT_BINARY_DIR}/phase3b.state"
    WORKING_DIRECTORY "${_workdir}")
  if(_py)
    add_test(NAME hemolab_phase3b_rollback
      COMMAND "${_py}" "${CMAKE_CURRENT_SOURCE_DIR}/compare_rollback.py"
        "$<TARGET_FILE:test_hemolab_phase3b>" "${HemoLab_TEST_CHECKPOINT}" --rollback
      WORKING_DIRECTORY "${_workdir}")
  endif()
endif()

add_executable(test_hemolab_phase3c phase3c_arterial_mechanics.cpp)
target_include_directories(test_hemolab_phase3c PRIVATE "${CMAKE_SOURCE_DIR}/src/cpp" "${DST_ROOT}/cpp")
target_compile_features(test_hemolab_phase3c PRIVATE cxx_std_20)
target_link_libraries(test_hemolab_phase3c PRIVATE Pulse)
add_test(NAME hemolab_phase3c_laws COMMAND test_hemolab_phase3c --laws)

if(HemoLab_TEST_CHECKPOINT AND EXISTS "${HemoLab_TEST_CHECKPOINT}")
  foreach(variant finite dynamic)
    add_test(NAME "hemolab_phase3c_${variant}"
      COMMAND test_hemolab_phase3c "${HemoLab_TEST_CHECKPOINT}" "${variant}" "${CMAKE_CURRENT_BINARY_DIR}/phase3c-${variant}.state"
      WORKING_DIRECTORY "${_workdir}")
  endforeach()
  if(_py)
    add_test(NAME hemolab_phase3c_rollback
      COMMAND "${_py}" "${CMAKE_CURRENT_SOURCE_DIR}/compare_rollback.py"
        "$<TARGET_FILE:test_hemolab_phase3c>" "${HemoLab_TEST_CHECKPOINT}" dynamic --rollback
      WORKING_DIRECTORY "${_workdir}")
  endif()
endif()

if(HemoLab_TEST_CHECKPOINT AND HemoLab_TEST_WORKDIR)
  add_executable(test_hemolab_phase3d phase3d_coronary.cpp)
  target_include_directories(test_hemolab_phase3d PRIVATE "${CMAKE_SOURCE_DIR}/src/cpp" "${DST_ROOT}/cpp")
  target_compile_features(test_hemolab_phase3d PRIVATE cxx_std_20)
  target_link_libraries(test_hemolab_phase3d PRIVATE Pulse)
  add_test(NAME hemolab_phase3d_pressure_sweep COMMAND test_hemolab_phase3d --sweep)
  add_test(NAME hemolab_phase3d_coronary COMMAND test_hemolab_phase3d "${HemoLab_TEST_CHECKPOINT}"
    "${CMAKE_CURRENT_BINARY_DIR}/phase3d-coronary.state")
  set_tests_properties(hemolab_phase3d_coronary PROPERTIES WORKING_DIRECTORY "${HemoLab_TEST_WORKDIR}")
endif()

add_executable(test_hemolab_phase4a phase4a_initialization_config.cpp)
target_include_directories(test_hemolab_phase4a PRIVATE "${CMAKE_SOURCE_DIR}/src/cpp" "${DST_ROOT}/cpp")
target_compile_features(test_hemolab_phase4a PRIVATE cxx_std_20)
target_link_libraries(test_hemolab_phase4a PRIVATE Pulse)
add_test(NAME hemolab_phase4a_config_roundtrip COMMAND test_hemolab_phase4a --config-roundtrip)

if(HemoLab_TEST_CHECKPOINT AND HemoLab_TEST_WORKDIR)
  add_test(NAME hemolab_phase4a_v7_checkpoint
    COMMAND test_hemolab_phase4a --v7-checkpoint "${HemoLab_TEST_CHECKPOINT}"
      "${CMAKE_CURRENT_BINARY_DIR}/phase4a-v7.state"
    WORKING_DIRECTORY "${HemoLab_TEST_WORKDIR}")
  add_test(NAME hemolab_phase4a_fresh_init
    COMMAND test_hemolab_phase4a --fresh-init "${CMAKE_CURRENT_BINARY_DIR}/phase4a-fresh.state"
    WORKING_DIRECTORY "${HemoLab_TEST_WORKDIR}")
endif()

add_executable(test_hemolab_phase4c_sparse_pattern phase4c_sparse_pattern.cpp)
target_include_directories(test_hemolab_phase4c_sparse_pattern PRIVATE "${CMAKE_SOURCE_DIR}/src/cpp" "${DST_ROOT}/cpp")
target_compile_features(test_hemolab_phase4c_sparse_pattern PRIVATE cxx_std_20)
target_link_libraries(test_hemolab_phase4c_sparse_pattern PRIVATE Pulse)
add_test(NAME hemolab_phase4c_sparse_pattern COMMAND test_hemolab_phase4c_sparse_pattern)

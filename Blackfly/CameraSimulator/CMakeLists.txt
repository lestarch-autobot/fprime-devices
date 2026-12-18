####
# Blackfly/CameraSimulator: host test-support program, one process per simulated camera.
# Not an F Prime component: no FPP model. The library holds everything but main().
####
register_fprime_library(
    Blackfly_CameraSimulator
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/RegisterTable.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/RegisterModel.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ImageRenderer.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/CameraCore.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Simulator.cpp"
  DEPENDS
    Fw_Types
)

register_fprime_executable(
    blackfly-camsim
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/Main.cpp"
  DEPENDS
    Blackfly_CameraSimulator
)

register_fprime_ut(
    Blackfly_CameraSimulator_ut_exe
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/TestMain.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/CoreHarness.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/CoreTests.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/StreamTests.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/ImageTests.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/ProcessHarness.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/ProcessTests.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/LoadTests.cpp"
  DEPENDS
    Blackfly_CameraSimulator
)
if (TARGET Blackfly_CameraSimulator_ut_exe)
    # The recorded traces of the reference camera, and the program the Process tests start
    target_compile_definitions(Blackfly_CameraSimulator_ut_exe PRIVATE
        CAMSIM_TRUTH_DIR="${CMAKE_CURRENT_LIST_DIR}/../pathfinder/truth"
        CAMSIM_REFERENCE_DIR="${CMAKE_CURRENT_LIST_DIR}/test/ut/reference"
        CAMSIM_BINARY="$<TARGET_FILE:blackfly-camsim>")
    target_compile_options(Blackfly_CameraSimulator_ut_exe PRIVATE -O2)
    add_dependencies(Blackfly_CameraSimulator_ut_exe blackfly-camsim)
endif()

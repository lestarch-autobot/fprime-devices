# Stand-alone F Prime project that builds CameraSimulator and its unit tests.
#   cmake -S . -B build -DFPRIME_FRAMEWORK_PATH=<nasa/fprime> -DFPRIME_PROJECT_ROOT=<this repository> -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Debug
cmake_minimum_required(VERSION 3.16)
project(CameraSimulatorBuild C CXX)
include("${FPRIME_FRAMEWORK_PATH}/cmake/FPrime.cmake")
include("${FPRIME_FRAMEWORK_PATH}/cmake/FPrime-Code.cmake")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../..")

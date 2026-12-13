# Builds the upstream NPnP example plus the replication benchmark (docker/bench.cpp).
cmake_minimum_required(VERSION 3.10)
project(NPnP_bench CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
add_compile_options(-O3)
find_package(OpenCV REQUIRED)
find_package(Eigen3 3.3 REQUIRED)
set(S ${CMAKE_CURRENT_SOURCE_DIR}/../src)
file(GLOB PNP_SRC ${S}/PnP/PnpInput.cpp ${S}/Utils_pnp/Parsing.cpp ${S}/PnP/PnpObjective.cpp
     ${S}/PnP/PnpProblemSolver.cpp ${S}/PnP/DualVar.cpp ${S}/PnP/PnpBarrierMethodSolver.cpp
     ${S}/Utils_pnp/GeneralUtils.cpp ${S}/PnP/PnpResult.cpp ${S}/PnP/PnpLocalSearch.cpp
     ${S}/PnP/QuaternionVector.cpp ${S}/NewtonPnP/NewtonPnP.cpp)
add_executable(npnp_bench bench.cpp ${PNP_SRC})
target_include_directories(npnp_bench PRIVATE ${S} ${S}/Utils_pnp ${S}/PnP ${S}/NewtonPnP ${OpenCV_INCLUDE_DIRS})
target_link_libraries(npnp_bench ${OpenCV_LIBS} Eigen3::Eigen)

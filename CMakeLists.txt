cmake_minimum_required(VERSION 3.20)
project(pretrade_risk_gateway_cpp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(risk_gateway_bench src/main.cpp)
target_include_directories(risk_gateway_bench PRIVATE include)

if (MSVC)
  target_compile_options(risk_gateway_bench PRIVATE /O2 /W4)
else()
  target_compile_options(risk_gateway_bench PRIVATE -O3 -march=native -Wall -Wextra -Wpedantic)
endif()

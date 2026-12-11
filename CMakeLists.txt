cmake_minimum_required(VERSION 3.22)
project(FinanceTerminal VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/utf-8)
endif()

# Portable Qt6 setup (Windows ARM64 / x64 / Linux / macOS / Android)
find_package(Qt6 REQUIRED COMPONENTS Core Network WebSockets Widgets)
qt_standard_project_setup()

# Strict layered architecture (compile-time enforced unidirectional dependencies):
#   Layer 0: ft_domain   (Pure C++20, zero Qt)
#   Layer 1: ft_backtest (Pure C++20, depends ONLY on ft_domain)
#   Layer 2: ft_data     (depends ONLY on ft_domain + Qt6::Core + Qt6::Network)
#   Layer 3: ft_ui       (depends ONLY on ft_domain + Qt6::Widgets)
#   Layer 4: app         (Composition root wiring ft_ui <-> ft_data <-> ft_backtest)
add_subdirectory(libs/domain)
add_subdirectory(libs/backtest)
add_subdirectory(libs/data)
add_subdirectory(libs/ui)
add_subdirectory(app)

option(FT_BUILD_TESTS "Build standalone C++ unit tests for domain and backtest" ON)
if(FT_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

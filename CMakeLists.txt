cmake_minimum_required(VERSION 3.14)
project(SmartOrderRouter VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Warnings
if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/include)

# Source files
set(SOR_SOURCES
    src/Order.cpp
    src/Venue.cpp
    src/MarketDataSimulator.cpp
    src/PreTradeValidator.cpp
    src/RegulationChecker.cpp
    src/TWAPGenerator.cpp
    src/SmartOrderRouter.cpp
    src/FIXMessage.cpp
    src/FIXEngine.cpp
    src/main.cpp
)

add_executable(sor_app ${SOR_SOURCES})

# Optional: install
install(TARGETS sor_app DESTINATION bin)

# Copy config
configure_file(${CMAKE_SOURCE_DIR}/config/sor_config.json
               ${CMAKE_BINARY_DIR}/sor_config.json COPYONLY)

message(STATUS "Smart Order Router configured. Build with: cmake --build .")

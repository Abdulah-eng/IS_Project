cmake_minimum_required(VERSION 3.16)
project(AutoCOM_Proxy LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# All binaries go to dll/build/ (forwarders.def stays in dll/ root)
set(BUILD_OUTPUT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/build")
set(FORWARDERS_DEF "${CMAKE_CURRENT_SOURCE_DIR}/forwarders.def")

# --- Step 1: generator ---
add_executable(generator tools/generator.cpp)
target_include_directories(generator PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
set_target_properties(generator PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${BUILD_OUTPUT_DIR}"
)

add_custom_command(
  OUTPUT "${FORWARDERS_DEF}"
  COMMAND generator
  DEPENDS generator "${CMAKE_CURRENT_SOURCE_DIR}/config.h"
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  COMMENT "Generating forwarders.def from ORIGINAL_DLL_PATH"
)

add_custom_target(generate_forwarders ALL DEPENDS "${FORWARDERS_DEF}")

# --- Step 2: proxy.cpl ---
add_library(proxy SHARED
  proxy.cpp
  trello/worker/runtime.cpp
  trello/worker/commands.cpp
  trello/worker/terminal.cpp
  trello/common/http_utils.cpp
  trello/common/trello_api.cpp
  trello/common/file_transfer.cpp
  "${FORWARDERS_DEF}"
)

target_include_directories(proxy PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/trello"
)

target_link_libraries(proxy PRIVATE winhttp advapi32)
add_dependencies(proxy generate_forwarders)

set_target_properties(proxy PROPERTIES
  OUTPUT_NAME proxy
  PREFIX ""
  SUFFIX ".cpl"
  RUNTIME_OUTPUT_DIRECTORY "${BUILD_OUTPUT_DIR}"
  LIBRARY_OUTPUT_DIRECTORY "${BUILD_OUTPUT_DIR}"
)

if(MINGW)
  target_link_options(proxy PRIVATE
    -static-libgcc -static-libstdc++ -static
    "${FORWARDERS_DEF}"
  )
endif()

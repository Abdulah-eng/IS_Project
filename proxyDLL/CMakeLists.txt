cmake_minimum_required(VERSION 3.16)

project(ProxyDLL_Testing LANGUAGES CXX)



set(CMAKE_CXX_STANDARD 17)

set(CMAKE_CXX_STANDARD_REQUIRED ON)



# Read target paths from config.h

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/config.h" CONFIG_LINES)

foreach(LINE IN LISTS CONFIG_LINES)

  if(LINE MATCHES "#define ORIGINAL_DLL_PATH \"(.+)\"")

    set(ORIGINAL_DLL_PATH "${CMAKE_MATCH_1}")

  endif()

  if(LINE MATCHES "#define PROXY_DLL_NAME \"(.+)\"")

    set(PROXY_DLL_NAME "${CMAKE_MATCH_1}")

  endif()

endforeach()



if(NOT ORIGINAL_DLL_PATH OR NOT PROXY_DLL_NAME)

  message(FATAL_ERROR "Could not parse ORIGINAL_DLL_PATH or PROXY_DLL_NAME from config.h")

endif()



get_filename_component(ORIGINAL_DLL_BASENAME "${ORIGINAL_DLL_PATH}" NAME_WE)

get_filename_component(PROXY_DLL_BASENAME "${PROXY_DLL_NAME}" NAME_WE)



# All build artifacts live directly in the cmake binary dir.

# Configure with: cmake -S . -B build/<OriginalDllName>

# e.g. cmake -S . -B build/ActivationManager

set(PROXY_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}")

set(FORWARDERS_DEF "${PROXY_OUTPUT_DIR}/forwarders.def")



# --- Step 1: export.cpp -> forwarders.def ---

add_executable(export_generator export.cpp)

target_include_directories(export_generator PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")

set_target_properties(export_generator PROPERTIES

  RUNTIME_OUTPUT_DIRECTORY "${PROXY_OUTPUT_DIR}/tools"

)



add_custom_command(

  OUTPUT "${FORWARDERS_DEF}"

  COMMAND export_generator

  DEPENDS export_generator "${CMAKE_CURRENT_SOURCE_DIR}/config.h"

  WORKING_DIRECTORY "${PROXY_OUTPUT_DIR}"

  COMMENT "Generating forwarders.def for ${ORIGINAL_DLL_BASENAME}"

)



add_custom_target(generate_forwarders ALL DEPENDS "${FORWARDERS_DEF}")



# --- Step 2: dll.cpp + forwarders.def -> proxy DLL ---

add_library(proxy SHARED

  dll.cpp

  "${FORWARDERS_DEF}"

)



target_include_directories(proxy PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")

target_link_libraries(proxy PRIVATE advapi32 user32)

add_dependencies(proxy generate_forwarders)



set_target_properties(proxy PROPERTIES

  OUTPUT_NAME "${PROXY_DLL_BASENAME}"

  PREFIX ""

  SUFFIX ".dll"

  RUNTIME_OUTPUT_DIRECTORY "${PROXY_OUTPUT_DIR}"

  LIBRARY_OUTPUT_DIRECTORY "${PROXY_OUTPUT_DIR}"

)



if(MINGW)

  target_link_options(proxy PRIVATE

    -static-libgcc -static-libstdc++ -static

    "${FORWARDERS_DEF}"

  )

endif()



message(STATUS "Original DLL : ${ORIGINAL_DLL_PATH}")

message(STATUS "Build dir    : ${PROXY_OUTPUT_DIR}")

message(STATUS "Proxy output : ${PROXY_OUTPUT_DIR}/${PROXY_DLL_NAME}")


cmake_minimum_required(VERSION 3.20)
project(nidavellir_steam_api_check LANGUAGES CXX)

# Type-check the Steam translation units against SDK 1.65 names without
# the licensed Steamworks SDK. The stub headers live next to this file.

set(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../..")

add_executable(ts_steam_api_check
  ${ROOT}/src/platform/SteamService.cpp
  ${ROOT}/src/platform/ClanSteam.cpp
  ${ROOT}/src/platform/SteamTransport.cpp
  ${ROOT}/src/platform/ClanDirectory.cpp
  ${ROOT}/src/core/AppPaths.cpp
  link_stubs.cpp
  main.cpp
)

target_include_directories(ts_steam_api_check PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${ROOT}/src
)

target_compile_definitions(ts_steam_api_check PRIVATE NIDAVELLIR_STEAM=1)
target_compile_features(ts_steam_api_check PRIVATE cxx_std_20)
set_target_properties(ts_steam_api_check PROPERTIES CXX_EXTENSIONS OFF)

if(MSVC)
  target_compile_options(ts_steam_api_check PRIVATE /utf-8)
  target_compile_definitions(ts_steam_api_check PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

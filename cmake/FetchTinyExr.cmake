# tinyexr (BSD-3) and its bundled miniz (public domain) for OpenEXR decode.
# Fetched by hash; nothing is committed.
include(FetchContent)
enable_language(C)
FetchContent_Declare(
  ts_tinyexr
  URL      https://raw.githubusercontent.com/syoyo/tinyexr/v1.0.9/tinyexr.h
  URL_HASH SHA256=24590c2e0e7e7210e7bda2e2c9d60f2fac72952f62b06c43fe1f8d4de4fdc29e
  DOWNLOAD_NO_EXTRACT TRUE
)
FetchContent_Declare(
  ts_exr_miniz_h
  URL      https://raw.githubusercontent.com/syoyo/tinyexr/v1.0.9/deps/miniz/miniz.h
  URL_HASH SHA256=295d1a0041aea09609598c0f1f35c1977ca05ad662acbadcfdaac44c140af37b
  DOWNLOAD_NO_EXTRACT TRUE
)
FetchContent_Declare(
  ts_exr_miniz_c
  URL      https://raw.githubusercontent.com/syoyo/tinyexr/v1.0.9/deps/miniz/miniz.c
  URL_HASH SHA256=44d54a3caedf3eae0adc6b6e5a5024c5ba6543abc81d20e741d0353b801e57d3
  DOWNLOAD_NO_EXTRACT TRUE
)
FetchContent_MakeAvailable(ts_tinyexr ts_exr_miniz_h ts_exr_miniz_c)
add_library(ts_exr_miniz STATIC ${ts_exr_miniz_c_SOURCE_DIR}/miniz.c)
target_include_directories(ts_exr_miniz PUBLIC ${ts_exr_miniz_h_SOURCE_DIR})
if(NOT MSVC)
  target_compile_options(ts_exr_miniz PRIVATE -w)
endif()
add_library(ts_tinyexr INTERFACE)
target_include_directories(ts_tinyexr INTERFACE ${ts_tinyexr_SOURCE_DIR})
target_link_libraries(ts_tinyexr INTERFACE ts_exr_miniz)
target_compile_definitions(ts_tinyexr INTERFACE TS_HAS_TINYEXR=1)

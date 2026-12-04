cmake_minimum_required(VERSION "3.21")
project("spiraldrive" LANGUAGES NONE)

set(KEIL_C251_ROOT "C:/Keil_v5/C251" CACHE PATH "Keil C251 installation directory")
include("cmake/KeilC251.cmake")

get_filename_component(SPIRALDRIVE_REPOSITORY_ROOT "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(SPIRALDRIVE_PATCHER_ROOT "${SPIRALDRIVE_REPOSITORY_ROOT}/tools/fwpatch-plextor")
find_program(CARGO "cargo" REQUIRED)
if(CMAKE_HOST_WIN32)
  set(SPIRALDRIVE_PATCHER "${SPIRALDRIVE_PATCHER_ROOT}/target/release/fwpatch-plextor.exe")
else()
  set(SPIRALDRIVE_PATCHER "${SPIRALDRIVE_PATCHER_ROOT}/target/release/fwpatch-plextor")
endif()
add_custom_target("fwpatch-plextor"
  COMMAND "${CARGO}" "build" "--release" "--locked" "--manifest-path" "${SPIRALDRIVE_PATCHER_ROOT}/Cargo.toml" "--target-dir" "${SPIRALDRIVE_PATCHER_ROOT}/target"
  BYPRODUCTS "${SPIRALDRIVE_PATCHER}" VERBATIM)

find_program(CLANG_FORMAT "clang-format")
if(CLANG_FORMAT)
  file(GLOB_RECURSE SPIRALDRIVE_FORMAT_SOURCES CONFIGURE_DEPENDS "src/*.c" "src/*.h")
  add_custom_target("format" COMMAND "${CLANG_FORMAT}" "-i" ${SPIRALDRIVE_FORMAT_SOURCES} VERBATIM)
  add_custom_target("check-format" COMMAND "${CLANG_FORMAT}" "--dry-run" "--Werror" ${SPIRALDRIVE_FORMAT_SOURCES} VERBATIM)
endif()

add_subdirectory("src")

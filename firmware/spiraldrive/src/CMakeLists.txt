file(GLOB SPIRALDRIVE_SHARED_SOURCES CONFIGURE_DEPENDS "*.c")
file(GLOB SPIRALDRIVE_SHARED_HEADERS CONFIGURE_DEPENDS "*.h")

# builds the payload of the firmware in the calling directory from its sources and the shared ones into
# build/spiraldrive/<name>/payload, the remaining arguments are Keil link and HEX options
function(spiraldrive_add_payload name)
  file(GLOB sources CONFIGURE_DEPENDS "*.c" "*.a51")
  file(GLOB headers CONFIGURE_DEPENDS "*.h")
  # one order by file name, whichever directory a source is in
  list(APPEND sources ${SPIRALDRIVE_SHARED_SOURCES})
  list(SORT sources COMPARE FILE_BASENAME)
  keil_c251_add_target("${name}-payload" ALL WARNINGS_AS_ERRORS OUTPUT_NAME "c4" OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/${name}/payload"
    SOURCES ${sources} HEADERS ${headers} ${SPIRALDRIVE_SHARED_HEADERS} INCLUDE_DIRECTORIES "." ".."
    COMPILE_OPTIONS "ROM(HUGE)" ASSEMBLE_OPTIONS "MODSRC" ${ARGN})
endfunction()

# packages data/<model>/<original> with firmware/<model>/<description> and the payload of the named firmware
function(spiraldrive_add_image model original description payload)
  set(original "${SPIRALDRIVE_REPOSITORY_ROOT}/data/${model}/${original}")
  set(description "${SPIRALDRIVE_REPOSITORY_ROOT}/firmware/${model}/${description}")
  get_filename_component(stem "${original}" NAME_WLE)
  get_filename_component(extension "${original}" LAST_EXT)
  set(patched "${PROJECT_BINARY_DIR}/${model}/${stem}_patched${extension}")
  add_custom_command(OUTPUT "${patched}"
    COMMAND "${SPIRALDRIVE_PATCHER}" "${original}" "${description}"
    DEPENDS "${payload}-payload" "fwpatch-plextor" "${SPIRALDRIVE_PATCHER}" "${original}" "${description}"
      "$<TARGET_PROPERTY:${payload}-payload,KEIL_C251_HEX_FILE>" "$<TARGET_PROPERTY:${payload}-payload,KEIL_C251_MAP_FILE>"
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/${model}" VERBATIM)
  add_custom_target("${model}" ALL DEPENDS "${patched}")
endfunction()

add_subdirectory("px-w5224a")
add_subdirectory("px-760a")

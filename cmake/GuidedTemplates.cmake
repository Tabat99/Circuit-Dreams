# Native validator reuses the editor's storage objects, with no SDL dependency.
add_executable(cd-guided-validator tools/validate_guided.c $<TARGET_OBJECTS:cd_editor_storage>)
target_include_directories(cd-guided-validator PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/editor")
target_link_libraries(cd-guided-validator PRIVATE circuit_dreams)
target_compile_features(cd-guided-validator PRIVATE c_std_99)
if(CMAKE_CROSSCOMPILING AND NOT CMAKE_CROSSCOMPILING_EMULATOR)
 message(FATAL_ERROR "Embedding guided examples requires running cd-guided-validator. For cross builds, set CMAKE_CROSSCOMPILING_EMULATOR, or build natively.")
endif()
file(GLOB _cd_guided_files CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/guided-templates/*.lg")
list(SORT _cd_guided_files)
if(NOT _cd_guided_files)
 message(FATAL_ERROR "guided-templates/ must contain at least one guided-01.lg .. guided-99.lg file")
endif()
set(_cd_guided_manifest "${CMAKE_CURRENT_BINARY_DIR}/generated/guided_manifest.txt")
file(GENERATE OUTPUT "${_cd_guided_manifest}" CONTENT "${_cd_guided_files}\n")
set(_cd_validate_commands)
foreach(_cd_file IN LISTS _cd_guided_files)
 get_filename_component(_cd_name "${_cd_file}" NAME)
 if(NOT _cd_name MATCHES "^guided-[0-9][0-9]\\.lg$" OR _cd_name STREQUAL "guided-00.lg")
  message(FATAL_ERROR "Invalid guided example filename: ${_cd_name}. Use guided-01.lg .. guided-99.lg; gaps are allowed.")
 endif()
 list(APPEND _cd_validate_commands COMMAND cd-guided-validator "${_cd_file}")
endforeach()
set(_cd_guided_header "${CMAKE_CURRENT_BINARY_DIR}/generated/guided_templates.h")
add_custom_command(OUTPUT "${_cd_guided_header}"
 ${_cd_validate_commands}
 COMMAND "${CMAKE_COMMAND}" "-DCD_GUIDED_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/guided-templates"
         "-DCD_GUIDED_OUTPUT=${_cd_guided_header}"
         -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedGuidedTemplates.cmake"
 DEPENDS cd-guided-validator "${_cd_guided_manifest}" ${_cd_guided_files} "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedGuidedTemplates.cmake"
 COMMENT "Validating and embedding guided examples" VERBATIM)
# Finish validation/generation before the library's compilation dependency
# scan as well as before compilation (important when files are removed).
add_custom_target(cd-guided-data DEPENDS "${_cd_guided_header}")
add_dependencies(cd_editor_document cd-guided-data)
target_include_directories(cd_editor_document PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")

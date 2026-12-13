set(_cd_audio_output "${CMAKE_CURRENT_BINARY_DIR}/generated/audio_demos.h")
set(_cd_audio_inputs)
foreach(_name channel-test simple-melody sound-effects three-part-demo)
 list(APPEND _cd_audio_inputs "${CMAKE_CURRENT_SOURCE_DIR}/audio-examples/${_name}.vgm")
endforeach()
add_custom_command(OUTPUT "${_cd_audio_output}"
 COMMAND "${CMAKE_COMMAND}" "-DCD_AUDIO_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/audio-examples"
         "-DCD_AUDIO_OUTPUT=${_cd_audio_output}" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedAudioDemos.cmake"
 DEPENDS ${_cd_audio_inputs} "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedAudioDemos.cmake"
 COMMENT "Embedding original audio demos" VERBATIM)
add_custom_target(cd-audio-data DEPENDS "${_cd_audio_output}")
add_dependencies(circuit_dreams cd-audio-data)
target_include_directories(circuit_dreams PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")

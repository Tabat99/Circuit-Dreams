# Document snapshots used by editing and undo can exceed the
# Windows linker default (1 MiB). Reserve address space, not 16 MiB of committed
# RAM. Apply to our executables only; SDL and downstream library clients retain
# their own linker settings. Call after declaring the directory's targets.
function(cd_configure_windows_stacks)
 if(NOT WIN32)
  return()
 endif()
 get_property(_cd_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
 foreach(_cd_target IN LISTS _cd_targets)
  get_target_property(_cd_type "${_cd_target}" TYPE)
  if(_cd_type STREQUAL "EXECUTABLE")
   if(MSVC)
    target_link_options("${_cd_target}" PRIVATE "/STACK:16777216")
   else()
    # MSYS2 UCRT64 / MinGW, including GNU-style Clang drivers.
    target_link_options("${_cd_target}" PRIVATE "-Wl,--stack,16777216")
   endif()
  endif()
 endforeach()
endfunction()

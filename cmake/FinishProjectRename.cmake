# One-time removal of obsolete renamed files after applying the changed-files ZIP.
# Validate every candidate before deleting any; preserve locally modified sources.
get_filename_component(_cd_rename_root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(_cd_renamed_files
 "src/logic_gates.c|src/circuit_dreams.c|292da2a18e6e800fad15575246054000cce9a6faf99a259bea4d10a451dbd5e2"
 "include/logic_gates.h|include/circuit_dreams.h|e6587e022f02aaa4f682c9ec581ba028767e04b3d9d318c7a26cf425cf86d801"
 "cmake/LogicGatesConfig.cmake|cmake/CircuitDreamsConfig.cmake|a1d31e183e473564e582f322e2afe68e00d686a5166b0c564c060d3e3a2e2261"
 "packaging/application-x-logiclab-design.png|packaging/application-x-circuitdreams-design.png|c13809cc4d7f057ce13ba3fbdde3090f7ccd7e6c6ef51000e293f26afbe56afd"
 "packaging/io.github.mjd.LogicLab.png|packaging/io.github.mjd.CircuitDreams.png|6601d731c2ae6a0d47672271769ad989f5114b91db4671dab69cfe6e25a18de6"
 "packaging/application-x-logiclab-design.svg|packaging/application-x-circuitdreams-design.svg|4c51d492106e298ba6b1c83eb76060f0e0779e9a06bd34bec910039e36400958"
 "packaging/io.github.mjd.LogicLab.desktop|packaging/io.github.mjd.CircuitDreams.desktop|cc97023b8deb731f383fda27aae99cb5bce73f873e5c4aecce021430df1f6bb3"
 "packaging/io.github.mjd.LogicLab.svg|packaging/io.github.mjd.CircuitDreams.svg|a5c8f42da0e44c11b0206238ac88bb054d71b82df9a5a8750148ca4ab40c7f88"
 "packaging/LogicLab.ico|packaging/CircuitDreams.ico|e24e49e42c060c37f2a865cc60211c4a77cada7fb97e704a67badd10aca53ab8"
 "packaging/LogicLab.iss|packaging/CircuitDreams.iss|37a1368857041907af1af7511774d05e531b2aa03e2fe2b065f2452528dd41de"
 "packaging/io.github.mjd.LogicLab.xml|packaging/io.github.mjd.CircuitDreams.xml|5d4617a41fab69ac64fd62f0200f211412f963926064f9bec35398e1c10db949"
 "packaging/LogicLab.rc.in|packaging/CircuitDreams.rc.in|4052cde1e13400bbdf0ea2b7dd091c324b8ba684d0761a7c7016b46b35c9ffa2"
 )
foreach(_cd_entry IN LISTS _cd_renamed_files)
 string(REPLACE "|" ";" _cd_fields "${_cd_entry}")
 list(GET _cd_fields 0 _cd_old)
 list(GET _cd_fields 1 _cd_new)
 list(GET _cd_fields 2 _cd_expected)
 if(EXISTS "${_cd_rename_root}/${_cd_old}")
  if(NOT EXISTS "${_cd_rename_root}/${_cd_new}")
   message(FATAL_ERROR "Incomplete rename patch: missing ${_cd_new}")
  endif()
  file(SHA256 "${_cd_rename_root}/${_cd_old}" _cd_actual)
  if(NOT _cd_actual STREQUAL _cd_expected)
   message(FATAL_ERROR "Locally modified obsolete file: ${_cd_old}. Preserve your edits in ${_cd_new}, then remove the obsolete file and configure again.")
  endif()
 endif()
endforeach()
foreach(_cd_entry IN LISTS _cd_renamed_files)
 string(REPLACE "|" ";" _cd_fields "${_cd_entry}")
 list(GET _cd_fields 0 _cd_old)
 if(EXISTS "${_cd_rename_root}/${_cd_old}")
  file(REMOVE "${_cd_rename_root}/${_cd_old}")
  message(STATUS "Removed obsolete renamed file: ${_cd_old}")
 endif()
endforeach()
unset(_cd_renamed_files)
unset(_cd_rename_root)

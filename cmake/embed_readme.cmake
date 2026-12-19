if(NOT INPUT OR NOT OUTPUT)
  message(FATAL_ERROR "embed_readme.cmake needs INPUT and OUTPUT")
endif()

file(READ "${INPUT}" text)
if(text MATCHES "\\)NPHELP\"")
  message(FATAL_ERROR "${INPUT} contains the help-text delimiter")
endif()

get_filename_component(output_dir "${OUTPUT}" DIRECTORY)
file(MAKE_DIRECTORY "${output_dir}")
if(NOT text MATCHES "\n$")
  string(APPEND text "\n")
endif()

file(WRITE "${OUTPUT}"
"#pragma once

inline constexpr const char kHelpText[] = R\"NPHELP(${text})NPHELP\";
")

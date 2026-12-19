cmake_minimum_required(VERSION 3.16)
project(noppapeli VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()
# v1.15.2 is commit b514bdc898e2951020cbdca1304b75f5950d1f59. A commit archive
# stays put if the tag is moved.
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/b514bdc898e2951020cbdca1304b75f5950d1f59.tar.gz
  URL_HASH SHA256=9257316d65d6259f6596bc4fa5464092305ab3f3d9dc6d7e5780ab462d8baa64
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

FetchContent_Declare(
  nlohmann_json
  URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
  URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
set(JSON_Install OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(nlohmann_json)

set(HTTPLIB_USE_OPENSSL_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
set(HTTPLIB_USE_ZLIB_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
set(HTTPLIB_USE_BROTLI_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
set(HTTPLIB_USE_ZSTD_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
set(HTTPLIB_INSTALL OFF CACHE BOOL "" FORCE)
set(HTTPLIB_TEST OFF CACHE BOOL "" FORCE)
# v0.72.0 is commit 573302761d94ac186b892938e112fec4e337f6da. A commit archive
# stays put if the tag is moved.
FetchContent_Declare(
  httplib
  URL https://github.com/yhirose/cpp-httplib/archive/573302761d94ac186b892938e112fec4e337f6da.tar.gz
  URL_HASH SHA256=3e3045d98cdd4885c5fb36172ab73041a78ab80dd8d712df29b218d59ee48db0
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(httplib)

set(NP_HELP_HPP ${CMAKE_BINARY_DIR}/generated/help_text.hpp)
add_custom_command(
  OUTPUT ${NP_HELP_HPP}
  COMMAND ${CMAKE_COMMAND}
          -DINPUT=${CMAKE_SOURCE_DIR}/README.md
          -DOUTPUT=${NP_HELP_HPP}
          -P ${CMAKE_SOURCE_DIR}/cmake/embed_readme.cmake
  DEPENDS ${CMAKE_SOURCE_DIR}/README.md ${CMAKE_SOURCE_DIR}/cmake/embed_readme.cmake
  VERBATIM
)
add_custom_target(help_text DEPENDS ${NP_HELP_HPP})

function(np_warnings target)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
  endif()
endfunction()

add_library(game
  src/game/scoring.cpp
  src/game/match.cpp
)
target_include_directories(game PUBLIC ${CMAKE_SOURCE_DIR}/src)
np_warnings(game)

add_library(computer
  src/computer/policy.cpp
)
target_link_libraries(computer PUBLIC game)
np_warnings(computer)

add_library(terminal_ui
  src/terminal/text.cpp
  src/terminal/session.cpp
  src/terminal/scores.cpp
)
target_link_libraries(terminal_ui PUBLIC game computer)
np_warnings(terminal_ui)

add_library(server_core
  src/server/room.cpp
  src/server/protocol.cpp
)
target_link_libraries(server_core PUBLIC game computer nlohmann_json::nlohmann_json)
np_warnings(server_core)

add_executable(noppapeli_server src/server/main.cpp ${NP_HELP_HPP})
target_include_directories(noppapeli_server PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_BINARY_DIR}/generated)
target_link_libraries(noppapeli_server PRIVATE server_core httplib::httplib)
add_dependencies(noppapeli_server help_text)
np_warnings(noppapeli_server)

add_executable(noppapeli src/terminal/main.cpp ${NP_HELP_HPP})
target_include_directories(noppapeli PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_BINARY_DIR}/generated)
target_link_libraries(noppapeli PRIVATE terminal_ui)
add_dependencies(noppapeli help_text)
np_warnings(noppapeli)

enable_testing()
add_executable(game_tests
  tests/scoring_test.cpp
  tests/match_test.cpp
  tests/computer_test.cpp
  tests/dice_test.cpp
  tests/text_test.cpp
  tests/session_test.cpp
  tests/scores_test.cpp
  tests/room_test.cpp
)
target_link_libraries(game_tests PRIVATE GTest::gtest_main game computer terminal_ui server_core)
np_warnings(game_tests)
include(GoogleTest)
gtest_discover_tests(game_tests)

add_test(NAME noppapeli_help COMMAND noppapeli --help)
set_tests_properties(noppapeli_help PROPERTIES PASS_REGULAR_EXPRESSION "cmake --build build")
add_test(NAME noppapeli_server_help COMMAND noppapeli_server --help)
set_tests_properties(noppapeli_server_help PROPERTIES PASS_REGULAR_EXPRESSION "cmake --build build")

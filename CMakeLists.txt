cmake_minimum_required(VERSION 3.16)
project(noppapeli VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

FetchContent_Declare(
  nlohmann_json
  URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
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
FetchContent_Declare(
  httplib
  URL https://github.com/yhirose/cpp-httplib/archive/refs/tags/v0.72.0.zip
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(httplib)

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

add_executable(noppapeli_server src/server/main.cpp)
target_link_libraries(noppapeli_server PRIVATE server_core httplib::httplib)
np_warnings(noppapeli_server)

add_executable(noppapeli src/terminal/main.cpp)
target_link_libraries(noppapeli PRIVATE terminal_ui)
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

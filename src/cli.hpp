#pragma once

#include "help_text.hpp"

#include <iostream>
#include <string_view>

namespace np {

inline bool wants_help(int argc, char* const argv[]) {
  for (int i = 1; i < argc; ++i) {
    const std::string_view arg{argv[i]};
    if (arg == "--help" || arg == "-h") {
      return true;
    }
  }
  return false;
}

inline void print_help() { std::cout << kHelpText; }

}  // namespace np

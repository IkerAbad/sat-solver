#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "literal.hpp"

namespace sat {

struct Formula {
  int nvars = 0;
  std::vector<std::vector<Lit>> clauses;
};

// An error says what is wrong and, if it has one, the line.
bool parseDimacs(const std::string& path, Formula& formula, std::string& error);
bool parseDimacsText(std::string_view text, Formula& formula, std::string& error);

bool writeDimacs(const std::string& path, const Formula& formula,
                 const std::vector<std::string>& comments, std::string& error);

}  // namespace sat

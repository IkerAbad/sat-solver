#include "dimacs.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>

namespace sat {
namespace {

// Splits the text in tokens and skips the lines that start with a 'c'.
class Tokens {
public:
  explicit Tokens(std::string_view text) : text_(text) {}

  // An empty token means the end of the text.
  std::string_view next() {
    while (position_ < text_.size()) {
      const char c = text_[position_];
      if (c == '\n') {
        ++line_;
        line_start_ = true;
        ++position_;
      } else if (isBlank(c)) {
        ++position_;
      } else if (line_start_ && c == 'c') {
        position_ = std::min(text_.find('\n', position_), text_.size());
      } else {
        break;
      }
    }
    line_start_ = false;
    const size_t start = position_;
    while (position_ < text_.size() && text_[position_] != '\n' && !isBlank(text_[position_])) {
      ++position_;
    }
    return text_.substr(start, position_ - start);
  }

  // Line of the last token.
  std::string where() const { return "line " + std::to_string(line_) + ": "; }

private:
  static bool isBlank(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\v' || c == '\f';
  }

  std::string_view text_;
  size_t position_ = 0;
  size_t line_ = 1;
  bool line_start_ = true;
};

bool parseInteger(std::string_view token, long long& value) {
  if (token.size() > 1 && token[0] == '+' && token[1] != '-') {
    token.remove_prefix(1);
  }
  const char* const end = token.data() + token.size();
  const auto result = std::from_chars(token.data(), end, value);
  return result.ec == std::errc() && result.ptr == end;
}

}  // namespace

bool parseDimacs(const std::string& path, Formula& formula, std::string& error) {
  std::ifstream input(path, std::ios::binary);
  if (!input) {
    error = "cannot open file: " + path;
    return false;
  }
  std::ostringstream text;
  text << input.rdbuf();
  if (text.bad() || input.bad()) {
    error = "cannot read file: " + path;
    return false;
  }
  return parseDimacsText(text.view(), formula, error);
}

bool parseDimacsText(std::string_view text, Formula& formula, std::string& error) {
  Tokens tokens(text);
  if (tokens.next() != "p") {
    error = "missing DIMACS problem line";
    return false;
  }
  const std::string_view format = tokens.next();
  long long nvars = 0;
  long long nclauses = 0;
  if (format != "cnf" || !parseInteger(tokens.next(), nvars) ||
      !parseInteger(tokens.next(), nclauses)) {
    error = tokens.where() + "invalid DIMACS header";
    return false;
  }
  if (nvars < 0 || nvars > 100000000LL || nclauses < 0) {
    error = tokens.where() + "invalid DIMACS dimensions";
    return false;
  }

  formula.nvars = static_cast<int>(nvars);
  formula.clauses.clear();
  // The header can say any number, but a clause takes two bytes of the file.
  formula.clauses.reserve(
      static_cast<size_t>(std::min(nclauses, static_cast<long long>(text.size() / 2))));

  std::vector<Lit> current;
  while (true) {
    const std::string_view token = tokens.next();
    if (token.empty() || token == "%") {  // SATLIB files end with "%" and "0"
      break;
    }
    long long literal = 0;
    if (!parseInteger(token, literal)) {
      error = tokens.where() + "invalid integer token: " + std::string(token);
      return false;
    }
    if (literal == 0) {
      formula.clauses.push_back(current);
      current.clear();
      continue;
    }
    if (literal < -nvars || literal > nvars) {
      error = tokens.where() + "literal out of range: " + std::string(token);
      return false;
    }
    const auto variable = static_cast<int>(literal < 0 ? -literal : literal);
    current.push_back(mkLit(variable - 1, literal < 0));
  }

  if (!current.empty()) {
    error = "unterminated clause at end of file";
    return false;
  }
  if (static_cast<long long>(formula.clauses.size()) != nclauses) {
    error = "header declares " + std::to_string(nclauses) + " clauses but file has " +
            std::to_string(formula.clauses.size());
    return false;
  }
  return true;
}

bool writeDimacs(const std::string& path, const Formula& formula,
                 const std::vector<std::string>& comments, std::string& error) {
  std::ofstream output(path);
  if (!output) {
    error = "cannot open file for writing: " + path;
    return false;
  }

  for (const std::string& comment : comments) {
    output << "c " << comment << '\n';
  }
  output << "p cnf " << formula.nvars << ' ' << formula.clauses.size() << '\n';
  for (const auto& clause : formula.clauses) {
    for (Lit p : clause) {
      int variable = var(p) + 1;
      output << (sign(p) ? -variable : variable) << ' ';
    }
    output << "0\n";
  }
  if (!output) {
    error = "failed while writing: " + path;
    return false;
  }
  return true;
}

}  // namespace sat

#pragma once
#include <string>
#include <vector>

// A table of text. The first column is aligned left, and the others right.
class table {
public:
  explicit table(std::vector<std::string> header) : rows{std::move(header)} {}
  void add(std::vector<std::string> row) { rows.push_back(std::move(row)); }
  void print() const;
  void print_csv() const;

private:
  std::vector<std::vector<std::string>> rows;
};

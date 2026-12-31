#include "table.hpp"

#include <algorithm>
#include <iomanip>
#include <iostream>

void table::print() const {
  std::vector<std::size_t> widths(rows[0].size());
  for (auto &row : rows)
    for (std::size_t i = 0; i < row.size(); ++i)
      widths[i] = std::max(widths[i], row[i].size());

  for (auto &row : rows) {
    for (std::size_t i = 0; i < row.size(); ++i)
      std::cout << (i ? "  " : "") << (i ? std::right : std::left)
                << std::setw(int(widths[i])) << row[i];
    std::cout << "\n";
    if (&row == &rows[0]) {
      std::size_t total = 2 * (widths.size() - 1);
      for (auto w : widths)
        total += w;
      std::cout << std::string(total, '-') << "\n";
    }
  }
}

void table::print_csv() const {
  for (auto &row : rows)
    for (std::size_t i = 0; i < row.size(); ++i)
      std::cout << row[i] << (i + 1 < row.size() ? "," : "\n");
}

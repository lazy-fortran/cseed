// Needs the library of C++, templates of C++23, an exception and its handler
#include <algorithm>
#include <format>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

int main()
{
  std::map<std::string, std::vector<int>> numbers{{"small", {5, 3, 9, 1}}, {"empty", {}}};
  for (auto &[name, list] : numbers) {
    std::ranges::sort(list);
    try {
      if (list.empty()) throw std::runtime_error("no numbers");
      std::cout << std::format("GCC {}: {} {}..{}\n", __VERSION__, name, list.front(), list.back());
    } catch (const std::exception &error) {
      std::cout << std::format("{}: {}\n", name, error.what());
    }
  }
}

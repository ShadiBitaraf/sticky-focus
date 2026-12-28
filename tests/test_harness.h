#pragma once
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#define CHECK(condition) do { if (!(condition)) throw std::runtime_error( \
    std::string(__FILE__) + ":" + std::to_string(__LINE__) + " check failed: " #condition); } while (false)

using Test = std::pair<const char*, std::function<void()>>;
inline int runTests(const std::vector<Test>& tests) {
    int failures = 0;
    for (const auto& t : tests) {
        try { t.second(); std::cout << "PASS " << t.first << '\n'; }
        catch (const std::exception& e) { ++failures; std::cerr << "FAIL " << t.first << ": " << e.what() << '\n'; }
    }
    std::cout << tests.size()-static_cast<std::size_t>(failures) << " passed, " << failures << " failed\n";
    return failures ? 1 : 0;
}

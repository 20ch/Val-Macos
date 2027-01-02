// The program itself: where it is, and starting others.
#pragma once
#include <filesystem>
#include <string>
#include <vector>

namespace mac {
    std::filesystem::path self();
    const std::vector<std::string>& arguments();
    // Starts a program; log: where what it says goes. Below 0: it did not start
    int start(const std::filesystem::path& program, const std::vector<std::string>& arguments, const std::vector<std::string>& variables = {}, const std::filesystem::path& log = {});
    // Whether it ended, and how
    bool ended(int process, int& code);
    void end(int process);
}

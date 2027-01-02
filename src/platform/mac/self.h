// The program itself: where it is, where what it keeps goes, and starting others.
#pragma once
#include <filesystem>
#include <string>
#include <vector>

namespace mac {
    std::filesystem::path self();
    std::filesystem::path resources();  // what came inside the application
    // Where the files of VALORANT, what was read from them, the settings and the key are. The ones who had Val-Macos before it was an application
    // keep their folder: its name is in folder.txt, which mac/install.sh writes. VAL_HOME: another one, for the tests
    std::filesystem::path home();
    std::vector<std::string> readerSettings();  // variables of the extractor: the key, and that it ends with the game
    const std::vector<std::string>& arguments();
    // Starts a program; log: where what it says goes. Below 0: it did not start
    int start(const std::filesystem::path& program, const std::vector<std::string>& arguments, const std::vector<std::string>& variables = {}, const std::filesystem::path& log = {});
    // Whether it ended, and how
    bool ended(int process, int& code);
    void end(int process);
}

#include "platform/mac/self.h"
#include <crt_externs.h>
#include <fcntl.h>
#include <mach-o/dyld.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <climits>
#include <cstdlib>
#include <fstream>

std::filesystem::path mac::self() {
    char p[PATH_MAX];
    uint32_t n = sizeof p;
    std::error_code e;
    return _NSGetExecutablePath(p, &n) ? std::filesystem::path{} : std::filesystem::canonical(p, e);
}

std::filesystem::path mac::resources() { return self().parent_path().parent_path() / "Resources"; }

std::filesystem::path mac::home() {
    static const std::filesystem::path found = [] {
        std::error_code e;
        if (const char* said = std::getenv("VAL_HOME")) return std::filesystem::path(said);
        const char* user = std::getenv("HOME");
        const auto mine = std::filesystem::path(user ? user : "/tmp") / "Library/Application Support/Val-Macos";
        std::string line;
        if (std::ifstream f(mine / "folder.txt"); std::getline(f, line) && std::filesystem::is_directory(line, e)) return std::filesystem::path(line);
        // where the README said to put it, when nobody wrote it down
        if (const auto before = std::filesystem::path(user ? user : "") / "Games/Val-Macos"; !std::filesystem::exists(mine / "valorant", e) && std::filesystem::exists(before / "valorant/.manifest", e)) return before;
        return mine;
    }();
    return found;
}

std::vector<std::string> mac::readerSettings() {
    return {"VAL_ENV=" + (home() / ".env").string(), "VAL_PAKS=" + (home() / "valorant/ShooterGame/Content/Paks").string(), "VAL_PARENT=1"};
}

const std::vector<std::string>& mac::arguments() {
    static const std::vector<std::string> all(*_NSGetArgv(), *_NSGetArgv() + *_NSGetArgc());
    return all;
}

int mac::start(const std::filesystem::path& program, const std::vector<std::string>& arguments, const std::vector<std::string>& variables, const std::filesystem::path& log) {
    std::vector<std::string> words{program.string()};
    words.insert(words.end(), arguments.begin(), arguments.end());
    std::vector<char*> argv, envp;
    for (auto& w : words) argv.push_back(w.data());
    argv.push_back(nullptr);
    std::vector<std::string> all = variables;
    for (char** e = *_NSGetEnviron(); *e; e++) all.emplace_back(*e);
    for (auto& v : all) envp.push_back(v.data());
    envp.push_back(nullptr);
    posix_spawn_file_actions_t files;
    posix_spawn_file_actions_init(&files);
    if (!log.empty()) {
        posix_spawn_file_actions_addopen(&files, 1, log.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        posix_spawn_file_actions_adddup2(&files, 1, 2);
    }
    posix_spawnattr_t how;
    posix_spawnattr_init(&how);
    posix_spawnattr_setflags(&how, POSIX_SPAWN_CLOEXEC_DEFAULT);
    posix_spawn_file_actions_addinherit_np(&files, 1);
    posix_spawn_file_actions_addinherit_np(&files, 2);
    pid_t pid = -1;
    const bool good = posix_spawn(&pid, program.c_str(), &files, &how, argv.data(), envp.data()) == 0;
    posix_spawn_file_actions_destroy(&files);
    posix_spawnattr_destroy(&how);
    return good ? pid : -1;
}

bool mac::ended(int process, int& code) {
    int s = 0;
    const pid_t r = waitpid(process, &s, WNOHANG);
    if (!r) return false;
    code = r == process && WIFEXITED(s) ? WEXITSTATUS(s) : 1;
    return true;
}

void mac::end(int process) {
    kill(process, SIGTERM);
    int s;
    waitpid(process, &s, 0);
}

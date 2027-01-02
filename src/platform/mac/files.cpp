// What bytes.cpp and safe_file.cpp of the engine are on Windows.
#include "engine/core/bytes.h"
#include "engine/core/safe_file.h"
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <algorithm>
#include <atomic>
#include <thread>

bool readWhole(const std::filesystem::path& file, Bytes& to) {
    const int f = open(file.c_str(), O_RDONLY);
    struct stat s;
    if (f < 0 || fstat(f, &s) || !S_ISREG(s.st_mode)) {
        if (f >= 0) close(f);
        return false;
    }
    to.resize(size_t(s.st_size));
    constexpr size_t kPart = 8 << 20;
    const size_t parts = (to.size() + kPart - 1) / kPart;
    std::atomic<size_t> next = 0;
    std::atomic<bool> good = true;
    const auto work = [&] {
        for (size_t k; good && (k = next++) < parts;) {
            size_t from = k * kPart;
            const size_t until = std::min(from + kPart, to.size());
            while (from < until) {
                const ssize_t got = pread(f, to.data() + from, until - from, off_t(from));
                if (got <= 0) {
                    good = false;
                    return;
                }
                from += size_t(got);
            }
        }
    };
    std::vector<std::thread> others;
    for (size_t k = 1; k < std::min<size_t>(parts, 4); k++) others.emplace_back(work);
    work();
    for (auto& t : others) t.join();
    close(f);
    return good;
}

bool settleFile(const std::filesystem::path& fresh, const std::filesystem::path& file) {
    const int f = open(fresh.c_str(), O_WRONLY);
    if (f < 0) return false;
    const bool written = fsync(f) == 0;
    close(f);
    return written && rename(fresh.c_str(), file.c_str()) == 0;
}

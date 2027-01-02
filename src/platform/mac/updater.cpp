#include "update/install.h"
// Updates of the native version are still to come: nothing is offered.
#include "update/updater.h"
namespace update {
    struct Updater::State {};
    Updater::Updater(std::filesystem::path, const std::string&, Source) {}
    Updater::~Updater() = default;
    void Updater::check() {}
    void Updater::start() {}
    void Updater::cancel() {}
    Updater::View Updater::view() const { return {}; }
    std::string opened(const std::filesystem::path&) { return {}; }
}

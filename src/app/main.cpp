#include "app/app.h"

#ifdef __APPLE__
#include "platform/mac/launcher.h"
#include "platform/mac/new_version.h"
#include "platform/mac/self.h"

int main() {
    const HINSTANCE instance = nullptr;
    const auto& said = mac::arguments();
    if (said.size() < 2 || said[1] != "--test") {
        if (!mac::settle() || !mac::launcher(said.size() > 1 && said[1] == "--launcher")) return 0;
        mac::unpack();
    }
#else
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
#endif
    Options options = readOptions();
    Program program;
    while (true) {
        program.next.reset();
        // on the heap: the application is large for the stack
        const int result = std::make_unique<App>(options, program)->run(instance);
#ifdef __APPLE__
        if (!program.next) program.updater.reset(), mac::placeVersion(program.restarted);
#endif
        if (!program.next) return result;
        options.map = std::filesystem::path(options.map).replace_filename(program.next->map + L".map").wstring();
        options.drill = program.next->drill;
        options.test.clicks.clear();
    }
}

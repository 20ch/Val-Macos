#include "app/app.h"

#ifdef __APPLE__
int main() {
    const HINSTANCE instance = nullptr;
#else
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
#endif
    Options options = readOptions();
    Program program;
    while (true) {
        program.next.reset();
        // on the heap: the application is large for the stack
        const int result = std::make_unique<App>(options, program)->run(instance);
        if (!program.next) return result;
        options.map = std::filesystem::path(options.map).replace_filename(program.next->map + L".map").wstring();
        options.drill = program.next->drill;
        options.test.clicks.clear();
    }
}

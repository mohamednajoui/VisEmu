#include "frontend/app.hpp"
#include <iostream>
#include <cstring>

#if defined(_WIN32) && defined(WIN32)
#include <windows.h>
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
#else
int main(int argc, char* argv[]) {
#endif
    tremu::frontend::App app;

    if (!app.init("VisEmu — consola portátil clásica", 1280, 820)) {
        return 1;
    }

    // si es passa una ROM com a argument la carreguem directament en obrir
    #if defined(_WIN32) && defined(WIN32)
    if (__argc > 1 && __argv[1] != nullptr && strlen(__argv[1]) > 0) {
        app.load_rom(__argv[1]);
    }
#else
    if (argc > 1 && argv[1] != nullptr && strlen(argv[1]) > 0) {
        app.load_rom(argv[1]);
    }
#endif

    app.run();
    return 0;
}

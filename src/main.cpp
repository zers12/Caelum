#include "app/Application.h"
#include <Windows.h>
#include <shellapi.h>
#include <cstdlib>
#include <exception>
#include <string_view>

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    caelum::app::AppLaunchOptions options;

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv != nullptr) {
        for (int i = 1; i < argc; ++i) {
            const std::wstring_view arg(argv[i]);
            if (arg == L"--smoke-test") {
                options.smokeTest = true;
            } else if (arg == L"--bake-test") {
                options.smokeTest = true;
                options.bakeTest = true;
            } else if (arg == L"--sunset-demo") {
                options.sunsetDemo = true;
            } else if (arg == L"--single-cloud-demo") {
                options.singleCloudDemo = true;
            } else if (arg == L"--capture" && i + 1 < argc) {
                options.smokeTest = true;
                options.capturePngPath = argv[++i];
            } else if (arg == L"--frames" && i + 1 < argc) {
                const int parsedFrames = _wtoi(argv[++i]);
                if (parsedFrames > 0) {
                    options.smokeTestFrames = static_cast<uint32_t>(parsedFrames);
                }
            }
        }
        LocalFree(argv);
    }

    try {
        caelum::app::Application app;
        return app.Run(instance, options);
    } catch (const std::exception& e) {
        OutputDebugStringA(e.what());
        OutputDebugStringA("\n");
        if (!options.smokeTest && !options.bakeTest) {
            MessageBoxA(nullptr, e.what(), "Caelum Error", MB_ICONERROR | MB_OK);
        }
        return 1;
    }
}

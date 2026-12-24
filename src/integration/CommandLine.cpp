#include "CommandLine.h"

#include <windows.h>
#include <shellapi.h>

namespace mkt {

ParsedCommandLine ParseCommandLine() {
    ParsedCommandLine out;
    int argc = 0;
    LPWSTR* argv = ::CommandLineToArgvW(::GetCommandLineW(), &argc);
    if (!argv) return out;

    for (int i = 1; i < argc; ++i) {
        std::wstring a = argv[i];
        if (a == L"/register" || a == L"--register") {
            out.doRegister = true;
        } else if (a == L"/unregister" || a == L"--unregister") {
            out.doUnregister = true;
        } else if (a == L"/silent" || a == L"--silent") {
            out.silent = true;
        } else if (a == L"/service-mode" || a == L"--service-mode") {
            out.serviceMode = true;
        } else if (a == L"/system-launched" || a == L"--system-launched") {
            out.systemLaunched = true;
        } else if (!a.empty() && a[0] != L'/' && a[0] != L'-') {
            if (out.filePath.empty()) out.filePath = a;
        }
    }
    ::LocalFree(argv);
    return out;
}

}  // namespace mkt

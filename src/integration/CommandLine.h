// CommandLine.h - Parse argv UTF-16 (CommandLineToArgvW).
#pragma once

#include <string>
#include <vector>

namespace mkt {

struct ParsedCommandLine {
    // path file duoc truyen (chuoi rong neu khong co)
    std::wstring filePath;
    // co flag /register hoac /unregister
    bool doRegister = false;
    bool doUnregister = false;
    // /silent: thuc thi roi thoat
    bool silent = false;
    // --service-mode: chay nhu Windows service (do MoKhoaTep tu cai khi nang quyen SYSTEM)
    bool serviceMode = false;
    // --system-launched: instance nay duoc service spawn voi quyen SYSTEM
    bool systemLaunched = false;
};

ParsedCommandLine ParseCommandLine();

}  // namespace mkt

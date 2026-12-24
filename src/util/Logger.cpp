#include "Logger.h"
#include "StringConv.h"

#include <windows.h>
#include <shlobj.h>
#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <filesystem>
#include <vector>

namespace fs = std::filesystem;

namespace mkt {

namespace {
const char* LevelStr(LogLevel l) {
    switch (l) {
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info:  return "INFO ";
        case LogLevel::Warn:  return "WARN ";
        case LogLevel::Error: return "ERROR";
    }
    return "?    ";
}

std::string CurrentTime() {
    SYSTEMTIME st;
    ::GetLocalTime(&st);
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", st.wHour, st.wMinute, st.wSecond);
    return buf;
}

std::string CurrentDateTime() {
    SYSTEMTIME st;
    ::GetLocalTime(&st);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d", st.wYear, st.wMonth, st.wDay,
                  st.wHour, st.wMinute, st.wSecond);
    return buf;
}

std::wstring GetLocalAppDataDir() {
    PWSTR p = nullptr;
    if (SUCCEEDED(::SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p)) && p) {
        std::wstring ws(p);
        ::CoTaskMemFree(p);
        return ws;
    }
    return L"";
}

// True neu dang chay duoi NT AUTHORITY\SYSTEM.
// Can biet vi khi do %LOCALAPPDATA% tro toi
// C:\Windows\System32\config\systemprofile\AppData\Local - nguoi dung THUONG
// KHONG DOC DUOC (Access denied) -> log "bien mat", rat kho chan doan.
bool RunningAsSystem() {
    HANDLE token = nullptr;
    if (!::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    DWORD len = 0;
    ::GetTokenInformation(token, TokenUser, nullptr, 0, &len);
    if (len == 0) {
        ::CloseHandle(token);
        return false;
    }
    std::vector<BYTE> buf(len);
    bool isSystem = false;
    if (::GetTokenInformation(token, TokenUser, buf.data(), len, &len)) {
        auto* tu = reinterpret_cast<TOKEN_USER*>(buf.data());
        PSID sysSid = nullptr;
        SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
        if (::AllocateAndInitializeSid(&nt, 1, SECURITY_LOCAL_SYSTEM_RID,
                                       0, 0, 0, 0, 0, 0, 0, &sysSid)) {
            isSystem = ::EqualSid(tu->User.Sid, sysSid) != FALSE;
            ::FreeSid(sysSid);
        }
    }
    ::CloseHandle(token);
    return isSystem;
}
}  // namespace

Logger& Logger::Instance() {
    static Logger inst;
    return inst;
}

void Logger::Init() {
    std::lock_guard<std::mutex> lk(mu_);
    if (initialized_) return;
    initialized_ = true;

    std::wstring base = GetLocalAppDataDir();
    if (base.empty()) base = L".";
    fs::path dir = fs::path(base) / L"MoKhoaTep";
    std::error_code ec;
    fs::create_directories(dir, ec);

    // Khi chay duoi SYSTEM, ghi vao tep RIENG trong C:\ProgramData de nguoi dung
    // van doc duoc. Neu de mac dinh, log se nam trong profile SYSTEM va bi chan
    // truy cap -> khong the chan doan khi co su co.
    fs::path file = dir / L"log.txt";
    if (RunningAsSystem()) {
        PWSTR pd = nullptr;
        if (SUCCEEDED(::SHGetKnownFolderPath(FOLDERID_ProgramData, 0, nullptr, &pd)) && pd) {
            fs::path sysDir = fs::path(std::wstring(pd)) / L"MoKhoaTep";
            ::CoTaskMemFree(pd);
            fs::create_directories(sysDir, ec);
            if (!ec) file = sysDir / L"log-system.txt";
        }
    }
    logPath_ = ToUtf8(file.wstring());

    // Mo file append, ghi header
    std::ofstream ofs(file, std::ios::app | std::ios::binary);
    if (ofs) {
        std::string header = "\n========== MoKhoaTep khoi dong " + CurrentDateTime() + " ==========\n";
        ofs.write(header.data(), static_cast<std::streamsize>(header.size()));
    }
}

void Logger::Log(LogLevel level, std::string msg) {
    LogEntry e{level, CurrentTime(), std::move(msg)};

    // Buffer trong bo nho cho UI
    {
        std::lock_guard<std::mutex> lk(mu_);
        entries_.push_back(e);
        while (entries_.size() > kMaxEntries) entries_.pop_front();
    }

    // Ghi file
    if (!logPath_.empty()) {
        std::ofstream ofs(ToUtf16(logPath_), std::ios::app | std::ios::binary);
        if (ofs) {
            std::string line = "[" + CurrentDateTime() + "] [" + LevelStr(level) + "] " +
                               e.message + "\n";
            ofs.write(line.data(), static_cast<std::streamsize>(line.size()));
        }
    }

    // Debug output (chi khi co debugger)
    if (::IsDebuggerPresent()) {
        std::wstring wline = ToUtf16("[" + std::string(LevelStr(level)) + "] " + e.message + "\n");
        ::OutputDebugStringW(wline.c_str());
    }
}

std::vector<LogEntry> Logger::Snapshot() {
    std::lock_guard<std::mutex> lk(mu_);
    return std::vector<LogEntry>(entries_.begin(), entries_.end());
}

void Logger::Clear() {
    std::lock_guard<std::mutex> lk(mu_);
    entries_.clear();
}

std::string Fmt(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    va_list ap2;
    va_copy(ap2, ap);
    int len = std::vsnprintf(nullptr, 0, fmt, ap);
    va_end(ap);
    if (len <= 0) {
        va_end(ap2);
        return {};
    }
    std::string out(static_cast<size_t>(len), '\0');
    std::vsnprintf(out.data(), out.size() + 1, fmt, ap2);
    va_end(ap2);
    return out;
}

}  // namespace mkt

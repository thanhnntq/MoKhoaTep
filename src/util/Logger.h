// Logger.h - Logger don gian, thread-safe, ghi ra file %LOCALAPPDATA%\MoKhoaTep\log.txt
//            va publish ra 1 buffer trong-bo-nho de LogPanel hien thi.
#pragma once

#include <string>
#include <vector>
#include <mutex>
#include <deque>

namespace mkt {

enum class LogLevel { Debug, Info, Warn, Error };

struct LogEntry {
    LogLevel level;
    std::string time;     // "HH:MM:SS"
    std::string message;  // UTF-8
};

class Logger {
public:
    static Logger& Instance();

    // path file log (UTF-8). Goi 1 lan luc khoi tao.
    void Init();

    void Log(LogLevel level, std::string msg);

    // tien ich
    void Debug(std::string m) { Log(LogLevel::Debug, std::move(m)); }
    void Info(std::string m) { Log(LogLevel::Info, std::move(m)); }
    void Warn(std::string m) { Log(LogLevel::Warn, std::move(m)); }
    void Error(std::string m) { Log(LogLevel::Error, std::move(m)); }

    // lay snapshot cac entry hien tai (cho UI)
    std::vector<LogEntry> Snapshot();
    void Clear();

    // duong dan file log (UTF-8)
    std::string LogFilePath() const { return logPath_; }

private:
    Logger() = default;
    std::mutex mu_;
    std::deque<LogEntry> entries_;
    std::string logPath_;
    bool initialized_ = false;
    static constexpr size_t kMaxEntries = 2000;
};

// Tien ich format printf-style
std::string Fmt(const char* fmt, ...);

}  // namespace mkt

// Macros tien dung
#define MKT_LOG_DEBUG(msg) ::mkt::Logger::Instance().Debug(msg)
#define MKT_LOG_INFO(msg)  ::mkt::Logger::Instance().Info(msg)
#define MKT_LOG_WARN(msg)  ::mkt::Logger::Instance().Warn(msg)
#define MKT_LOG_ERROR(msg) ::mkt::Logger::Instance().Error(msg)

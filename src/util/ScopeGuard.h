// ScopeGuard.h - RAII helpers don gian cho Win32 HANDLE va lambda cleanup
#pragma once

#include <utility>
#include <windows.h>

namespace mkt {

// Goi callable khi ra khoi scope. Dung MKT_SCOPE_GUARD(...).
template <typename Fn> class ScopeGuard {
public:
    explicit ScopeGuard(Fn fn) : fn_(std::move(fn)), active_(true) {}
    ~ScopeGuard() {
        if (active_) fn_();
    }
    void dismiss() { active_ = false; }

    ScopeGuard(const ScopeGuard&) = delete;
    ScopeGuard& operator=(const ScopeGuard&) = delete;
    ScopeGuard(ScopeGuard&& other) noexcept : fn_(std::move(other.fn_)), active_(other.active_) {
        other.active_ = false;
    }

private:
    Fn fn_;
    bool active_;
};

template <typename Fn> ScopeGuard<Fn> MakeScopeGuard(Fn fn) {
    return ScopeGuard<Fn>(std::move(fn));
}

#define MKT_CONCAT_INNER(a, b) a##b
#define MKT_CONCAT(a, b) MKT_CONCAT_INNER(a, b)
#define MKT_SCOPE_GUARD(fn) auto MKT_CONCAT(_mkt_sg_, __LINE__) = ::mkt::MakeScopeGuard([&]() fn)

// RAII HANDLE wrapper
class UniqueHandle {
public:
    UniqueHandle() = default;
    explicit UniqueHandle(HANDLE h) : h_(h) {}
    ~UniqueHandle() { reset(); }

    UniqueHandle(const UniqueHandle&) = delete;
    UniqueHandle& operator=(const UniqueHandle&) = delete;

    UniqueHandle(UniqueHandle&& o) noexcept : h_(o.h_) { o.h_ = nullptr; }
    UniqueHandle& operator=(UniqueHandle&& o) noexcept {
        if (this != &o) {
            reset();
            h_ = o.h_;
            o.h_ = nullptr;
        }
        return *this;
    }

    HANDLE get() const { return h_; }
    HANDLE release() {
        HANDLE t = h_;
        h_ = nullptr;
        return t;
    }
    void reset(HANDLE h = nullptr) {
        if (h_ && h_ != INVALID_HANDLE_VALUE) ::CloseHandle(h_);
        h_ = h;
    }
    bool valid() const { return h_ && h_ != INVALID_HANDLE_VALUE; }
    explicit operator bool() const { return valid(); }

private:
    HANDLE h_ = nullptr;
};

}  // namespace mkt

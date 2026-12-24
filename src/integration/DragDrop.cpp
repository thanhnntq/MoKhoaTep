#include "DragDrop.h"
#include "util/Logger.h"
#include "util/StringConv.h"

#include <windows.h>
#include <shellapi.h>
#include <ole2.h>
#include <oleidl.h>
#include <shlobj.h>

#include <functional>
#include <vector>

namespace mkt {

namespace {

DragDropState g_state;
DropHandler   g_handler;   // dung chung cho ca 2 co che

// Kiem tra tien trinh hien tai co chay elevated (integrity High tro len) khong.
bool IsProcessElevated() {
    HANDLE token = nullptr;
    if (!::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    TOKEN_ELEVATION el{};
    DWORD sz = sizeof(el);
    BOOL ok = ::GetTokenInformation(token, TokenElevation, &el, sizeof(el), &sz);
    ::CloseHandle(token);
    return ok && el.TokenIsElevated != 0;
}

// Kiem tra data object co chua CF_HDROP (tep/thu muc) khong.
bool HasFiles(IDataObject* pDataObj) {
    if (!pDataObj) return false;
    FORMATETC fe{CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
    return pDataObj->QueryGetData(&fe) == S_OK;
}

// Trich toan bo duong dan tu 1 HDROP.
std::vector<std::wstring> PathsFromHDrop(HDROP hDrop) {
    std::vector<std::wstring> out;
    if (!hDrop) return out;
    UINT n = ::DragQueryFileW(hDrop, 0xFFFFFFFF, nullptr, 0);
    out.reserve(n);
    for (UINT i = 0; i < n; ++i) {
        // Lay do dai truoc de ho tro duong dan dai (> MAX_PATH).
        UINT len = ::DragQueryFileW(hDrop, i, nullptr, 0);
        if (len == 0) continue;
        std::wstring buf(len + 1, L'\0');
        UINT got = ::DragQueryFileW(hDrop, i, buf.data(), len + 1);
        if (got > 0) {
            buf.resize(got);
            out.push_back(std::move(buf));
        }
    }
    return out;
}

// Trich duong dan tu IDataObject (co che OLE).
std::vector<std::wstring> ExtractPaths(IDataObject* pDataObj) {
    std::vector<std::wstring> out;
    if (!pDataObj) return out;
    FORMATETC fe{CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
    STGMEDIUM sm{};
    if (pDataObj->GetData(&fe, &sm) != S_OK) return out;
    if (auto hDrop = static_cast<HDROP>(::GlobalLock(sm.hGlobal))) {
        out = PathsFromHDrop(hDrop);
        ::GlobalUnlock(sm.hGlobal);
    }
    ::ReleaseStgMedium(&sm);
    return out;
}

void ResetState() {
    g_state.dragging = false;
    g_state.acceptable = false;
    g_state.itemCount = 0;
}

// ---- Co che 1: OLE drag-drop (chi dung khi KHONG elevated) ----------------------------------
class DropTarget : public IDropTarget {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_IDropTarget) {
            *ppv = static_cast<IDropTarget*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref_; }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG c = --ref_;
        if (c == 0) delete this;
        return c;
    }

    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* pDataObj, DWORD, POINTL,
                                        DWORD* pdwEffect) override {
        accept_ = HasFiles(pDataObj);
        g_state.dragging = true;
        g_state.acceptable = accept_;
        g_state.itemCount = 0;
        if (accept_) {
            FORMATETC fe{CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
            STGMEDIUM sm{};
            if (pDataObj->GetData(&fe, &sm) == S_OK) {
                if (auto hDrop = static_cast<HDROP>(::GlobalLock(sm.hGlobal))) {
                    g_state.itemCount =
                        static_cast<int>(::DragQueryFileW(hDrop, 0xFFFFFFFF, nullptr, 0));
                    ::GlobalUnlock(sm.hGlobal);
                }
                ::ReleaseStgMedium(&sm);
            }
        }
        *pdwEffect = accept_ ? DROPEFFECT_COPY : DROPEFFECT_NONE;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE DragOver(DWORD, POINTL, DWORD* pdwEffect) override {
        *pdwEffect = accept_ ? DROPEFFECT_COPY : DROPEFFECT_NONE;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE DragLeave() override {
        ResetState();
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE Drop(IDataObject* pDataObj, DWORD, POINTL,
                                   DWORD* pdwEffect) override {
        ResetState();
        *pdwEffect = DROPEFFECT_NONE;
        if (!pDataObj || !g_handler) return S_OK;

        auto paths = ExtractPaths(pDataObj);
        if (paths.empty()) return S_OK;

        *pdwEffect = DROPEFFECT_COPY;
        MKT_LOG_INFO(Fmt("Kéo thả (OLE): nhận %zu mục.", paths.size()));
        g_handler(paths);
        return S_OK;
    }

private:
    LONG ref_ = 1;
    bool accept_ = false;
};

DropTarget* g_oleTarget = nullptr;
bool g_useShellDrop = false;   // true = dung WM_DROPFILES

}  // namespace

const DragDropState& GetDragDropState() { return g_state; }

bool HandleDropFilesMessage(void* hDropRaw) {
    auto hDrop = static_cast<HDROP>(hDropRaw);
    if (!hDrop) return false;

    auto paths = PathsFromHDrop(hDrop);
    ::DragFinish(hDrop);
    ResetState();

    if (paths.empty()) return true;
    MKT_LOG_INFO(Fmt("Kéo thả (Shell): nhận %zu mục.", paths.size()));
    if (g_handler) g_handler(paths);
    return true;
}

void EnableDragDropForHwnd(HWND hwnd, DropHandler cb) {
    g_handler = std::move(cb);

    // ===== BUOC 1: bo chan UIPI =====
    // Bat buoc khi chay elevated: Explorer (integrity Medium) can gui duoc message
    // sang cua so cua ta (integrity High).
    //   WM_DROPFILES(0x0233)      - thong bao co tep duoc tha
    //   WM_COPYDATA(0x004A)       - truyen du lieu giua tien trinh
    //   WM_COPYGLOBALDATA(0x0049) - mang khoi HGLOBAL cua CF_HDROP (khong co ten trong SDK)
    {
        constexpr UINT WM_COPYGLOBALDATA = 0x0049;
        const UINT msgs[] = {WM_DROPFILES, WM_COPYDATA, WM_COPYGLOBALDATA};
        int ok = 0;
        for (UINT m : msgs) {
            if (::ChangeWindowMessageFilterEx(hwnd, m, MSGFLT_ALLOW, nullptr)) ++ok;
        }
        if (ok == 3) {
            MKT_LOG_DEBUG("UIPI: đã cho phép WM_DROPFILES/WM_COPYDATA/WM_COPYGLOBALDATA.");
        } else {
            MKT_LOG_WARN(Fmt("UIPI: chỉ bỏ chặn được %d/3 message.", ok));
        }
    }

    // ===== BUOC 2: chon co che phu hop =====
    const bool elevated = IsProcessElevated();

    if (elevated) {
        // OLE drag-drop dung COM marshalling -> UIPI chan Explorer goi vao COM object
        // cua tien trinh elevated. RegisterDragDrop van tra ve S_OK nhung KHONG BAO GIO
        // nhan duoc drop. Phai dung co che shell (WM_DROPFILES).
        g_useShellDrop = true;
        ::DragAcceptFiles(hwnd, TRUE);
        MKT_LOG_INFO("Kéo thả sẵn sàng (chế độ Shell/WM_DROPFILES — phù hợp quyền Administrator).");
        return;
    }

    // Khong elevated -> dung OLE de co hieu ung hover day du.
    HRESULT hr = ::OleInitialize(nullptr);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE && hr != S_FALSE) {
        MKT_LOG_WARN("OleInitialize thất bại.");
    }
    if (g_oleTarget) {
        ::RevokeDragDrop(hwnd);
        g_oleTarget->Release();
        g_oleTarget = nullptr;
    }
    g_oleTarget = new DropTarget();
    HRESULT rd = ::RegisterDragDrop(hwnd, g_oleTarget);
    if (rd != S_OK) {
        // Du phong: neu OLE that bai thi quay ve co che shell.
        MKT_LOG_WARN(Fmt("RegisterDragDrop thất bại (hr=0x%08X), chuyển sang WM_DROPFILES.",
                         static_cast<unsigned>(rd)));
        g_oleTarget->Release();
        g_oleTarget = nullptr;
        g_useShellDrop = true;
        ::DragAcceptFiles(hwnd, TRUE);
    } else {
        MKT_LOG_INFO("Kéo thả sẵn sàng (chế độ OLE — có hiệu ứng hover).");
    }
}

void DisableDragDropForHwnd(HWND hwnd) {
    if (g_useShellDrop) {
        ::DragAcceptFiles(hwnd, FALSE);
        g_useShellDrop = false;
    }
    if (g_oleTarget) {
        ::RevokeDragDrop(hwnd);
        g_oleTarget->Release();
        g_oleTarget = nullptr;
        ::OleUninitialize();
    }
    g_handler = nullptr;
}

}  // namespace mkt

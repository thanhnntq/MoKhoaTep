#include "MainWindow.h"
#include "ConfirmDialog.h"
#include "TitleBarRegion.h"
#include "UiKit.h"
#include "app/Localization.h"
#include "core/LockScanner.h"
#include "core/HandleCloser.h"
#include "core/FileOperations.h"
#include "core/ProcessUtil.h"
#include "core/PathUtil.h"
#include "integration/DragDrop.h"
#include "integration/ShellContextMenu.h"
#include "integration/SystemElevate.h"
#include "util/Logger.h"
#include "util/StringConv.h"

#include <imgui.h>
#include <windows.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <functional>
#include <thread>
#include <vector>
#include <cstdio>

namespace mkt {

MainWindow::MainWindow() = default;

MainWindow::~MainWindow() {
    // Cho cac thread async chay xong neu can - de don gian, neu busy_ true thi cho ngan
    for (int i = 0; i < 100 && busy_.load(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

void MainWindow::SetTargetFile(std::wstring path) {
    std::lock_guard<std::mutex> lk(mu_);
    targetFile_ = AbsolutePath(path);
    locks_.clear();
    sameNameHints_.clear();
    lockState_ = LockState::Unknown;
    MKT_LOG_INFO(std::string("Đã chọn: ") + ToUtf8(targetFile_));
}

void MainWindow::RequestScan() {
    needRescan_ = true;
}

void MainWindow::SetDroppedFiles(const std::vector<std::wstring>& paths) {
    if (paths.empty()) return;

    // Muc dau tien -> chon va quet ngay. Cac muc con lai -> hang doi.
    SetTargetFile(paths.front());
    {
        std::lock_guard<std::mutex> lk(mu_);
        dropQueue_.clear();
        if (paths.size() > 1) {
            dropQueue_.assign(paths.begin() + 1, paths.end());
            MKT_LOG_INFO(Fmt("Đã thả %zu mục. Quét mục đầu, %zu mục còn lại trong hàng đợi.",
                             paths.size(), dropQueue_.size()));
        }
    }
    RequestScan();
}

void MainWindow::RunAsync(std::function<void()> fn) {
    // Khong block neu busy_; cho phep action chay song song voi scan.
    // busy_ chi dung de hien thi "dang chay" tren UI.
    busy_ = true;
    std::thread([this, fn = std::move(fn)]() {
        try {
            fn();
        } catch (const std::exception& e) {
            MKT_LOG_ERROR(std::string("Exception: ") + e.what());
        } catch (...) {
            MKT_LOG_ERROR("Lỗi không xác định.");
        }
        busy_ = false;
    }).detach();
}

void MainWindow::OpenFileDialog(bool pickFolder) {
    IFileOpenDialog* pDlg = nullptr;
    HRESULT hr = ::CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                    IID_PPV_ARGS(&pDlg));
    if (FAILED(hr) || !pDlg) {
        MKT_LOG_ERROR("CoCreateInstance(FileOpenDialog) that bai.");
        return;
    }
    DWORD opts = 0;
    pDlg->GetOptions(&opts);
    if (pickFolder) opts |= FOS_PICKFOLDERS;
    opts |= FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST;
    pDlg->SetOptions(opts);

    hr = pDlg->Show(nullptr);
    if (SUCCEEDED(hr)) {
        IShellItem* item = nullptr;
        if (SUCCEEDED(pDlg->GetResult(&item)) && item) {
            PWSTR psz = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &psz)) && psz) {
                SetTargetFile(psz);
                ::CoTaskMemFree(psz);
                RequestScan();
            }
            item->Release();
        }
    }
    pDlg->Release();
}

void MainWindow::DrawMenuBar() {
    // Theo doi vi tri menu bar de chia se voi WndProc cho drag
    float menuBarStartX = 0.0f, menuBarEndX = 0.0f;
    float menuBarHeight = 0.0f;
    if (ImGui::BeginMenuBar()) {
        menuBarStartX = ImGui::GetCursorScreenPos().x - ImGui::GetWindowPos().x;
        if (ImGui::BeginMenu(L::kMenuFile)) {
            if (ImGui::MenuItem(L::kBtnSelectFile)) {
                OpenFileDialog(false);
            }
            if (ImGui::MenuItem(L::kBtnSelectFolder)) {
                OpenFileDialog(true);
            }
            ImGui::Separator();
            if (ImGui::MenuItem(L::kMenuExit)) {
                ::PostQuitMessage(0);
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu(L::kMenuSettings)) {
            bool reg = IsShellMenuRegistered();
            if (!reg) {
                if (ImGui::MenuItem(L::kMenuRegShell)) {
                    if (RegisterShellMenu()) {
                        ShowInfoMessage("Thông báo", "Đã đăng ký menu chuột phải. Mở File Explorer và bấm chuột phải vào một tệp để thấy.");
                    } else {
                        ShowInfoMessage("Lỗi", "Đăng ký menu chuột phải thất bại. Xem nhật ký để biết chi tiết.");
                    }
                }
            } else {
                if (ImGui::MenuItem(L::kMenuUnregShell)) {
                    if (UnregisterShellMenu()) {
                        ShowInfoMessage("Thông báo", "Đã gỡ menu chuột phải.");
                    }
                }
            }
            if (ImGui::MenuItem(L::kMenuOpenLog)) {
                std::wstring logPath = ToUtf16(Logger::Instance().LogFilePath());
                if (!logPath.empty()) {
                    ::ShellExecuteW(nullptr, L"open", L"notepad.exe", logPath.c_str(), nullptr,
                                    SW_SHOWNORMAL);
                }
            }
            ImGui::Separator();
            // SYSTEM elevation
            if (IsRunningAsLocalSystem()) {
                ImGui::MenuItem(L::kRunningAsSystem, nullptr, false, /*enabled=*/false);
            } else {
                if (ImGui::MenuItem(L::kMenuElevateSystem)) {
                    OpenConfirmDialog(
                        std::string(L::kDlgSystemTitle),
                        std::string(L::kDlgSystemBody),
                        [this]() {
                            RunAsync([this]() {
                                if (RelaunchAsSystem()) {
                                    // Tien trinh SYSTEM da chay va con song -> thoat ban nay.
                                    std::this_thread::sleep_for(std::chrono::milliseconds(600));
                                    ::PostQuitMessage(0);
                                } else {
                                    ShowInfoMessage(std::string(L::kDlgSystemFailTitle),
                                                    std::string(L::kDlgSystemFailBody));
                                }
                            });
                        });
                }
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu(L::kMenuHelp)) {
            if (ImGui::MenuItem(L::kMenuAbout)) {
                showAbout_ = true;
            }
            ImGui::EndMenu();
        }

        // Sau menu cuoi -> luu vi tri menu kết thúc (de WndProc biet phan nao la drag)
        menuBarEndX = ImGui::GetCursorScreenPos().x - ImGui::GetWindowPos().x;
        menuBarHeight = ImGui::GetFrameHeight();

        // ---- Nut Minimize / Maximize / Close ben phai ----
        // Render bang Selectable rong, ve thu cong de co the kiem soat hover/click.
        // Dat nut sat le phai.
        const float availW = ImGui::GetContentRegionAvail().x;
        const float btnW = menuBarHeight * 1.5f;  // moi nut rong 1.5x chieu cao
        const float totalBtnW = btnW * 3.0f;
        if (availW > totalBtnW) {
            ImGui::Dummy(ImVec2(availW - totalBtnW, 0));
        }

        // Helper render 1 nut title-bar
        auto titleBtn = [&](const char* id, const char* glyph, ImVec4 hoverColor) -> bool {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hoverColor);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, hoverColor);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 0));
            bool clicked = ImGui::Button(glyph, ImVec2(btnW, menuBarHeight));
            // Hien thi tooltip
            (void)id;
            ImGui::PopStyleVar(2);
            ImGui::PopStyleColor(3);
            return clicked;
        };

        HWND hwnd = ::GetActiveWindow();
        if (!hwnd) hwnd = ::FindWindowW(L"MoKhoaTepWindowClass", nullptr);

        if (titleBtn("##min", "_", ImVec4(0.30f, 0.30f, 0.32f, 1.0f))) {
            if (hwnd) ::ShowWindow(hwnd, SW_MINIMIZE);
        }
        ImGui::SameLine(0, 0);
        bool maximized = hwnd ? (::IsZoomed(hwnd) != 0) : false;
        if (titleBtn("##max", maximized ? "=" : "[]", ImVec4(0.30f, 0.30f, 0.32f, 1.0f))) {
            if (hwnd) ::ShowWindow(hwnd, maximized ? SW_RESTORE : SW_MAXIMIZE);
        }
        ImGui::SameLine(0, 0);
        if (titleBtn("##close", "X", ImVec4(0.80f, 0.15f, 0.15f, 1.0f))) {
            ::PostQuitMessage(0);
        }

        // Cap nhat vung drag cho WndProc:
        // - dragLeft = ngay sau menu cuoi (toa do window-local)
        // - dragRight = vi tri bat dau nut min (window right - 3 * btnW)
        auto& tb = GetTitleBarRegion();
        tb.titleBarHeight = static_cast<int>(menuBarHeight + 0.5f);
        tb.dragLeft = static_cast<int>(menuBarEndX);
        tb.dragRight = static_cast<int>(ImGui::GetWindowSize().x - totalBtnW);

        ImGui::EndMenuBar();
    }
}



// Chinh chieu cao cua so cho VUA KHIT noi dung.
// Thieu -> gian ra (tranh bi cat). Thua -> thu lai (tranh khoang trong lon).
// Chi dong den chieu CAO, giu nguyen chieu rong va vi tri trai.
void MainWindow::FitWindowToContent(float desiredContentH) {
    if (desiredContentH <= 0.0f) return;

    // Nguoi dung da tu keo doi kich thuoc -> ton trong, khong tu dong chinh nua.
    if (userResized_) return;

    HWND hwnd = static_cast<HWND>(::GetActiveWindow());
    if (!hwnd) hwnd = ::FindWindowW(L"MoKhoaTepWindowClass", nullptr);
    if (!hwnd) return;

    // Dang phong to / thu nho thi khong dung den.
    if (::IsZoomed(hwnd) || ::IsIconic(hwnd)) return;

    RECT wr{}, cr{};
    if (!::GetWindowRect(hwnd, &wr)) return;
    if (!::GetClientRect(hwnd, &cr)) return;

    const int curWinH    = wr.bottom - wr.top;
    const int curClientH = cr.bottom - cr.top;
    if (curClientH <= 0) return;

    // Phan vien/khung nam ngoai vung client (borderless nen thuong = 0).
    const int chrome = curWinH - curClientH;
    int wantWinH = static_cast<int>(desiredContentH + 0.5f) + chrome;

    // Khong nho hon gioi han toi thieu cua chinh cua so.
    MINMAXINFO mmi{};
    mmi.ptMinTrackSize.x = 0;
    mmi.ptMinTrackSize.y = 0;
    ::SendMessageW(hwnd, WM_GETMINMAXINFO, 0, reinterpret_cast<LPARAM>(&mmi));
    if (mmi.ptMinTrackSize.y > 0 && wantWinH < mmi.ptMinTrackSize.y) {
        wantWinH = mmi.ptMinTrackSize.y;
    }

    // Khong vuot qua vung lam viec cua man hinh dang chua cua so.
    HMONITOR mon = ::MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    const bool haveMon = ::GetMonitorInfoW(mon, &mi) != FALSE;
    if (haveMon) {
        const int workH = mi.rcWork.bottom - mi.rcWork.top;
        if (wantWinH > workH) wantWinH = workH;
    }

    // Vung chet: chenh nho thi bo qua, tranh cua so rung lien tuc giua cac frame.
    // Phai theo DPI: tren man 200% moi dong cao gap doi nen nguong 8px la qua chat.
    const int dead = static_cast<int>(ui::Scaled(8.0f) + 0.5f);
    if (wantWinH > curWinH - dead && wantWinH < curWinH + dead) return;

    int newTop = wr.top;
    if (haveMon && newTop + wantWinH > mi.rcWork.bottom) {
        newTop = mi.rcWork.bottom - wantWinH;
        if (newTop < mi.rcWork.top) newTop = mi.rcWork.top;
    }

    ::SetWindowPos(hwnd, nullptr, wr.left, newTop, wr.right - wr.left, wantWinH,
                   SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}

// ---- Do chieu cao cac phan CO DINH -----------------------------------------------------------
// QUAN TRONG: cac ham nay phai khop CHINH XAC voi cach ve tuong ung ben duoi.
// Neu doi cach ve, phai sua ham do tuong ung, neu khong bo cuc se lech.

float MainWindow::MeasureSelectedFileHeight() const {
    {
        std::lock_guard<std::mutex> lk(const_cast<std::mutex&>(mu_));
        if (targetFile_.empty()) return 0.0f;
    }
    // Khop voi DrawSelectedFile(): 2 dong chu + 1 hang nut + le tren/duoi cua the.
    const ImGuiStyle& s = ImGui::GetStyle();
    float lineH = ImGui::GetTextLineHeightWithSpacing();
    float cardH = lineH * 2 + ImGui::GetFrameHeight() + s.ItemSpacing.y * 2 + ui::Scaled(24.0f);
    return cardH + s.ItemSpacing.y;
}

float MainWindow::MeasureDropQueueHeight() const {
    size_t n = 0;
    {
        std::lock_guard<std::mutex> lk(const_cast<std::mutex&>(mu_));
        n = dropQueue_.size();
    }
    if (n == 0) return 0.0f;
    // Khop voi DrawDropQueue(): VSpace(2) + tieu de (1 hang frame) + the toi da 4 dong.
    const ImGuiStyle& s = ImGui::GetStyle();
    float rowH = ImGui::GetTextLineHeightWithSpacing();
    float listH = rowH * (n < 4 ? static_cast<float>(n) : 4.0f) + ui::Scaled(16.0f);
    return ui::VSpaceHeight(2.0f) + ImGui::GetFrameHeight() + s.ItemSpacing.y + listH +
           s.ItemSpacing.y;
}

float MainWindow::MeasureActionBarHeight() const {
    {
        std::lock_guard<std::mutex> lk(const_cast<std::mutex&>(mu_));
        if (targetFile_.empty()) return 0.0f;
    }
    // Khop voi DrawActionBar(): tieu de muc + cac hang nut (flow layout tu xuong dong).
    const ImGuiStyle& s = ImGui::GetStyle();
    const char* labels[] = {
        L::kBtnUnlock, L::kBtnDelete, L::kBtnDeleteShred, L::kBtnRename,
        L::kBtnMove, L::kBtnCopy, L::kBtnDelayDel,
    };

    // Mo phong dung thuat toan xuong dong cua DrawActionBar().
    const float availW = ImGui::GetContentRegionAvail().x;
    int rows = 1;
    float lineX = 0.0f;
    for (const char* lab : labels) {
        float btnW = ImGui::CalcTextSize(lab).x + s.FramePadding.x * 2.0f;
        float needW = (lineX > 0.0f ? s.ItemSpacing.x : 0.0f) + btnW;
        if (lineX > 0.0f && lineX + needW > availW) {
            ++rows;
            lineX = btnW;
        } else {
            lineX += needW;
        }
    }

    // VSpace(2) + tieu de muc + cac hang nut.
    float headerH = ui::VSpaceHeight(2.0f) + ui::SectionHeaderHeight();
    float btnsH = rows * ImGui::GetFrameHeight() + (rows - 1) * s.ItemSpacing.y;
    return headerH + btnsH + s.ItemSpacing.y;
}

// Chieu cao TOI THIEU cua vung chinh de khong cat mat noi dung:
//   - Chua chon tep -> vung keo tha (icon + 2 dong chu + hang nut + le).
//   - Da chon tep   -> tieu de muc + header bang + it nhat vai dong.
float MainWindow::MeasureMainAreaMinHeight() const {
    {
        std::lock_guard<std::mutex> lk(const_cast<std::mutex&>(mu_));
        if (targetFile_.empty()) {
            // Luon do theo truong hop CO nut chon tep. Khi dang keo tep nut bi an,
            // nhung neu do theo truong hop do thi cua so co lai roi phinh ra ngay khi
            // tha -> nhay hinh. Cong le tren/duoi de chu khong dinh sat vien net dut.
            return DropZoneBlockHeight(true) + ui::Scaled(24.0f) * 2.0f;
        }
    }

    const ImGuiStyle& s = ImGui::GetStyle();
    // Khop voi DrawProcessTable(): tieu de muc + header bang + cac dong noi dung.
    float rowH = ImGui::GetFrameHeight() + ui::Scaled(6.0f);
    size_t rows = 0;
    {
        std::lock_guard<std::mutex> lk(const_cast<std::mutex&>(mu_));
        rows = locks_.size();
        if (rows == 0) rows = sameNameHints_.empty() ? 1 : 3;  // dong thong bao / goi y
    }
    if (rows > 6) rows = 6;  // hon 6 dong thi cuon ben trong bang
    return ui::SectionHeaderHeight() + rowH * (static_cast<float>(rows) + 1.0f) +
           s.ItemSpacing.y * 2.0f;
}

// Khai bao truoc: dinh nghia o duoi (gan DrawStatusBar).
static float StatusBarHeight();

// Kich thuoc bieu tuong tep trong vung keo tha (tinh theo 96 DPI).
namespace {
constexpr float kDropIconH96   = 46.0f;  // o danh cho bieu tuong
constexpr float kDropGapIcon96 = 10.0f;  // icon -> tieu de
constexpr float kDropGapTitle96 = 4.0f;  // tieu de -> chu phu
constexpr float kDropGapSub96  = 14.0f;  // chu phu -> hang nut
}  // namespace

float MainWindow::DropZoneBlockHeight(bool withButtons) const {
    float h = ui::Scaled(kDropIconH96) +
              ui::Scaled(kDropGapIcon96) + ImGui::GetTextLineHeight() +
              ui::Scaled(kDropGapTitle96) + ImGui::GetTextLineHeight();
    if (withButtons) {
        h += ui::Scaled(kDropGapSub96) + ImGui::GetFrameHeight();
    }
    return h;
}

void MainWindow::DrawDropZone(float height) {
    std::wstring targetCopy;
    {
        std::lock_guard<std::mutex> lk(mu_);
        targetCopy = targetFile_;
    }
    if (!targetCopy.empty()) return;

    const ImGuiStyle& s = ImGui::GetStyle();
    const auto& dd = GetDragDropState();
    const bool hot = dd.dragging && dd.acceptable;
    const bool bad = dd.dragging && !dd.acceptable;

    // Chieu cao do Draw() cap phat -> vua khit, khong tran, khong can cuon ngoai.
    ImVec2 sz = ImGui::GetContentRegionAvail();
    sz.y = height;
    if (sz.x < 1.0f) sz.x = 1.0f;
    if (sz.y < 1.0f) sz.y = 1.0f;

    ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImVec2 p1 = ImVec2(p0.x + sz.x, p0.y + sz.y);

    // Nen + vien net dut ve thu cong (ImGui khong co san dashed border).
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImU32 bgCol = hot ? ImGui::GetColorU32(ImVec4(0.13f, 0.28f, 0.19f, 1.0f))
                : bad ? ImGui::GetColorU32(ImVec4(0.28f, 0.15f, 0.15f, 1.0f))
                      : ImGui::GetColorU32(ImVec4(0.128f, 0.134f, 0.150f, 1.0f));
    ImVec4 lineV = hot ? ui::Col::kSuccess : bad ? ui::Col::kDanger : ui::Col::kMuted;
    ImU32 lineCol = ImGui::GetColorU32(ImVec4(lineV.x, lineV.y, lineV.z, dd.dragging ? 1.0f : 0.45f));

    dl->AddRectFilled(p0, p1, bgCol, ui::Scaled(10.0f));

    // Vien net dut: ve tung doan ngan quanh chu vi.
    {
        const float dash = ui::Scaled(8.0f), gap = ui::Scaled(6.0f);
        const float r = ui::Scaled(10.0f);
        float th = ui::Scaled(dd.dragging ? 2.5f : 1.5f);
        // Ngang (tren + duoi)
        for (float x = p0.x + r; x < p1.x - r; x += dash + gap) {
            float xe = x + dash; if (xe > p1.x - r) xe = p1.x - r;
            dl->AddLine(ImVec2(x, p0.y), ImVec2(xe, p0.y), lineCol, th);
            dl->AddLine(ImVec2(x, p1.y), ImVec2(xe, p1.y), lineCol, th);
        }
        // Doc (trai + phai)
        for (float y = p0.y + r; y < p1.y - r; y += dash + gap) {
            float ye = y + dash; if (ye > p1.y - r) ye = p1.y - r;
            dl->AddLine(ImVec2(p0.x, y), ImVec2(p0.x, ye), lineCol, th);
            dl->AddLine(ImVec2(p1.x, y), ImVec2(p1.x, ye), lineCol, th);
        }
    }

    ImGui::BeginChild("##dropzone", sz, false,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

    const float wsx = ImGui::GetContentRegionAvail().x;

    // Text chinh + phu
    const char* title = hot ? L::kDropHere : bad ? L::kDropNotSupported : L::kDropZoneTitle;
    char sub[160];
    if (hot)      std::snprintf(sub, sizeof(sub), L::kBadgeNItemsReady, dd.itemCount);
    else if (bad) std::snprintf(sub, sizeof(sub), "%s", L::kDropNotSupportedSub);
    else          std::snprintf(sub, sizeof(sub), "%s", L::kDropZoneSub);

    const bool showButtons = !dd.dragging;

    // QUAN TRONG: dat vi tri TUYET DOI cho tung phan tu (SetCursorPos) thay vi xep
    // chong bang Dummy(). Moi Dummy() lam ImGui cong them ItemSpacing.y phia sau,
    // 5-6 lan nhu vay o man hinh 200% la thua ~60px so voi chieu cao da tinh ->
    // hang nut bi day ra ngoai va bi cat (loi cu). Cach nay khong tich luy sai so.
    const float iconH  = ui::Scaled(kDropIconH96);
    const float lineH  = ImGui::GetTextLineHeight();
    const float btnH   = ImGui::GetFrameHeight();
    const float blockH = DropZoneBlockHeight(showButtons);

    float y = (sz.y - blockH) * 0.5f;
    if (y < ui::Scaled(8.0f)) y = ui::Scaled(8.0f);

    // --- Icon: hinh tep + mui ten xuong, ve bang duong co ban (khong can font icon) ---
    {
        ImVec2 org = ImGui::GetWindowPos();
        float cx = org.x + ImGui::GetCursorStartPos().x + wsx * 0.5f;
        float cy = org.y + y;
        ImU32 ic = ImGui::GetColorU32(ImVec4(lineV.x, lineV.y, lineV.z, 0.85f));
        const float w = ui::Scaled(26.0f), h = ui::Scaled(34.0f), fold = ui::Scaled(9.0f);
        const float th = ui::Scaled(2.0f);
        // Can giua theo chieu doc trong o cao iconH.
        ImVec2 a(cx - w * 0.5f, cy + (iconH - h) * 0.5f);
        // Than tep (bo goc gap)
        dl->AddLine(ImVec2(a.x, a.y), ImVec2(a.x + w - fold, a.y), ic, th);
        dl->AddLine(ImVec2(a.x + w - fold, a.y), ImVec2(a.x + w, a.y + fold), ic, th);
        dl->AddLine(ImVec2(a.x + w, a.y + fold), ImVec2(a.x + w, a.y + h), ic, th);
        dl->AddLine(ImVec2(a.x + w, a.y + h), ImVec2(a.x, a.y + h), ic, th);
        dl->AddLine(ImVec2(a.x, a.y + h), ImVec2(a.x, a.y), ic, th);
        // Goc gap
        dl->AddLine(ImVec2(a.x + w - fold, a.y), ImVec2(a.x + w - fold, a.y + fold), ic, th);
        dl->AddLine(ImVec2(a.x + w - fold, a.y + fold), ImVec2(a.x + w, a.y + fold), ic, th);
        // Mui ten xuong ben trong
        float ax = cx, ay = a.y + h * 0.40f;
        float al = ui::Scaled(13.0f), aw = ui::Scaled(5.0f);
        dl->AddLine(ImVec2(ax, ay), ImVec2(ax, ay + al), ic, th);
        dl->AddLine(ImVec2(ax - aw, ay + al - aw), ImVec2(ax, ay + al), ic, th);
        dl->AddLine(ImVec2(ax + aw, ay + al - aw), ImVec2(ax, ay + al), ic, th);
    }
    y += iconH + ui::Scaled(kDropGapIcon96);

    // --- Tieu de ---
    {
        ImVec2 tSz = ImGui::CalcTextSize(title);
        ImGui::SetCursorPos(ImVec2(ImGui::GetCursorStartPos().x + (wsx - tSz.x) * 0.5f, y));
        ImGui::PushStyleColor(ImGuiCol_Text, hot ? ui::Col::kSuccess
                                           : bad ? ui::Col::kDanger
                                                 : ImVec4(0.86f, 0.90f, 0.96f, 1.0f));
        ImGui::TextUnformatted(title);
        ImGui::PopStyleColor();
    }
    y += lineH + ui::Scaled(kDropGapTitle96);

    // --- Chu phu ---
    {
        ImVec2 sSz = ImGui::CalcTextSize(sub);
        ImGui::SetCursorPos(ImVec2(ImGui::GetCursorStartPos().x + (wsx - sSz.x) * 0.5f, y));
        ui::TextMuted("%s", sub);
    }
    y += lineH + ui::Scaled(kDropGapSub96);

    // --- Nut chon: an khi dang keo de khong gay roi ---
    if (showButtons) {
        float b1 = ImGui::CalcTextSize(L::kBtnSelectFile).x + s.FramePadding.x * 2;
        float b2 = ImGui::CalcTextSize(L::kBtnSelectFolder).x + s.FramePadding.x * 2;
        float btnsW = b1 + s.ItemSpacing.x + b2;
        ImGui::SetCursorPos(ImVec2(ImGui::GetCursorStartPos().x + (wsx - btnsW) * 0.5f, y));
        ImVec4 accent = ui::Col::kAccent;
        if (ui::AutoButton(L::kBtnSelectFile, &accent)) OpenFileDialog(false);
        ImGui::SameLine();
        if (ui::AutoButton(L::kBtnSelectFolder)) OpenFileDialog(true);
        y += btnH;
    }

    ImGui::EndChild();
}

void MainWindow::DrawDropQueue() {
    std::vector<std::wstring> queueCopy;
    {
        std::lock_guard<std::mutex> lk(mu_);
        queueCopy = dropQueue_;
    }
    if (queueCopy.empty()) return;

    ui::VSpace(2);
    char qhdr[128];
    std::snprintf(qhdr, sizeof(qhdr), "%s  (%zu)", L::kDropQueueTitle, queueCopy.size());
    ImGui::PushStyleColor(ImGuiCol_Text, ui::Col::kMuted);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(qhdr);
    ImGui::PopStyleColor();
    ImGui::SameLine();
    if (ui::AutoButton(L::kDropQueueClear)) {
        std::lock_guard<std::mutex> lk(mu_);
        dropQueue_.clear();
        return;
    }

    // Cao vua du ~4 dong, co scroll neu nhieu hon. Khop MeasureDropQueueHeight().
    float rowH = ImGui::GetTextLineHeightWithSpacing();
    float h = rowH * (queueCopy.size() < 4 ? queueCopy.size() : 4) + ui::Scaled(16.0f);
    ImVec4 qb(0.24f, 0.30f, 0.40f, 1.0f);
    ui::BeginCard("##dropqueue", h, nullptr, &qb, 1.0f);
    for (size_t i = 0; i < queueCopy.size(); ++i) {
        std::string p = ToUtf8(queueCopy[i]);
        ImGui::PushID(static_cast<int>(i) + 20000);
        if (ImGui::Selectable(p.c_str())) {
            // Chon muc nay lam target, va bo no khoi hang doi.
            std::wstring picked = queueCopy[i];
            SetTargetFile(picked);
            {
                std::lock_guard<std::mutex> lk(mu_);
                for (auto it = dropQueue_.begin(); it != dropQueue_.end(); ++it) {
                    if (*it == picked) {
                        dropQueue_.erase(it);
                        break;
                    }
                }
            }
            RequestScan();
            ImGui::PopID();
            break;
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", p.c_str());
        ImGui::PopID();
    }
    ui::EndCard();
}

void MainWindow::DrawDragOverlay() {
    const auto& dd = GetDragDropState();
    if (!dd.dragging) return;
    // Khi da chon tep roi thi drop zone bi an -> can lop phu de van co phan hoi truc quan.
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (targetFile_.empty()) return;  // drop zone dang hien, da co phan hoi roi
    }

    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImVec2 a = vp->WorkPos;
    ImVec2 b = ImVec2(a.x + vp->WorkSize.x, a.y + vp->WorkSize.y);

    const bool ok = dd.acceptable;
    ImU32 fill = ok ? IM_COL32(30, 90, 50, 90) : IM_COL32(110, 40, 40, 90);
    ImU32 line = ok ? IM_COL32(90, 220, 120, 255) : IM_COL32(230, 100, 100, 255);

    const float inset = ui::Scaled(4.0f);
    dl->AddRectFilled(a, b, fill);
    dl->AddRect(ImVec2(a.x + inset, a.y + inset), ImVec2(b.x - inset, b.y - inset), line,
                ui::Scaled(8.0f), 0, ui::Scaled(3.0f));

    char msg[256];
    if (ok) {
        std::snprintf(msg, sizeof(msg), "%s  (%d mục)", L::kDropHere, dd.itemCount);
    } else {
        std::snprintf(msg, sizeof(msg), "%s", L::kDropNotSupported);
    }
    ImVec2 ts = ImGui::CalcTextSize(msg);
    ImVec2 c = ImVec2((a.x + b.x - ts.x) * 0.5f, (a.y + b.y - ts.y) * 0.5f);
    const float px = ui::Scaled(16.0f), py = ui::Scaled(10.0f);
    dl->AddRectFilled(ImVec2(c.x - px, c.y - py), ImVec2(c.x + ts.x + px, c.y + ts.y + py),
                      IM_COL32(20, 24, 30, 230), ui::Scaled(6.0f));
    dl->AddText(c, line, msg);
}

void MainWindow::DrawSelectedFile() {
    std::wstring targetCopy;
    LockState state = LockState::Unknown;
    size_t nLocks = 0;
    {
        std::lock_guard<std::mutex> lk(mu_);
        targetCopy = targetFile_;
        state = lockState_;
        nLocks = locks_.size();
    }
    if (targetCopy.empty()) return;

    const ImGuiStyle& s = ImGui::GetStyle();
    const bool busy = busy_.load();

    // Vien the doi mau theo trang thai khoa -> nhin la biet ngay.
    ImVec4 border = ui::Col::kMuted;
    if (busy)                             border = ui::Col::kWarning;
    else if (state == LockState::Locked)  border = nLocks > 0 ? ui::Col::kDanger : ui::Col::kWarning;
    else if (state == LockState::Free)    border = ui::Col::kSuccess;
    ImVec4 borderDim(border.x, border.y, border.z, 0.55f);

    // Cao = 1 dong duong dan + 1 dong badge/trang thai + 1 hang nut + padding.
    // PHAI khop MeasureSelectedFileHeight(), neu khong bo cuc se lech.
    float lineH = ImGui::GetTextLineHeightWithSpacing();
    float cardH = lineH * 2 + ImGui::GetFrameHeight() + s.ItemSpacing.y * 2 + ui::Scaled(24.0f);

    ui::BeginCard("##selfile", cardH, nullptr, &borderDim, 1.5f);

    // --- Hang 1: ten tep (dam) + duong dan day du (mo dan, cat giua neu dai) ---
    std::string full = ToUtf8(targetCopy);
    std::string name = ToUtf8(FileNameOf(targetCopy));
    std::string dir  = ToUtf8(ParentDirOf(targetCopy));

    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.92f, 0.95f, 1.00f, 1.0f));
    ImGui::TextUnformatted(name.c_str());
    ImGui::PopStyleColor();
    ui::TooltipIfHovered(full.c_str());

    ImGui::PushStyleColor(ImGuiCol_Text, ui::Col::kMuted);
    ui::TextEllipsisMiddle(dir.c_str(), ImGui::GetContentRegionAvail().x);
    ImGui::PopStyleColor();
    ui::TooltipIfHovered(full.c_str());

    ImGui::Dummy(ImVec2(0, 2));

    // --- Hang 2: nut hanh dong + nhan trang thai ---
    if (ui::AutoButton(L::kBtnScan)) RequestScan();
    ImGui::SameLine();
    if (ui::AutoButton(L::kBtnChangeFile)) OpenFileDialog(false);
    ImGui::SameLine();
    if (ui::AutoButton(L::kBtnOpenParent)) {
        std::wstring parent = ParentDirOf(targetCopy);
        if (!parent.empty()) {
            ::ShellExecuteW(nullptr, L"open", parent.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
    }
    ImGui::SameLine();
    if (ui::AutoButton(L::kBtnCopyPath)) {
        ImGui::SetClipboardText(full.c_str());
        MKT_LOG_INFO("Đã sao chép đường dẫn vào clipboard.");
    }

    // Nhan trang thai o cuoi hang, can phai.
    char badge[128];
    ImVec4 badgeCol = ui::Col::kMuted;
    if (busy) {
        switch (scanStep_.load()) {
            case 1: std::snprintf(badge, sizeof(badge), L::kBadgeScanStep1); break;
            case 2: std::snprintf(badge, sizeof(badge), L::kBadgeScanStep2); break;
            case 3: std::snprintf(badge, sizeof(badge), L::kBadgeScanStep3); break;
            case 4: std::snprintf(badge, sizeof(badge), L::kBadgeScanStep4); break;
            default: std::snprintf(badge, sizeof(badge), "%s", L::kStatusScanning); break;
        }
        badgeCol = ui::Col::kWarning;
    } else if (state == LockState::Locked && nLocks > 0) {
        std::snprintf(badge, sizeof(badge), L::kBadgeLockedByN, nLocks);
        badgeCol = ui::Col::kDanger;
    } else if (state == LockState::Locked) {
        std::snprintf(badge, sizeof(badge), L::kBadgeLockedUnknown);
        badgeCol = ui::Col::kWarning;
    } else if (state == LockState::Free) {
        std::snprintf(badge, sizeof(badge), L::kBadgeFree);
        badgeCol = ui::Col::kSuccess;
    } else {
        std::snprintf(badge, sizeof(badge), L::kBadgeNotScanned);
    }

    float badgeW = ImGui::CalcTextSize(badge).x + ui::Scaled(16.0f);
    float avail = ImGui::GetContentRegionAvail().x;
    if (avail > badgeW + ui::Scaled(8.0f)) {
        ImGui::SameLine(0, 0);
        ImGui::Dummy(ImVec2(avail - badgeW - ui::Scaled(4.0f), 0));
        ImGui::SameLine(0, 0);
    } else {
        ImGui::Dummy(ImVec2(0, ui::Scaled(2.0f)));
    }
    ui::Badge(badge, badgeCol);

    ui::EndCard();
}

void MainWindow::DrawProcessTable(float height) {
    std::vector<FileLockInfo> locksCopy;
    std::vector<FileLockInfo> hintsCopy;
    LockState state = LockState::Unknown;
    std::wstring targetCopy;
    {
        std::lock_guard<std::mutex> lk(mu_);
        locksCopy = locks_;
        hintsCopy = sameNameHints_;
        state = lockState_;
        targetCopy = targetFile_;
    }
    if (targetCopy.empty()) return;

    char hdr[128];
    if (locksCopy.empty()) {
        std::snprintf(hdr, sizeof(hdr), "%s", L::kSecProcesses);
    } else {
        std::snprintf(hdr, sizeof(hdr), "%s  (%zu)", L::kSecProcesses, locksCopy.size());
    }
    float yBefore = ImGui::GetCursorPosY();
    ui::SectionHeader(hdr);
    // Phan chieu cao con lai sau khi tru tieu de muc -> danh tron cho bang / thong bao.
    float bodyH = height - (ImGui::GetCursorPosY() - yBefore);
    if (bodyH < ImGui::GetFrameHeight() * 2.0f) bodyH = ImGui::GetFrameHeight() * 2.0f;

    if (locksCopy.empty()) {
        if (state == LockState::Locked) {
            // Tep THAT SU bi khoa nhung khong tim ra thu pham -> canh bao VANG.
            ui::Callout(L::kStatusLockedUnknown, ui::Col::kWarning, ui::Col::kWarningBg);
        } else if (state == LockState::Free) {
            ui::Callout(L::kStatusFreeFile, ui::Col::kSuccess, ui::Col::kSuccessBg);
        } else {
            ui::Callout(L::kStatusNoLocks, ui::Col::kMuted, ui::Col::kCardBg);
        }

        // Goi y: tien trinh dang dung tep CUNG TEN o duong dan KHAC.
        if (!hintsCopy.empty()) {
            ui::VSpace(4);
            ui::Callout(L::kStatusHintSameName, ui::Col::kInfo, ui::Col::kInfoBg);

            // Dung tron khong gian CON LAI (sau tieu de + 2 thong bao) -> khong tran,
            // tu cuon ben trong neu nhieu dong.
            float usedH = ImGui::GetCursorPosY() - yBefore;
            float tblH = height - usedH;
            float rowH = ImGui::GetFrameHeight() + ui::Scaled(2);
            if (tblH < rowH * 2) tblH = rowH * 2;
            if (ImGui::BeginTable("##hint_table", 3,
                                  ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH |
                                      ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY |
                                      ImGuiTableFlags_SizingFixedFit,
                                  ImVec2(0, tblH))) {
                ImGui::TableSetupColumn(L::kColPid, ImGuiTableColumnFlags_WidthFixed,
                                        ui::Scaled(64));
                ImGui::TableSetupColumn(L::kColProcess, ImGuiTableColumnFlags_WidthFixed,
                                        ui::Scaled(170));
                ImGui::TableSetupColumn(L::kColMatchedPath, ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableHeadersRow();
                for (size_t i = 0; i < hintsCopy.size(); ++i) {
                    const auto& hint = hintsCopy[i];
                    ImGui::TableNextRow();

                    ImGui::TableSetColumnIndex(0);
                    ui::TextMuted("%u", hint.pid);

                    ImGui::TableSetColumnIndex(1);
                    ImGui::TextUnformatted(ToUtf8(hint.processName).c_str());

                    ImGui::TableSetColumnIndex(2);
                    std::string mp = ToUtf8(hint.matchedPath);
                    ImGui::PushID(static_cast<int>(i) + 10000);
                    // Bam vao dong de chuyen sang quet dung tep do.
                    if (ImGui::Selectable(mp.c_str(), false,
                                          ImGuiSelectableFlags_SpanAllColumns)) {
                        SetTargetFile(hint.matchedPath);
                        RequestScan();
                    }
                    if (ImGui::IsItemHovered()) {
                        ImGui::SetTooltip("%s\n%s", L::kTipClickToScan, mp.c_str());
                    }
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }
        }
        return;
    }

    // --- Bang tien trinh dang giu tep ---
    // Chiem TRON khong gian duoc cap: nhieu dong thi cuon BEN TRONG bang,
    // it dong thi bang van giu nguyen kich thuoc -> bo cuc on dinh, khong nhay.
    float rowH = ImGui::GetFrameHeight() + ui::Scaled(6);
    float tblH = bodyH;
    if (tblH < rowH * 2) tblH = rowH * 2;

    // Cot Thao tac phai du rong cho CA HAI nut (Ket thuc + Dong handle), neu khong
    // nut thu hai bi cat mat mot nua (loi cu). Tinh theo nhan that su se ve.
    const ImGuiStyle& sty = ImGui::GetStyle();
    float actW = ImGui::CalcTextSize(L::kBtnKill).x + sty.FramePadding.x * 2.0f +
                 sty.ItemSpacing.x +
                 ImGui::CalcTextSize(L::kBtnCloseHandle).x + sty.FramePadding.x * 2.0f;

    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(ui::Scaled(8), ui::Scaled(5)));
    if (ImGui::BeginTable("##locks_table", 6,
                          ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH |
                              ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY |
                              ImGuiTableFlags_SizingFixedFit,
                          ImVec2(0, tblH))) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn(L::kColPid, ImGuiTableColumnFlags_WidthFixed, ui::Scaled(64));
        ImGui::TableSetupColumn(L::kColProcess, ImGuiTableColumnFlags_WidthFixed, ui::Scaled(150));
        ImGui::TableSetupColumn(L::kColPath, ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn(L::kColUser, ImGuiTableColumnFlags_WidthFixed, ui::Scaled(120));
        ImGui::TableSetupColumn(L::kColSource, ImGuiTableColumnFlags_WidthFixed, ui::Scaled(160));
        ImGui::TableSetupColumn(L::kColActions, ImGuiTableColumnFlags_WidthFixed, actW);
        ImGui::TableHeadersRow();

        for (size_t i = 0; i < locksCopy.size(); ++i) {
            const auto& info = locksCopy[i];
            ImGui::TableNextRow();

            ImGui::TableSetColumnIndex(0);
            ui::TextMuted("%u", info.pid);

            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(ToUtf8(info.processName).c_str());
            ui::TooltipIfHovered(ToUtf8(info.processPath).c_str());

            ImGui::TableSetColumnIndex(2);
            {
                std::string p = ToUtf8(info.processPath);
                ImGui::PushStyleColor(ImGuiCol_Text, ui::Col::kMuted);
                ui::TextEllipsisMiddle(p.c_str(), ImGui::GetContentRegionAvail().x);
                ImGui::PopStyleColor();
                ui::TooltipIfHovered(p.c_str());
            }

            ImGui::TableSetColumnIndex(3);
            ui::TextMuted("%s", ToUtf8(info.userName).c_str());

            ImGui::TableSetColumnIndex(4);
            {
                const char* src = L::kSrcHandleScan;
                ImVec4 sc = ui::Col::kInfo;
                switch (info.source) {
                    case LockSource::RestartManager:
                        src = L::kSrcRestartManager; sc = ui::Col::kAccent; break;
                    case LockSource::HandleScan:
                        src = L::kSrcHandleScan; sc = ui::Col::kInfo; break;
                    case LockSource::LoadedModule:
                        src = L::kSrcLoadedModule; sc = ui::Col::kWarning; break;
                    case LockSource::MappedSection:
                        src = L::kSrcMappedSection; sc = ui::Col::kSuccess; break;
                }
                ui::Badge(src, sc);
                if (!info.matchedPath.empty() && ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("%s:\n%s", L::kColMatchedPath,
                                      ToUtf8(info.matchedPath).c_str());
                }
            }

            ImGui::TableSetColumnIndex(5);
            ImGui::PushID(static_cast<int>(i));
            uint32_t pid = info.pid;
            ImVec4 danger = ui::Col::kDanger;
            if (ui::AutoButton(L::kBtnKill, &danger)) {
                OpenConfirmDialog(L::kDlgConfirmTitle, L::kDlgConfirmKill,
                                  [this, pid]() { ActionKillProcess(pid); });
            }
            if (info.CanForceCloseHandles()) {
                ImGui::SameLine();
                FileLockInfo copy = info;
                if (ui::AutoButton(L::kBtnCloseHandle)) {
                    ActionForceCloseHandles(copy);
                }
            } else if (info.source == LockSource::LoadedModule ||
                       info.source == LockSource::MappedSection) {
                // Khong co file handle nao de dong -> giai thich thay vi de nut vo dung.
                ImGui::SameLine();
                ImGui::TextDisabled("(?)");
                ui::TooltipIfHovered(L::kTipNoHandleToClose);
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::PopStyleVar();
}

void MainWindow::DrawActionBar() {
    std::wstring targetCopy;
    {
        std::lock_guard<std::mutex> lk(mu_);
        targetCopy = targetFile_;
    }
    if (targetCopy.empty()) return;

    ui::VSpace(2);
    ui::SectionHeader(L::kSecActions);

    // Bo nut "flow layout" - tu xuong dong khi het cho rong.
    // Moi nut tu tinh chieu rong dua tren label (+ padding), de chu tieng Viet khong bi cat.
    // tint = mau ngu nghia: xanh cho hanh dong an toan, do cho hanh dong pha huy.
    struct ActionBtn {
        const char* label;
        const ImVec4* tint;
        std::function<void()> onClick;
    };

    static const ImVec4 kSafe = ui::Col::kAccent;
    static const ImVec4 kWarn = ui::Col::kWarning;
    static const ImVec4 kDang = ui::Col::kDanger;

    std::vector<ActionBtn> btns = {
        {L::kBtnUnlock, &kSafe, [this]() { ActionUnlock(); }},
        {L::kBtnDelete, &kDang, [this]() {
            OpenConfirmDialog(L::kDlgConfirmTitle, L::kDlgConfirmDelete,
                              [this]() { ActionDelete(false); });
        }},
        {L::kBtnDeleteShred, &kDang, [this]() {
            OpenConfirmDialog(L::kDlgConfirmTitle, L::kDlgConfirmShred,
                              [this]() { ActionDelete(true); });
        }},
        {L::kBtnRename, nullptr, [this, targetCopy]() {
            pendingAction_ = 1;
            inputDialogOpen_ = true;
            std::string s = ToUtf8(FileNameOf(targetCopy));
            std::strncpy(inputBuf_, s.c_str(), sizeof(inputBuf_) - 1);
        }},
        {L::kBtnMove, nullptr, [this]() {
            pendingAction_ = 2;
            inputDialogOpen_ = true;
            inputBuf_[0] = 0;
        }},
        {L::kBtnCopy, nullptr, [this]() {
            pendingAction_ = 3;
            inputDialogOpen_ = true;
            inputBuf_[0] = 0;
        }},
        {L::kBtnDelayDel, &kWarn, [this]() { ActionDelayDelete(); }},
    };

    // Flow layout chinh xac: tu track lineX trong window-space.
    // availW = chieu rong dung de them nut tren 1 dong.
    const ImGuiStyle& s = ImGui::GetStyle();
    const float availW = ImGui::GetContentRegionAvail().x;
    float lineX = 0.0f;  // chieu rong da chiem cua dong hien tai (chua tinh ItemSpacing truoc nut tiep theo)

    for (size_t i = 0; i < btns.size(); ++i) {
        float btnW = ImGui::CalcTextSize(btns[i].label).x + s.FramePadding.x * 2.0f;
        // Width can co them tinh ItemSpacing neu khong phai nut dau dong
        float needW = (lineX > 0.0f ? s.ItemSpacing.x : 0.0f) + btnW;

        if (lineX > 0.0f && lineX + needW > availW) {
            // Xuong dong moi
            lineX = 0.0f;
            needW = btnW;
            // Khong SameLine -> ImGui se tu xuong dong sau item truoc.
        } else if (lineX > 0.0f) {
            ImGui::SameLine();
        }

        if (ui::AutoButton(btns[i].label, btns[i].tint)) {
            btns[i].onClick();
        }
        lineX += needW;
    }

    // Input dialog (rename / move / copy)
    if (inputDialogOpen_) {
        const char* title = pendingAction_ == 1 ? L::kRenameTitle
                          : pendingAction_ == 2 ? L::kMoveTitle
                                                : L::kCopyTitle;
        const char* label = pendingAction_ == 1 ? L::kRenameLabel
                          : pendingAction_ == 2 ? L::kMoveLabel
                                                : L::kCopyLabel;
        ImGui::OpenPopup(title);
        ImVec2 center = ImGui::GetMainViewport()->GetCenter();
        ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(500, 0), ImGuiCond_Appearing);
        bool open = true;
        if (ImGui::BeginPopupModal(title, &open,
                                   ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse)) {
            ImGui::TextUnformatted(label);
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::InputText("##input", inputBuf_, sizeof(inputBuf_));
            ImGui::Spacing();
            if (ImGui::Button(L::kDlgOk, ImVec2(120, 0)) || ImGui::IsKeyPressed(ImGuiKey_Enter)) {
                ImGui::CloseCurrentPopup();
                inputDialogOpen_ = false;
                int act = pendingAction_;
                pendingAction_ = 0;
                ImGui::EndPopup();
                if (act == 1) ActionRename();
                else if (act == 2) ActionMove();
                else if (act == 3) ActionCopy();
                return;
            }
            ImGui::SameLine();
            if (ImGui::Button(L::kDlgCancel, ImVec2(120, 0)) ||
                ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                ImGui::CloseCurrentPopup();
                inputDialogOpen_ = false;
                pendingAction_ = 0;
            }
            ImGui::EndPopup();
        }
        if (!open) {
            inputDialogOpen_ = false;
            pendingAction_ = 0;
        }
    }
}

void MainWindow::DrawAbout() {
    if (!showAbout_) return;
    ImGui::OpenPopup(L::kMenuAbout);
    ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    bool open = true;
    if (ImGui::BeginPopupModal(L::kMenuAbout, &open, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted(L::kAboutText);
        if (ImGui::Button(L::kDlgOk, ImVec2(120, 0))) {
            ImGui::CloseCurrentPopup();
            showAbout_ = false;
        }
        ImGui::EndPopup();
    }
    if (!open) showAbout_ = false;
}

// Tinh chieu cao status bar dua tren font + padding.
static float StatusBarHeight() {
    const ImGuiStyle& s = ImGui::GetStyle();
    return ImGui::GetTextLineHeight() + s.FramePadding.y * 2 + ui::Scaled(4.0f);
}

void MainWindow::DrawStatusBar() {
    std::string ident = GetCurrentIdentitySummary();
    const bool isSystem = IsRunningAsLocalSystem();
    const bool busy = busy_.load();

    size_t n = 0;
    LockState state = LockState::Unknown;
    {
        std::lock_guard<std::mutex> lk(mu_);
        n = locks_.size();
        state = lockState_;
    }

    float h = StatusBarHeight();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.075f, 0.080f, 0.095f, 1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(ui::Scaled(10), ui::Scaled(3)));
    ImGui::BeginChild("##statusbar", ImVec2(0, h), false,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

    // Cham tron trang thai quyen: cam = SYSTEM, xanh = User/Admin.
    {
        ImVec4 dot = isSystem ? ImVec4(1.00f, 0.62f, 0.25f, 1.0f) : ui::Col::kSuccess;
        ImVec2 p = ImGui::GetCursorScreenPos();
        float r = ui::Scaled(4.0f);
        float cy = p.y + ImGui::GetTextLineHeight() * 0.5f;
        ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(p.x + r, cy), r,
                                                    ImGui::GetColorU32(dot));
        ImGui::Dummy(ImVec2(r * 2 + ui::Scaled(6.0f), ImGui::GetTextLineHeight()));
        ImGui::SameLine(0, 0);
    }

    ImGui::PushStyleColor(ImGuiCol_Text, isSystem ? ImVec4(1.00f, 0.72f, 0.40f, 1.0f)
                                                  : ImVec4(0.78f, 0.86f, 0.96f, 1.0f));
    ImGui::TextUnformatted(ident.c_str());
    ImGui::PopStyleColor();
    ui::TooltipIfHovered(isSystem ? L::kRunningAsSystem : ident.c_str());

    // Dau phan cach + trang thai quet, can PHAI de khong day chu nhay lung tung.
    char right[192] = {0};
    ImVec4 rightCol = ui::Col::kMuted;
    if (busy) {
        std::snprintf(right, sizeof(right), L::kBadgeBusy);
        rightCol = ui::Col::kWarning;
    } else if (n > 0) {
        std::snprintf(right, sizeof(right), L::kStatusNProcHolding, n);
        rightCol = ui::Col::kDanger;
    } else if (state == LockState::Free) {
        std::snprintf(right, sizeof(right), L::kBadgeFree);
        rightCol = ui::Col::kSuccess;
    } else if (state == LockState::Locked) {
        std::snprintf(right, sizeof(right), L::kBadgeLockedUnknown);
        rightCol = ui::Col::kWarning;
    }

    if (right[0]) {
        float w = ImGui::CalcTextSize(right).x;
        float avail = ImGui::GetContentRegionAvail().x;
        if (avail > w + 8) {
            ImGui::SameLine(0, 0);
            ImGui::Dummy(ImVec2(avail - w - 2, 0));
            ImGui::SameLine(0, 0);
            ImGui::PushStyleColor(ImGuiCol_Text, rightCol);
            ImGui::TextUnformatted(right);
            ImGui::PopStyleColor();
        }
    }

    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}

void MainWindow::Draw() {
    DrawMenuBar();

    // Neu can rescan, chay async
    if (needRescan_.exchange(false)) {
        std::wstring targetCopy;
        {
            std::lock_guard<std::mutex> lk(mu_);
            targetCopy = targetFile_;
        }
        if (!targetCopy.empty()) {
            RunAsync([this, targetCopy]() {
                // Kiem chung THAT SU tep co bi khoa khong, doc lap voi viec tim ra thu pham.
                // Truoc day UI suy ra "tep khong bi khoa" tu locks_.empty() -> bao sai khi
                // quet khong ra thu pham.
                const bool reallyLocked = IsFileActuallyLocked(targetCopy);
                {
                    std::lock_guard<std::mutex> lk(mu_);
                    lockState_ = reallyLocked ? LockState::Locked : LockState::Free;
                    sameNameHints_.clear();
                }

                // Gop ket qua vao locks_, tranh trung (cung pid + cung source).
                auto publish = [this](std::vector<FileLockInfo>& src) {
                    std::lock_guard<std::mutex> lk(mu_);
                    for (auto& r : src) {
                        bool dup = false;
                        for (auto& exist : locks_) {
                            if (exist.pid == r.pid && exist.source == r.source) {
                                dup = true;
                                break;
                            }
                        }
                        if (!dup) locks_.push_back(std::move(r));
                    }
                };

                // Buoc 1: Restart Manager (nhanh) -> publish ngay
                scanStep_ = 1;
                auto rm = ScanFileLocks(targetCopy, ScanOptions{true, false, false, false});
                {
                    std::lock_guard<std::mutex> lk(mu_);
                    locks_ = rm;
                }

                // Buoc 2: Module scan - bat DLL/EXE dang duoc nap (khong con file handle).
                // Dat truoc handle scan vi nhanh hon nhieu va la ca pho bien nhat.
                scanStep_ = 2;
                auto ms = ScanFileLocks(targetCopy, ScanOptions{false, false, true, false});
                publish(ms);

                // Buoc 3: Handle scan (cham hon) -> bo sung
                scanStep_ = 3;
                auto hs = ScanFileLocks(targetCopy, ScanOptions{false, true, false, false});
                publish(hs);

                // Buoc 4: neu VAN khong ra thu pham, thu quet vung nho anh xa (dat hon),
                // va tim cac tien trinh dung tep cung ten o duong dan khac de goi y.
                bool empty = false;
                {
                    std::lock_guard<std::mutex> lk(mu_);
                    empty = locks_.empty();
                }
                if (empty) {
                    scanStep_ = 4;
                    auto sec = ScanFileLocks(targetCopy, ScanOptions{false, false, false, true});
                    publish(sec);

                    auto hints = FindProcessesUsingSameFileName(targetCopy);
                    std::lock_guard<std::mutex> lk(mu_);
                    if (locks_.empty() && !hints.empty()) {
                        MKT_LOG_INFO(Fmt("Tìm thấy %zu tiến trình dùng tệp TRÙNG TÊN ở đường dẫn khác.",
                                         hints.size()));
                        sameNameHints_ = std::move(hints);
                    }
                }
                scanStep_ = 0;
            });
        }
    }

    // ===== BO CUC CO GIAN, KHONG DUNG THANH CUON NGOAI =====
    // Nguyen tac: MOI thanh phan cao CO DINH, rieng BANG TIEN TRINH "nuot" het
    // khong gian con du. Nho vay noi dung luon vua khit cua so:
    //   - Khong bao gio tran ra ngoai (loi cu).
    //   - Khong can thanh cuon ngoai (kho dung: phai cuon moi thay nut hanh dong).
    // Chi rieng BEN TRONG bang moi co thanh cuon, va chi khi that su nhieu dong.
    const ImGuiStyle& st = ImGui::GetStyle();
    const float statusH = StatusBarHeight();
    const float totalH  = ImGui::GetContentRegionAvail().y;

    // --- 1) Do truoc chieu cao cac phan CO DINH ---
    float fixedH = 0.0f;
    fixedH += MeasureSelectedFileHeight();   // the tep dich (0 neu chua chon)
    fixedH += MeasureDropQueueHeight();      // hang doi tha nhieu tep (0 neu khong co)
    fixedH += MeasureActionBarHeight();      // thanh hanh dong (0 neu chua chon tep)

    // --- 2) Nhat ky: cao vua phai, co the thu nho khi thieu cho ---
    // Hang cong cu (1 frame) + so dong log muon thay + le trong cua child.
    const float logIdeal = ImGui::GetFrameHeight() +
                           ImGui::GetTextLineHeightWithSpacing() * 6.0f + ui::Scaled(12.0f);
    const float logMin   = ImGui::GetFrameHeight() +
                           ImGui::GetTextLineHeightWithSpacing() * 3.0f + ui::Scaled(12.0f);
    float logH = logIdeal;

    // --- 3) Phan con lai danh cho bang tien trinh / vung keo tha ---
    // Khoang cach giua cac khoi + Separator truoc nhat ky.
    const float gaps = st.ItemSpacing.y * 3.0f + ui::Scaled(2.0f);

    // Chieu cao TOI THIEU can cho vung chinh de KHONG cat mat noi dung.
    // Ham nay dung CHUNG cong thuc voi code ve -> khong con lech nhu truoc.
    const float mainNeed = MeasureMainAreaMinHeight();

    // --- 3b) CHINH CUA SO CHO VUA KHIT NOI DUNG ---
    // Chieu cao ly tuong = cac phan co dinh + vung chinh vua du + nhat ky + trang thai.
    // Thieu thi cua so gian ra, thua thi thu lai -> khong bao gio bi cat, cung khong
    // de lai khoang trong lon o duoi.
    {
        // Menu bar nam ngoai vung content nen phai cong them.
        const float menuH = ImGui::GetFrameHeight();
        const float desired = menuH + fixedH + mainNeed + logIdeal + statusH + gaps +
                              st.WindowPadding.y * 2.0f;
        FitWindowToContent(desired);
    }

    float mainH = totalH - fixedH - logH - statusH - gaps;

    // Thieu cho -> thu nho nhat ky truoc (bang tien trinh quan trong hon).
    if (mainH < mainNeed) {
        float need = mainNeed - mainH;
        float canShrink = logH - logMin;
        float shrink = need < canShrink ? need : canShrink;
        if (shrink > 0.0f) {
            logH -= shrink;
            mainH += shrink;
        }
    }

    // Bao hiem: tong khong duoc vuot qua cua so (frame nay), cua so se gian o frame sau.
    float sumH = mainH + logH + statusH + gaps;
    if (sumH > totalH) {
        float over = sumH - totalH;
        float logFloor = ImGui::GetFrameHeight();
        float canCut = logH - logFloor;
        if (canCut > 0.0f) {
            float cut = over < canCut ? over : canCut;
            logH -= cut;
            over -= cut;
        }
        if (over > 0.0f) mainH -= over;
    }
    if (mainH < ImGui::GetFrameHeight() * 2.0f) mainH = ImGui::GetFrameHeight() * 2.0f;
    if (logH < ImGui::GetFrameHeight())         logH = ImGui::GetFrameHeight();

    // --- 4) Ve theo dung chieu cao da tinh ---
    DrawDropZone(mainH);      // chi hien khi chua chon tep, chiem tron mainH
    DrawSelectedFile();
    DrawDropQueue();
    DrawProcessTable(mainH);  // chiem tron mainH, tu cuon BEN TRONG neu nhieu dong
    DrawActionBar();

    ImGui::Separator();

    ImGui::BeginChild("##log_panel", ImVec2(0, logH), false,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    logPanel_.Draw();
    ImGui::EndChild();

    DrawStatusBar();

    DrawAbout();
    RenderConfirmDialogs();

    // Lop phu keo-tha ve SAU CUNG de nam tren moi thanh phan khac.
    DrawDragOverlay();
}

// ---- Actions --------------------------------------------------------------------------------

void MainWindow::ActionUnlock() {
    std::wstring target;
    {
        std::lock_guard<std::mutex> lk(mu_);
        target = targetFile_;
    }
    if (target.empty()) return;

    RunAsync([this, target]() {
        MKT_LOG_INFO("Yêu cầu mở khóa (không xóa): " + ToUtf8(target));

        // Buoc 1: Restart Manager normal
        int rm = RestartManagerShutdown(target, /*force=*/false);
        // Buoc 2: scan + force close handle
        auto locks = ScanFileLocks(target, ScanOptions{false, true, false, false});
        int closed = 0;
        for (auto& l : locks) {
            if (l.CanForceCloseHandles()) closed += ForceCloseHandles(l);
        }
        MKT_LOG_INFO(Fmt("Mở khóa hoàn tất: RmShutdown=%d, ForceClose=%d", rm, closed));

        // Buoc 3: neu VAN con bi khoa, bao ro nguyen nhan thay vi im lang.
        if (IsFileActuallyLocked(target)) {
            auto mods = ScanFileLocks(target, ScanOptions{false, false, true, false});
            if (!mods.empty()) {
                std::string names;
                for (auto& m : mods) {
                    if (!names.empty()) names += ", ";
                    names += ToUtf8(m.processName) + "(" + std::to_string(m.pid) + ")";
                }
                MKT_LOG_WARN("Tệp VẪN bị khóa: các tiến trình sau đã NẠP tệp vào bộ nhớ, "
                             "không có file handle để đóng. Phải kết thúc tiến trình: " + names);
            } else {
                MKT_LOG_WARN("Tệp VẪN bị khóa nhưng không xác định được tiến trình giữ nó.");
            }
        }
        needRescan_ = true;
    });
}

void MainWindow::ActionDelete(bool shred) {
    std::wstring target;
    {
        std::lock_guard<std::mutex> lk(mu_);
        target = targetFile_;
    }
    if (target.empty()) return;

    RunAsync([this, target, shred]() {
        OpResult r;
        if (shred) {
            r = ShredFile(target, 1);
            if (!r.ok) {
                // Thu unlock truoc
                RestartManagerShutdown(target, false);
                auto locks = ScanFileLocks(target, ScanOptions{false, true, false, false});
                for (auto& l : locks) {
                    if (l.CanForceCloseHandles()) ForceCloseHandles(l);
                }
                r = ShredFile(target, 1);
            }
        } else {
            r = UnlockAndDelete(target);
        }
        if (r.ok) {
            if (r.delayedUntilReboot) {
                ShowInfoMessage(std::string("Thông báo"),
                    std::string("Không thể xóa ngay. Tệp sẽ được xóa sau khi khởi động lại Windows."));
            } else {
                MKT_LOG_INFO("Xóa hoàn tất.");
            }
            std::lock_guard<std::mutex> lk(mu_);
            targetFile_.clear();
            locks_.clear();
        } else {
            ShowInfoMessage(std::string("Lỗi"), r.error);
        }
    });
}

void MainWindow::ActionRename() {
    std::wstring target;
    {
        std::lock_guard<std::mutex> lk(mu_);
        target = targetFile_;
    }
    std::string input = inputBuf_;
    if (target.empty() || input.empty()) return;
    std::wstring newName = ToUtf16(input);

    RunAsync([this, target, newName]() {
        auto r = RenameFileTo(target, newName);
        if (!r.ok) {
            // Thu unlock truoc
            RestartManagerShutdown(target, false);
            auto locks = ScanFileLocks(target, ScanOptions{false, true, false, false});
            for (auto& l : locks) {
                if (l.CanForceCloseHandles()) ForceCloseHandles(l);
            }
            r = RenameFileTo(target, newName);
        }
        if (r.ok) {
            // Cap nhat target
            std::wstring newPath;
            if (newName.find(L'\\') != std::wstring::npos) {
                newPath = newName;
            } else {
                newPath = ParentDirOf(target);
                if (!newPath.empty() && newPath.back() != L'\\') newPath.push_back(L'\\');
                newPath += newName;
            }
            std::lock_guard<std::mutex> lk(mu_);
            targetFile_ = AbsolutePath(newPath);
            locks_.clear();
            needRescan_ = true;
        } else {
            ShowInfoMessage(std::string("Lỗi"), r.error);
        }
    });
}

void MainWindow::ActionMove() {
    std::wstring target;
    {
        std::lock_guard<std::mutex> lk(mu_);
        target = targetFile_;
    }
    std::string input = inputBuf_;
    if (target.empty() || input.empty()) return;
    std::wstring dst = ToUtf16(input);

    RunAsync([this, target, dst]() {
        auto r = MoveFileTo(target, dst);
        if (!r.ok) {
            RestartManagerShutdown(target, false);
            auto locks = ScanFileLocks(target, ScanOptions{false, true, false, false});
            for (auto& l : locks) {
                if (l.CanForceCloseHandles()) ForceCloseHandles(l);
            }
            r = MoveFileTo(target, dst);
        }
        if (r.ok) {
            std::lock_guard<std::mutex> lk(mu_);
            targetFile_ = AbsolutePath(dst);
            locks_.clear();
            needRescan_ = true;
        } else {
            ShowInfoMessage(std::string("Lỗi"), r.error);
        }
    });
}

void MainWindow::ActionCopy() {
    std::wstring target;
    {
        std::lock_guard<std::mutex> lk(mu_);
        target = targetFile_;
    }
    std::string input = inputBuf_;
    if (target.empty() || input.empty()) return;
    std::wstring dst = ToUtf16(input);

    RunAsync([this, target, dst]() {
        auto r = CopyFileTo(target, dst, true);
        if (!r.ok) {
            ShowInfoMessage(std::string("Lỗi"), r.error);
        } else {
            ShowInfoMessage(std::string("Thông báo"),
                            std::string("Đã sao chép tệp thành công."));
        }
    });
}

void MainWindow::ActionDelayDelete() {
    std::wstring target;
    {
        std::lock_guard<std::mutex> lk(mu_);
        target = targetFile_;
    }
    if (target.empty()) return;
    RunAsync([this, target]() {
        auto r = ScheduleDeleteOnReboot(target);
        if (r.ok) {
            ShowInfoMessage(std::string("Thông báo"),
                            std::string("Đã đặt lịch xóa khi khởi động lại Windows."));
        } else {
            ShowInfoMessage(std::string("Lỗi"), r.error);
        }
    });
}

void MainWindow::ActionKillProcess(uint32_t pid) {
    // Chan tu kill chinh minh -> se gay crash UI.
    if (pid == ::GetCurrentProcessId()) {
        ShowInfoMessage(std::string("Khong the kill"),
            std::string("PID nay chinh la MoKhoaTep.exe (ban dang chon chinh file cua phan mem nay).\n"
                        "Hãy đóng MoKhoaTep, sau đó xóa tệp qua File Explorer hoặc Command Prompt."));
        return;
    }
    RunAsync([this, pid]() {
        bool ok = KillProcess(pid);
        if (!ok) {
            ShowInfoMessage(std::string("Lỗi"),
                            std::string("Không thể kết thúc tiến trình. Có thể cần quyền cao hơn."));
        }
        needRescan_ = true;
    });
}

void MainWindow::ActionForceCloseHandles(const FileLockInfo& info) {
    FileLockInfo copy = info;
    RunAsync([this, copy]() {
        ForceCloseHandles(copy);
        needRescan_ = true;
    });
}

}  // namespace mkt

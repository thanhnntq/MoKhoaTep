// MainWindow.h - Cua so chinh, chua drop zone + bang handle + nut hanh dong + log panel.
#pragma once

#include "core/FileLockInfo.h"
#include "ui/LogPanel.h"

#include <string>
#include <vector>
#include <atomic>
#include <mutex>
#include <thread>
#include <functional>
#include <cstdint>

namespace mkt {

class MainWindow {
public:
    MainWindow();
    ~MainWindow();

    // Goi 1 lan/frame trong vung ImGui parent.
    void Draw();

    // Dat file dich (UTF-16). An toan goi tu thread khac (drag-drop).
    void SetTargetFile(std::wstring path);

    // Nhan danh sach tu 1 lan keo-tha. Muc dau tien duoc chon va quet ngay;
    // cac muc con lai vao hang doi de nguoi dung chuyen qua bang UI.
    void SetDroppedFiles(const std::vector<std::wstring>& paths);

    // Nguoi dung tu keo doi kich thuoc cua so -> ngung tu dong chinh kich thuoc.
    void NotifyUserResized() { userResized_ = true; }

    // Yeu cau quet, chay async.
    void RequestScan();

private:
    void DrawMenuBar();
    // Vung keo tha, chiem tron chieu cao duoc cap (chi hien khi chua chon tep).
    void DrawDropZone(float height);
    // Ve danh sach hang doi khi tha nhieu tep cung luc.
    void DrawDropQueue();
    // Ve lop phu (overlay) bao "tha vao day" khi dang keo qua cua so.
    void DrawDragOverlay();
    void DrawSelectedFile();
    // Bang tien trinh, chiem tron chieu cao duoc cap; tu cuon BEN TRONG neu nhieu dong.
    void DrawProcessTable(float height);
    void DrawActionBar();

    // ---- Do chieu cao truoc khi ve (de Draw() chia khong gian chinh xac) ----
    // Tra ve 0 neu thanh phan do khong hien thi o frame nay.
    float MeasureSelectedFileHeight() const;
    float MeasureDropQueueHeight() const;
    float MeasureActionBarHeight() const;

    // Chieu cao khoi noi dung (icon + 2 dong chu + hang nut) BEN TRONG vung keo tha.
    // withButtons=false khi dang keo tep (nut bi an di).
    float DropZoneBlockHeight(bool withButtons) const;
    // Chieu cao toi thieu cua vung chinh (keo tha hoac bang tien trinh) o frame nay.
    // Duoi muc nay la noi dung bat dau bi cat -> Draw() dung no de gian cua so.
    float MeasureMainAreaMinHeight() const;

    // Dieu chinh chieu cao cua so cho VUA KHIT noi dung: thieu thi gian ra,
    // thua thi thu lai. Nho vay khong bao gio bi cat, cung khong bo trong.
    // desiredContentH: chieu cao noi dung MONG MUON (pixel, trong vung client).
    void FitWindowToContent(float desiredContentH);

    // Nguoi dung tu keo doi kich thuoc -> ngung tu dong chinh, ton trong lua chon do.
    bool  userResized_ = false;
    float lastAppliedContentH_ = 0.0f;
    void DrawStatusBar();
    void DrawAbout();

    void OpenFileDialog(bool pickFolder);

    // Cac action goi tu UI (chay async)
    void ActionUnlock();
    void ActionDelete(bool shred);
    void ActionRename();
    void ActionMove();
    void ActionCopy();
    void ActionDelayDelete();
    void ActionKillProcess(uint32_t pid);
    void ActionForceCloseHandles(const FileLockInfo& info);

    // Thread helper: chay 1 nhiem vu nen, set flag busy.
    void RunAsync(std::function<void()> fn);

private:
    // Ket qua kiem chung "tep co that su bi khoa khong" (CreateFileW share=0),
    // doc lap voi viec co tim ra thu pham hay khong.
    enum class LockState {
        Unknown,   // chua quet
        Free,      // mo duoc share=0 -> that su khong bi khoa
        Locked,    // KHONG mo duoc -> dang bi khoa (du co tim ra thu pham hay khong)
    };

    // Target file
    std::mutex mu_;
    std::wstring targetFile_;
    std::vector<FileLockInfo> locks_;
    // Cac tien trinh dang dung tep CUNG TEN o duong dan KHAC (goi y khi chon nham ban sao).
    std::vector<FileLockInfo> sameNameHints_;
    LockState lockState_ = LockState::Unknown;
    // Hang doi cac muc con lai cua lan keo-tha nhieu tep.
    std::vector<std::wstring> dropQueue_;

    // UI state
    std::atomic<bool> busy_{false};
    std::atomic<bool> needRescan_{false};
    // Mo ta buoc dang chay de hien thi tien do (vd "Buoc 2/3: quet handle...").
    std::atomic<int> scanStep_{0};
    bool showAbout_ = false;

    // Rename/move/copy state (dialog input)
    char inputBuf_[1024] = {0};
    int  pendingAction_ = 0;  // 1=rename, 2=move, 3=copy
    bool inputDialogOpen_ = false;

    LogPanel logPanel_;
};

}  // namespace mkt

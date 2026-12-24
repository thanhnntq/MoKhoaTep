// DragDrop.h - Kich hoat keo-tha tep/thu muc vao cua so Win32.
//
// ===== VAN DE UIPI VA CACH GIAI QUYET =====
// MoKhoaTep chay requireAdministrator (integrity level High), Explorer chay integrity
// Medium. Windows UIPI chan tuong tac tu tien trinh thap -> cao.
//
// Co HAI co che keo-tha tren Windows:
//
//  1. OLE drag-drop (RegisterDragDrop + IDropTarget)
//     Dep hon (co DragEnter/DragOver/DragLeave de ve hieu ung hover), NHUNG dung COM
//     marshalling qua RPC. UIPI chan Explorer goi vao COM object cua tien trinh
//     elevated -> RegisterDragDrop TRA VE S_OK nhung viec tha KHONG BAO GIO xay ra.
//     ChangeWindowMessageFilterEx KHONG cuu duoc vi van de nam o tang COM, khong
//     phai tang window message.
//
//  2. Shell drag-drop (DragAcceptFiles + WM_DROPFILES)
//     Chi la window message thuan tuy. Kem ChangeWindowMessageFilterEx cho
//     WM_DROPFILES / WM_COPYDATA / WM_COPYGLOBALDATA thi HOAT DONG BINH THUONG
//     ngay ca khi tien trinh chay elevated.
//
// => Chay elevated: dung co che (2). Khong elevated: dung (1) de co hieu ung hover.
#pragma once

#include <functional>
#include <string>
#include <vector>

struct HWND__;
using HWND = HWND__*;

namespace mkt {

// Trang thai keo-tha, dung de UI ve hieu ung (sang vien drop zone khi keo qua).
// Chi co du lieu khi dung co che OLE; voi WM_DROPFILES thi Windows khong bao truoc.
struct DragDropState {
    bool dragging = false;    // dang co du lieu keo qua cua so
    bool acceptable = false;  // du lieu do co phai tep/thu muc khong
    int  itemCount = 0;       // so muc dang keo
};

const DragDropState& GetDragDropState();

// Callback nhan TOAN BO danh sach duong dan trong 1 lan tha (goi DUNG 1 lan).
using DropHandler = std::function<void(const std::vector<std::wstring>&)>;

void EnableDragDropForHwnd(HWND hwnd, DropHandler cb);
void DisableDragDropForHwnd(HWND hwnd);

// Xu ly WM_DROPFILES. Goi tu WndProc. wParam chinh la HDROP.
// Tra ve true neu da xu ly.
bool HandleDropFilesMessage(void* hDrop);

}  // namespace mkt

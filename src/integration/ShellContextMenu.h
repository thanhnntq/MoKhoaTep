// ShellContextMenu.h - Dang ky / go menu chuot phai trong Windows Explorer.
//                      Dung HKCU de khong can quyen admin de tac dong toan he thong.
#pragma once

namespace mkt {

// Dang ky:
//   HKCU\Software\Classes\*\shell\MoKhoaTep
//   HKCU\Software\Classes\Directory\shell\MoKhoaTep
bool RegisterShellMenu();
bool UnregisterShellMenu();

// True neu dang ky da ton tai (kiem tra HKCU\Software\Classes\*\shell\MoKhoaTep).
bool IsShellMenuRegistered();

}  // namespace mkt

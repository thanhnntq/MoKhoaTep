// SystemElevate.h - Tu nang quyen len NT AUTHORITY\SYSTEM bang cach cai service tam.
// Su dung pattern giong Process Explorer / Process Hacker.
#pragma once

#include <string>

namespace mkt {

// True neu tien trinh hien tai chay duoi NT AUTHORITY\SYSTEM.
bool IsRunningAsLocalSystem();

// Tra ve "DOMAIN\\User" hoac "NT AUTHORITY\\SYSTEM" cho tien trinh hien tai (UTF-8).
std::string GetCurrentUserDisplay();

// Mo ta day du, vd: "DESKTOP-XYZ\\Admin (Administrator, Elevated)" hoac
// "NT AUTHORITY\\SYSTEM"
std::string GetCurrentIdentitySummary();

// Cai 1 Windows Service tam, chay no, service se launch lai MoKhoaTep duoi quyen SYSTEM
// trong session interactive cua user, sau do tu xoa.
// Tra ve true neu da spawn duoc instance moi -> caller nen tu thoat.
bool RelaunchAsSystem();

// Diem entry khi MoKhoaTep duoc chay voi --service-mode (do service kich hoat).
// Khi xong, return de service stop.
int RunAsServiceMode();

}  // namespace mkt

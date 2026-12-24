// Localization.h - Toan bo chuoi hien thi trong UI, tieng Viet CO DAU.
// Tep nay PHAI luu dang UTF-8 (CMakeLists.txt da bat /utf-8 cho MSVC).
//
// LUU Y VE FONT: dau tieng Viet nam o dai Latin Extended Additional
// (U+1E00..U+1EFF). Font phai nap day du dai nay thi chu moi hien dung,
// neu khong se thanh o vuong. Xem kVietnameseRanges trong Theme.cpp.
#pragma once

namespace mkt::L {

// ---- Tieu de cua so ----
constexpr const char* kAppTitle = "MoKhoaTep — Mở khóa và xóa tệp đang bị khóa";

// ---- Vung keo tha ----
constexpr const char* kDropZone = "Kéo thả tệp hoặc thư mục vào đây";
constexpr const char* kDropZoneTitle = "Kéo thả tệp hoặc thư mục vào đây";
constexpr const char* kDropZoneSub = "Hỗ trợ thả nhiều mục cùng lúc";
constexpr const char* kDropHere = "Thả vào đây";
constexpr const char* kDropNotSupported = "Chỉ hỗ trợ tệp hoặc thư mục";
constexpr const char* kDropNotSupportedSub = "Hãy thả tệp hoặc thư mục từ File Explorer";
constexpr const char* kDropZoneHint = "Mẹo: có thể thả nhiều tệp cùng lúc.";
constexpr const char* kDropQueueTitle = "Các mục khác vừa thả";
constexpr const char* kDropQueueClear = "Xóa danh sách";
constexpr const char* kBtnSelectFile = "Chọn tệp...";
constexpr const char* kBtnSelectFolder = "Chọn thư mục...";

// ---- Tieu de cot trong bang ----
constexpr const char* kColPid = "PID";
constexpr const char* kColProcess = "Tiến trình";
constexpr const char* kColPath = "Đường dẫn";
constexpr const char* kColUser = "Người dùng";
constexpr const char* kColSource = "Nguồn phát hiện";
constexpr const char* kColActions = "Thao tác";
constexpr const char* kColMatchedPath = "Tệp trùng khớp";

// ---- Nguon phat hien khoa ----
constexpr const char* kSrcRestartManager = "Restart Manager";
constexpr const char* kSrcHandleScan = "Quét handle";
constexpr const char* kSrcLoadedModule = "Module đã nạp";
constexpr const char* kSrcMappedSection = "Vùng nhớ ánh xạ";

// ---- Nut hanh dong ----
constexpr const char* kBtnScan = "Quét lại";
constexpr const char* kBtnChangeFile = "Đổi tệp...";
constexpr const char* kBtnOpenParent = "Mở thư mục";
constexpr const char* kBtnCopyPath = "Chép đường dẫn";
constexpr const char* kBtnUnlock = "Mở khóa";
constexpr const char* kBtnDelete = "Xóa";
constexpr const char* kBtnDeleteShred = "Xóa an toàn";
constexpr const char* kBtnRename = "Đổi tên...";
constexpr const char* kBtnMove = "Di chuyển...";
constexpr const char* kBtnCopy = "Sao chép...";
constexpr const char* kBtnDelayDel = "Xóa khi khởi động lại";
constexpr const char* kBtnKill = "Kết thúc";
constexpr const char* kBtnCloseHandle = "Đóng handle";

// ---- Thanh menu ----
constexpr const char* kMenuFile = "Tệp";
constexpr const char* kMenuSettings = "Cài đặt";
constexpr const char* kMenuHelp = "Trợ giúp";
constexpr const char* kMenuExit = "Thoát";
constexpr const char* kMenuRegShell = "Đăng ký menu chuột phải";
constexpr const char* kMenuUnregShell = "Gỡ menu chuột phải";
constexpr const char* kMenuOpenLog = "Mở tệp nhật ký";
constexpr const char* kMenuAbout = "Giới thiệu";
constexpr const char* kMenuElevateSystem = "Chạy với quyền SYSTEM";
constexpr const char* kRunningAsSystem = "Đang chạy dưới quyền NT AUTHORITY\\SYSTEM";

// ---- Hop thoai ----
constexpr const char* kDlgConfirmTitle = "Xác nhận";
constexpr const char* kDlgConfirmDelete =
    "Bạn có chắc muốn XÓA tệp này không?\n"
    "Thao tác này không thể hoàn tác.";
constexpr const char* kDlgConfirmShred =
    "Bạn có chắc muốn XÓA AN TOÀN tệp này không?\n"
    "Dữ liệu sẽ bị ghi đè và không thể khôi phục.";
constexpr const char* kDlgConfirmKill =
    "Bạn có chắc muốn kết thúc tiến trình này không?\n"
    "Ứng dụng đang chạy có thể bị mất dữ liệu chưa lưu.";
constexpr const char* kDlgYes = "Có";
constexpr const char* kDlgNo = "Không";
constexpr const char* kDlgOk = "Đồng ý";
constexpr const char* kDlgCancel = "Hủy";

// ---- Trang thai / thong bao ----
constexpr const char* kStatusNoFile = "Chưa chọn tệp nào.";
constexpr const char* kStatusScanning = "Đang quét...";
constexpr const char* kStatusNoLocks = "Không tìm thấy tiến trình nào đang giữ tệp.";
constexpr const char* kStatusFreeFile = "Tệp không bị khóa — có thể thao tác trực tiếp.";
constexpr const char* kStatusLockedUnknown =
    "Tệp đang bị khóa nhưng chưa xác định được tiến trình giữ nó. "
    "Hãy thử chạy với quyền SYSTEM, hoặc tệp đang bị giữ bởi driver "
    "/ tiến trình được bảo vệ.";
constexpr const char* kStatusHintSameName =
    "Các tiến trình sau đang dùng tệp trùng tên ở đường dẫn khác. "
    "Có thể bạn đang chọn nhầm bản sao — hãy kiểm tra lại "
    "đường dẫn trong thông báo lỗi.";
constexpr const char* kTipNoHandleToClose =
    "Tiến trình này nạp tệp vào bộ nhớ (image / mapped section).\n"
    "Windows không giữ file handle nào nên không thể đóng handle.\n"
    "Cách duy nhất là kết thúc tiến trình.";
constexpr const char* kTipClickToScan = "Bấm để chọn tệp này và quét lại.";

// ---- Tieu de muc ----
constexpr const char* kSecTarget = "TỆP ĐÍCH";
constexpr const char* kSecProcesses = "TIẾN TRÌNH ĐANG GIỮ TỆP";
constexpr const char* kSecActions = "HÀNH ĐỘNG";

// ---- Bang nhat ky ----
constexpr const char* kLogTitle = "Nhật ký";
constexpr const char* kLogClear = "Xóa";
constexpr const char* kLogAutoScroll = "Tự cuộn";
constexpr const char* kLogSearchHint = "Tìm kiếm...";

// ---- Gioi thieu ----
constexpr const char* kAboutText =
    "MoKhoaTep v0.1.0\n"
    "Công cụ mở khóa tệp trên Windows.\n\n"
    "Sử dụng Restart Manager, quét handle hệ thống,\n"
    "quét module đã nạp và quét vùng nhớ ánh xạ.\n"
    "Yêu cầu quyền Administrator.\n\n"
    "-----------------------------------\n"
    "Tác giả: Nguyễn Ngọc Thành\n"
    "Liên hệ: 0944 000 980\n";

// ---- Hop thoai doi ten / di chuyen / sao chep ----
constexpr const char* kRenameTitle = "Đổi tên tệp";
constexpr const char* kRenameLabel = "Tên mới:";
constexpr const char* kMoveTitle = "Di chuyển tệp";
constexpr const char* kMoveLabel = "Đường dẫn đích:";
constexpr const char* kCopyTitle = "Sao chép tệp";
constexpr const char* kCopyLabel = "Đường dẫn đích:";

// ---- Nhan trang thai (badge) tren the tep dich ----
constexpr const char* kBadgeScanStep1 = "Đang quét 1/4 — Restart Manager";
constexpr const char* kBadgeScanStep2 = "Đang quét 2/4 — Module đã nạp";
constexpr const char* kBadgeScanStep3 = "Đang quét 3/4 — Handle hệ thống";
constexpr const char* kBadgeScanStep4 = "Đang quét 4/4 — Vùng nhớ ánh xạ";
constexpr const char* kBadgeLockedByN = "Bị khóa bởi %zu tiến trình";
constexpr const char* kBadgeLockedUnknown = "Bị khóa — chưa rõ tiến trình";
constexpr const char* kBadgeFree = "Không bị khóa";
constexpr const char* kBadgeNotScanned = "Chưa quét";
constexpr const char* kBadgeBusy = "Đang xử lý...";
constexpr const char* kBadgeNItemsReady = "%d mục sẵn sàng";
constexpr const char* kStatusNProcHolding = "%zu tiến trình đang giữ tệp";

// ---- Hop thoai nang quyen SYSTEM ----
constexpr const char* kDlgSystemTitle = "Chạy với quyền SYSTEM";
constexpr const char* kDlgSystemBody =
    "MoKhoaTep sẽ khởi chạy lại chính nó dưới quyền NT AUTHORITY\\SYSTEM — "
    "quyền cao nhất trên Windows.\n\n"
    "Khi đó có thể xem và kết thúc cả những tiến trình hệ thống mà "
    "quyền Administrator không đụng tới được.\n\n"
    "Cửa sổ hiện tại sẽ tự đóng. Tiếp tục?";
constexpr const char* kDlgSystemFailTitle = "Không nâng được quyền";
constexpr const char* kDlgSystemFailBody =
    "Không nâng được quyền lên SYSTEM.\n\n"
    "Nguyên nhân thường gặp:\n"
    "• Phần mềm diệt vi-rút chặn thao tác sao chép token.\n"
    "• Chính sách bảo mật của máy không cho phép.\n"
    "• Chưa chạy với quyền Administrator.\n\n"
    "Hãy mở bảng Nhật ký bên dưới để xem lý do cụ thể.";

}  // namespace mkt::L

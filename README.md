# MoKhoaTep — Công cụ mở khóa tệp trên Windows

> Phần mềm Windows cho phép **mở khóa** các tệp đang bị khóa bởi tiến trình khác,
> sau đó **xóa / đổi tên / di chuyển / sao chép** hoặc **đóng cưỡng bức handle**.

---

## ✨ Tính năng

- 🔍 **Phát hiện** tiến trình đang giữ khóa file/thư mục bằng:
  1. **Restart Manager API** (cách "êm ái" — chính Windows Explorer/Office dùng).
  2. **NtQuerySystemInformation + DuplicateHandle(DUPLICATE_CLOSE_SOURCE)**
     (cách "mạnh tay" giống Unlocker / IObit Unlocker / LockHunter).
- 🔓 **Mở khóa 3 tầng (fallback chain)**:
  1. RmShutdown (yêu cầu tiến trình đóng file).
  2. Force-close handle (đóng cưỡng bức handle trong tiến trình khác).
  3. `MoveFileEx(MOVEFILE_DELAY_UNTIL_REBOOT)` (xóa sau khi khởi động lại).
- ⚙️ **Hành động** trên file:
  - Mở khóa (giữ file)
  - Xóa
  - **Shred** (ghi đè ngẫu nhiên rồi xóa — không phục hồi được)
  - Đổi tên / Di chuyển / Sao chép
  - Đặt lịch xóa khi reboot
  - Kết thúc tiến trình giữ khóa
  - Đóng từng handle cụ thể
- 🖱️ **Tích hợp Windows Explorer**: right-click file → "Mở khóa với MoKhoaTep".
- 🪣 **Kéo-thả** file/thư mục vào cửa sổ.
- 🛡️ **Nâng quyền SYSTEM**: menu *"Chạy với quyền SYSTEM"* cài service tạm để khởi động lại MoKhoaTep dưới `NT AUTHORITY\SYSTEM` — cần thiết để **kill các tiến trình malware/driver chạy dưới SYSTEM** mà Administrator thường không kill được.
- 📝 **Log đầy đủ** ra `%LOCALAPPDATA%\MoKhoaTep\log.txt` + Log Panel trong UI.

- 🇻🇳 **Giao diện tiếng Việt** (dùng font Segoe UI có sẵn trong Windows, đầy đủ dấu).
- 🪶 **Nhỏ gọn**: file `.exe` ~900 KB, không cần runtime (link static MSVC).

---

## 📷 Kiến trúc

```
┌─────────────────────────────────────────────────────────────┐
│ MoKhoaTep.exe (Win32 GUI, requireAdministrator)             │
│                                                             │
│  ┌─────────────────────────┐   ┌─────────────────────────┐  │
│  │  UI (Dear ImGui + DX11) │   │  Core (Win32 / Nt API)  │  │
│  │                         │   │                         │  │
│  │  • MainWindow           │   │  • LockScanner          │  │
│  │  • LogPanel             │◄──┤  • HandleCloser         │  │
│  │  • ConfirmDialog        │   │  • FileOperations       │  │
│  │  • DragDrop             │   │  • ProcessUtil          │  │
│  │  • ShellContextMenu     │   │  • Privileges / NtApi   │  │
│  └─────────────────────────┘   └─────────────────────────┘  │
└─────────────────────────────────────────────────────────────┘
```

---

## 🛠️ Cài đặt môi trường phát triển

### 1. Yêu cầu hệ thống

- **Windows 10 / 11** (64-bit)
- **Visual Studio 2022** (Community / Build Tools đều được) với workload **"Desktop development with C++"**.
  - Trong Visual Studio Installer, bật:
    - ✅ `MSVC v143 - VS 2022 C++ x64/x86 build tools`
    - ✅ `Windows 10/11 SDK` (mới nhất, ≥ 10.0.19041)
    - ✅ `C++ CMake tools for Windows` (đã bao gồm CMake)
- **Git** (để FetchContent tải Dear ImGui).
- Kết nối Internet ở lần build đầu (để clone ImGui ~v1.91.5-docking).

> **Mẹo:** Nếu chỉ muốn build mà không cần IDE đầy đủ, cài
> [**Build Tools for Visual Studio 2022**](https://visualstudio.microsoft.com/visual-cpp-build-tools/)
> + Windows SDK là đủ.

### 2. Tải mã nguồn

```powershell
git clone <repo-url> MoKhoaTep
cd MoKhoaTep
```

(Hoặc giải nén zip vào `D:\DuAn\CongCu\MoKhoaTep` rồi `cd` vào đó.)

---

## 🏗️ Build

### Cách 1 — Dòng lệnh (khuyến nghị)

Mở **"Developer PowerShell for VS 2022"** (hoặc `x64 Native Tools Command Prompt`), `cd` vào thư mục dự án rồi:

```powershell
# Sinh project Visual Studio
cmake -S . -B build -G "Visual Studio 17 2022" -A x64

# Build Release
cmake --build build --config Release --parallel
```

File output: `build\bin\Release\MoKhoaTep.exe` (~ 900 KB, standalone).

> Lần đầu build có thể mất 1–2 phút vì CMake clone Dear ImGui từ GitHub về thư mục `external/imgui/`.

### Cách 2 — Mở bằng Visual Studio

1. Mở Visual Studio 2022 → **Open a local folder** → chọn thư mục `MoKhoaTep`.
2. VS sẽ tự nhận diện CMakeLists.txt và cấu hình.
3. Chọn **`Release / x64`**, target **`MoKhoaTep.exe`**.
4. Build (`Ctrl+Shift+B`).

### Cách 3 — VS Code

1. Cài extension **C/C++** và **CMake Tools** của Microsoft.
2. Mở thư mục → Khi được hỏi compiler, chọn **`Visual Studio Community/Build Tools 2022 - amd64`**.
3. Nhấn **CMake: Configure** → **CMake: Build** (status bar dưới cùng).

### Tham số build hữu ích

| Tham số | Ý nghĩa |
|---|---|
| `-DCMAKE_BUILD_TYPE=Debug` | Build có debug info (chỉ với generator 1-config) |
| `--config Debug` | Build Debug khi dùng VS generator |
| `-DIMGUI_TAG=v1.91.5-docking` | Đổi tag Dear ImGui khác |

### Build sạch

```powershell
Remove-Item -Recurse -Force build, external   # PowerShell
# hoac
rmdir /s /q build external                    # cmd
```

---

## 🚀 Cách sử dụng

### Chạy lần đầu

Vì manifest yêu cầu **`requireAdministrator`**, khi bạn double-click `MoKhoaTep.exe`,
Windows sẽ hiển thị UAC prompt (icon shield). **Bấm Yes** để cho phép.

Lý do cần Administrator:
- Để bật `SeDebugPrivilege` — mở handle các tiến trình khác.
- Để force-close handle trong các tiến trình system / Office / Antivirus.

### Giao diện chính

```
┌───────────────────────────────────────────────────┐
│ Tep   Cai dat   Tro giup                          │ <-- menu
├───────────────────────────────────────────────────┤
│                                                   │
│     [   Keo tha tep / thu muc vao day   ]         │ <-- drop zone
│       [Chon tep...]  [Chon thu muc...]            │
│                                                   │
├───────────────────────────────────────────────────┤
│ Tep dich: C:\path\to\file.txt                     │ <-- file đã chọn
│ [Quet] [Doi tep...] [Mo thu muc cha]              │
├───────────────────────────────────────────────────┤
│ PID  | Tien trinh   | Duong dan | User | ... |    │ <-- bảng tiến trình
│ 1234 | notepad.exe  | C:\...    | DESK\Admin | Kill │
├───────────────────────────────────────────────────┤
│ [Mo khoa] [Xoa] [Shred] [Doi ten] [Di chuyen]…   │ <-- hành động
├───────────────────────────────────────────────────┤
│ Nhat ky                                           │ <-- log panel
│ [10:30:01] [INFO ] Da chon: C:\...                │
└───────────────────────────────────────────────────┘
```

### Quy trình thông thường

1. **Kéo file vào** cửa sổ, hoặc **bấm "Chọn tệp..."**, hoặc chạy `MoKhoaTep.exe "C:\path\to\file"` từ dòng lệnh.
2. Phần mềm tự động **quét** các tiến trình đang giữ file → hiển thị trong bảng.
3. Bấm **"Mở khóa"** để nhả khóa, hoặc bấm thẳng **"Xóa"** / **"Đổi tên..."** v.v.
   - Nếu thao tác thất bại, MoKhoaTep tự động chuyển sang tầng sâu hơn (force-close handle → delay-until-reboot).
4. Nếu thao tác cần khởi động lại Windows, một thông báo sẽ xuất hiện.

### Đăng ký menu chuột phải

- Menu **Cài đặt → "Đăng ký menu chuột phải"**.
- Sau đó, trong Windows Explorer right-click bất kỳ file/thư mục → chọn **"Mở khóa với MoKhoaTep"** → cửa sổ MoKhoaTep mở ra với file đó đã được chọn sẵn.
- Để gỡ: menu **Cài đặt → "Gỡ menu chuột phải"**.

Hoặc qua dòng lệnh (silent):
```powershell
MoKhoaTep.exe /register /silent
MoKhoaTep.exe /unregister /silent
```

### Xem log

- Menu **Cài đặt → "Mở file log"** (mở bằng Notepad).
- Hoặc trực tiếp: `%LOCALAPPDATA%\MoKhoaTep\log.txt`.

### Nâng quyền lên SYSTEM (để kill malware)

Một số phần mềm độc hại (rootkit, ransomware) chạy dưới `NT AUTHORITY\SYSTEM` —
quyền Administrator của user **không thể kill** chúng. MoKhoaTep cung cấp tính
năng tự nâng quyền:

1. Mở menu **Cài đặt → "Chạy với quyền SYSTEM (để kill malware)"**.
2. Bấm **Có** ở dialog xác nhận.
3. MoKhoaTep sẽ:
   - Cài tạm 1 Windows Service tên `MoKhoaTepElevator` chạy dưới `LocalSystem`.
   - Service spawn lại `MoKhoaTep.exe` dưới quyền SYSTEM, hiển thị trong session
     interactive của bạn (clone token của `winlogon.exe`).
   - Service tự xoá sau khi xong; instance cũ tự thoát.
4. Cửa sổ MoKhoaTep mới sẽ có menu hiển thị `"Đang chạy dưới quyền NT AUTHORITY\SYSTEM"` (mờ).
5. Từ đó, **Kết thúc tiến trình** và **Đóng handle** sẽ hoạt động với tất cả
   tiến trình kể cả các process system.

> **⚠️ Lưu ý quan trọng**: chạy MoKhoaTep dưới SYSTEM cực kỳ nguy hiểm —
> không thao tác với các tiến trình quan trọng như `csrss.exe`, `lsass.exe`,
> `wininit.exe`, `services.exe`. Kill nhầm chúng có thể gây **BSOD** hoặc
> Windows mất ổn định.


---

## 🧪 Kiểm thử nhanh

```powershell
# 1) Tạo file test va mo bang notepad de tao "khoa"
echo "test" > C:\temp\locked.txt
notepad C:\temp\locked.txt    # de cua so mo

# 2) Trong MoKhoaTep, mo file C:\temp\locked.txt
#    -> Ban se thay notepad.exe trong bang.
#    -> Bam "Xoa" -> MoKhoaTep se dong notepad va xoa file.
```

---

## ⚠️ Cảnh báo

- **Force-close handle** trong tiến trình khác có thể khiến tiến trình đó bị crash hoặc treo. Hãy chắc chắn bạn hiểu mình đang làm gì.
- **Không bao giờ** force-close handle trong các tiến trình system quan trọng (`csrss.exe`, `lsass.exe`, `wininit.exe` …). MoKhoaTep đã tự skip PID 0/4 nhưng các tiến trình system khác vẫn nguy hiểm.
- **Shred** không khôi phục được — dùng cẩn thận với SSD (TRIM có thể đã xóa nội dung trước đó).

---

## 🧩 Cấu trúc mã nguồn

```
MoKhoaTep/
├── CMakeLists.txt
├── cmake/FetchImGui.cmake          # Tai Dear ImGui qua FetchContent
├── resources/
│   ├── app.manifest                # requireAdministrator, DPI aware
│   └── app.rc                      # Manifest + version info
├── src/
│   ├── main.cpp                    # WinMain entry
│   ├── app/
│   │   ├── App.{h,cpp}             # Vong doi ung dung, D3D11+ImGui
│   │   ├── Theme.{h,cpp}           # Style ImGui + font Segoe UI
│   │   └── Localization.h          # Chuoi tieng Viet
│   ├── ui/
│   │   ├── MainWindow.{h,cpp}      # Cua so chinh
│   │   ├── LogPanel.{h,cpp}
│   │   └── ConfirmDialog.{h,cpp}
│   ├── core/
│   │   ├── LockScanner.{h,cpp}     # RM + handle scan + module scan + mapped section
│   │   ├── HandleCloser.{h,cpp}    # DuplicateHandle(CLOSE_SOURCE)
│   │   ├── FileOperations.{h,cpp}  # Delete/Rename/Move/Copy/Shred
│   │   ├── ProcessUtil.{h,cpp}     # Kill, image path, user name
│   │   ├── NtApi.{h,cpp}           # Load ntdll dong
│   │   ├── Privileges.{h,cpp}      # SeDebugPrivilege etc.
│   │   ├── PathUtil.{h,cpp}        # NT path <-> DOS path
│   │   └── FileLockInfo.h
│   ├── integration/
│   │   ├── DragDrop.{h,cpp}        # IDropTarget COM + bo chan UIPI
│   │   ├── CommandLine.{h,cpp}
│   │   └── ShellContextMenu.{h,cpp}
│   └── util/
│       ├── Logger.{h,cpp}
│       ├── StringConv.{h,cpp}      # UTF-8 <-> UTF-16
│       └── ScopeGuard.h
└── external/                       # Tu dong tao boi FetchContent
    └── imgui/
```

---

## ❓ Sự cố thường gặp

### `error LNK1123: failure during conversion to COFF`
Conflict giữa manifest từ `app.rc` và manifest mặc định của MSVC.
CMakeLists.txt đã có `target_link_options(MoKhoaTep PRIVATE /MANIFEST:NO)` — nếu vẫn lỗi,
xoá `build/` rồi configure lại.

### `Khong load duoc ntdll.dll` / handle scan không tìm thấy gì
- Chạy lại với quyền Administrator.
- Kiểm tra log `%LOCALAPPDATA%\MoKhoaTep\log.txt`.

### Báo "Khong tim thay tien trinh nao dang giu tep" nhưng file vẫn không ghi được

Đây là ca **DLL/EXE đang được nạp** (rất phổ biến khi build .NET và gặp `MSB3021`).

Khi Windows loader nạp một assembly, nó mở file → tạo **image section object** → **đóng file
handle**. Kết quả: trong bảng handle hệ thống **không còn file handle nào** trỏ tới tệp,
nhưng tệp vẫn bị khoá bởi section. Cả Restart Manager lẫn `NtQuerySystemInformation` đều mù
với trường hợp này.

MoKhoaTep xử lý bằng **module scan** (`EnumProcessModulesEx`) và **mapped section scan**
(`NtQueryVirtualMemory`). Trong bảng kết quả, nguồn sẽ hiện là `Module da nap` hoặc
`Vung nho anh xa`.

**Quan trọng:** với hai nguồn này **không tồn tại handle nào để đóng** — nút "Dong handle"
sẽ bị ẩn (thay bằng dấu `(?)` có giải thích). Cách duy nhất là **kết thúc tiến trình**.

### Chọn nhầm bản sao của tệp

Với lỗi `MSB3021`, MSBuild báo **hai** đường dẫn: tệp nguồn và tệp **đích**. Tệp bị khoá là
tệp **đích** (vế "cannot access the file ..."). Nếu bạn quét nhầm tệp nguồn, MoKhoaTep sẽ báo
"tệp không bị khoá" kèm bảng **gợi ý** các tiến trình đang dùng tệp **cùng tên ở đường dẫn
khác** — bấm vào một dòng để chuyển sang quét đúng tệp đó.

### Kiểm chứng bằng dòng lệnh (không cần GUI)

```powershell
cmake -S . -B build -DMKT_BUILD_TESTS=ON
cmake --build build --config Release --target MoKhoaTepScanCli
.\build\bin\Release\MoKhoaTepScanCli.exe "D:\duong\dan\den\tep.dll"
```

Công cụ này chạy lần lượt cả 4 cơ chế quét, in thời gian từng bước và kết quả kiểm chứng
`CreateFileW(share=0)` — rất hữu ích để xác định chính xác cơ chế nào bắt được thủ phạm.

### Kéo-thả tệp vào cửa sổ không có tác dụng

MoKhoaTep chạy `requireAdministrator` (integrity level **High**), còn Explorer chạy ở
integrity **Medium**. Cơ chế **UIPI** của Windows chặn mọi message từ tiến trình integrity
thấp sang tiến trình integrity cao — nên `RegisterDragDrop` tuy thành công nhưng thao tác
kéo-thả **im lặng không hoạt động**.

Quan trọng: **`ChangeWindowMessageFilterEx` một mình là KHÔNG đủ.** Windows có hai cơ chế
kéo-thả, và chỉ một cơ chế hoạt động được với tiến trình elevated:

| Cơ chế | API | Elevated? | Ghi chú |
|---|---|---|---|
| OLE drag-drop | `RegisterDragDrop` + `IDropTarget` | **Không** | Dùng COM marshalling qua RPC. UIPI chặn ở tầng COM, `RegisterDragDrop` vẫn trả `S_OK` nhưng drop không bao giờ xảy ra |
| Shell drag-drop | `DragAcceptFiles` + `WM_DROPFILES` | **Có** | Chỉ là window message thuần tuý |

`DragDrop.cpp` tự phát hiện elevated (`GetTokenInformation(TokenElevation)`) rồi chọn cơ chế
phù hợp: elevated → Shell, không elevated → OLE (để có hiệu ứng hover đầy đủ).

Song song đó vẫn gọi `ChangeWindowMessageFilterEx` để cho phép tường minh 3 message:

| Message | Giá trị | Vai trò |
|---|---|---|
| `WM_DROPFILES` | `0x0233` | Thông báo có tệp được thả |
| `WM_COPYDATA` | `0x004A` | Truyền dữ liệu giữa tiến trình |
| `WM_COPYGLOBALDATA` | `0x0049` | Mang khối `HGLOBAL` của `CF_HDROP` (không có tên trong SDK) |

Nếu vẫn không được, kiểm tra log — sẽ có dòng
`UIPI: chi bo chan duoc N/3 message` hoặc `Keo-tha da san sang: ...`.

### `RmStartSession that bai`
- Có thể do Restart Manager service bị tắt. Vào `services.msc` → bật "Restart Manager".
- Hoặc bỏ qua RM, MoKhoaTep sẽ tự chuyển sang handle scan.

### File vẫn không xóa được
- Xem log để biết tầng nào đã thử.
- Nếu file nằm trên ổ đĩa hệ thống và đang được driver/kernel mở,
  cách duy nhất là dùng tính năng **"Lịch xóa khi khởi động lại"**.

### Build chậm lần đầu
FetchContent đang clone Dear ImGui (~10 MB). Chỉ lần đầu, các lần sau cache `external/imgui/` tái sử dụng.

### Nếu không cài được VS 2022 Community
- Có thể dùng [**Build Tools 2022**](https://aka.ms/vs/17/release/vs_BuildTools.exe) (chỉ command-line, không cần IDE).
- Hoặc MinGW-w64 — nhưng cần sửa CMakeLists.txt (bỏ `/W4 /utf-8 /permissive-`, thay `_MT` runtime).

---

## 👤 Tác giả

**Nguyễn Ngọc Thanh** — 📞 **0944 000 980**

## 🛡️ Giấy phép

MIT (hoặc tự thay đổi theo ý bạn).

## 🙏 Cảm ơn

- [Dear ImGui](https://github.com/ocornut/imgui) — UI framework
- Microsoft Windows API documentation
- Cảm hứng từ [Unlocker](https://en.wikipedia.org/wiki/IObit_Unlocker), [LockHunter](https://lockhunter.com/), [Handle](https://learn.microsoft.com/sysinternals/downloads/handle) (Sysinternals).

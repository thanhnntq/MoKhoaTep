// PathUtil.h - Chuan hoa va so sanh duong dan Windows.
// Quan trong: handle file trong NT thuong tro toi NT object path nhu
//   "\Device\HarddiskVolume3\Users\Foo\bar.txt"
// trong khi user thay duong dan DOS "C:\Users\Foo\bar.txt".
// Module nay cung cap chuyen doi va so sanh.
#pragma once

#include <string>
#include <string_view>
#include <vector>
#include <cstdint>

namespace mkt {

// Dinh danh duy nhat cua 1 file tren dia (volume serial + file index).
// So sanh bang identity dang tin cay hon so sanh chuoi: bat duoc ca hard link,
// junction, symlink, 8.3 short name va cac dang duong dan khac nhau cua cung 1 file.
struct FileIdentity {
    uint32_t volumeSerial = 0;
    uint64_t fileIndex = 0;
    bool valid = false;

    bool operator==(const FileIdentity& o) const {
        return valid && o.valid && volumeSerial == o.volumeSerial && fileIndex == o.fileIndex;
    }
    bool operator!=(const FileIdentity& o) const { return !(*this == o); }
};

// Lay identity tu 1 HANDLE da mo. Tra ve identity.valid=false neu that bai.
FileIdentity GetFileIdentityFromHandle(void* hFile);

// Mo file theo duong dan (share full, FILE_READ_ATTRIBUTES) roi lay identity.
FileIdentity GetFileIdentity(std::wstring_view path);

// True neu tep dang bi khoa that su: thu mo voi share=0 (khong chia se).
// Day la phep thu THAT, khac voi viec chi dua vao ket qua quet.
bool IsFileActuallyLocked(std::wstring_view path);

// Chuan hoa duong dan DOS: tuyet doi hoa, them "\\?\" neu can, lower-case.
// Tra ve chuoi rong neu loi.
std::wstring NormalizeDosPath(std::wstring_view path);

// Lay duong dan "final" (resolve symlink, junction) qua GetFinalPathNameByHandleW.
// Tra ve dang "\\?\C:\..." hoac "" neu loi.
std::wstring GetFinalPathFromHandle(void* hFile);

// Mo file de query (FILE_READ_ATTRIBUTES, share full). Tra ve INVALID_HANDLE_VALUE neu loi.
void* OpenForQuery(std::wstring_view path);

// Chuyen NT path "\Device\HarddiskVolumeX\..." -> "C:\..." (dang chuan DOS).
// Tra ve "" neu khong map duoc.
std::wstring NtPathToDos(std::wstring_view ntPath);

// Tao 1 bang cache map "\Device\HarddiskVolumeX" -> "X:". Goi noi bo, public cho test.
void RefreshDeviceMap();

// So sanh hai path da chuan hoa (lower ASCII). True neu cung 1 file.
bool SamePath(std::wstring_view a, std::wstring_view b);

// Kiem tra path co ton tai khong (file hoac thu muc).
bool PathExists(std::wstring_view path);

// True neu la thu muc.
bool IsDirectory(std::wstring_view path);

// Lay phan file name (sau dau \ cuoi cung).
std::wstring FileNameOf(std::wstring_view path);

// Lay thu muc cha.
std::wstring ParentDirOf(std::wstring_view path);

// Lay duong dan tuyet doi tu argv (resolve \\?\).
std::wstring AbsolutePath(std::wstring_view path);

}  // namespace mkt

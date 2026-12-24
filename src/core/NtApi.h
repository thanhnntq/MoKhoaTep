// NtApi.h - Khai bao toi thieu cua ntdll de duyet handle he thong.
//           Cac symbol nay khong co trong Windows SDK public; ta load dong tu ntdll.dll.
#pragma once

#include <windows.h>
#include <winternl.h>  // NTSTATUS, UNICODE_STRING (declarations)

// NTSTATUS la LONG (tu ntdef.h). Neu chua co, dinh nghia tam.
#ifndef NTSTATUS
typedef LONG NTSTATUS;
#endif

namespace mkt {

// ---- NTSTATUS thuong gap ----
#ifndef STATUS_SUCCESS
#define STATUS_SUCCESS                  ((NTSTATUS)0x00000000L)
#endif
#ifndef STATUS_INFO_LENGTH_MISMATCH
#define STATUS_INFO_LENGTH_MISMATCH     ((NTSTATUS)0xC0000004L)
#endif
#ifndef STATUS_BUFFER_OVERFLOW
#define STATUS_BUFFER_OVERFLOW          ((NTSTATUS)0x80000005L)
#endif
#ifndef STATUS_BUFFER_TOO_SMALL
#define STATUS_BUFFER_TOO_SMALL         ((NTSTATUS)0xC0000023L)
#endif

// ---- SYSTEM_INFORMATION_CLASS (chi nhung gia tri can dung) ----
#define MKT_SystemHandleInformation       0x10
#define MKT_SystemExtendedHandleInformation 0x40

// ---- OBJECT_INFORMATION_CLASS ----
#define MKT_ObjectNameInformation         0x01
#define MKT_ObjectTypeInformation         0x02

// ---- MEMORY_INFORMATION_CLASS ----
// MemorySectionName tra ve NT path cua file dang duoc anh xa vao vung nho.
#define MKT_MemorySectionName             0x02

// Phien ban "co dien" cho NtQuerySystemInformation(SystemHandleInformation)
struct SYSTEM_HANDLE_ENTRY {
    ULONG  ProcessId;          // PID dang giu handle
    BYTE   ObjectTypeNumber;   // Index trong bang object type
    BYTE   Flags;
    USHORT Handle;             // Value cua handle trong process do
    PVOID  Object;             // Pointer kernel object
    ACCESS_MASK GrantedAccess;
};

struct SYSTEM_HANDLE_INFORMATION {
    ULONG NumberOfHandles;
    SYSTEM_HANDLE_ENTRY Handles[1];
};

// Phien ban "extended" - co them UniqueProcessId la ULONG_PTR, day du hon.
struct SYSTEM_HANDLE_TABLE_ENTRY_INFO_EX {
    PVOID  Object;
    ULONG_PTR UniqueProcessId;
    ULONG_PTR HandleValue;
    ULONG  GrantedAccess;
    USHORT CreatorBackTraceIndex;
    USHORT ObjectTypeIndex;
    ULONG  HandleAttributes;
    ULONG  Reserved;
};

struct SYSTEM_HANDLE_INFORMATION_EX {
    ULONG_PTR NumberOfHandles;
    ULONG_PTR Reserved;
    SYSTEM_HANDLE_TABLE_ENTRY_INFO_EX Handles[1];
};

// Cau truc UNICODE_STRING giong ntdll
typedef struct _MKT_UNICODE_STRING {
    USHORT Length;
    USHORT MaximumLength;
    PWSTR  Buffer;
} MKT_UNICODE_STRING;

struct OBJECT_NAME_INFORMATION {
    MKT_UNICODE_STRING Name;
};

struct OBJECT_TYPE_INFORMATION {
    MKT_UNICODE_STRING TypeName;
    // Co them rat nhieu field, nhung ta chi can TypeName.
};

// Function pointer types
using PFN_NtQuerySystemInformation =
    NTSTATUS(NTAPI*)(ULONG SystemInformationClass, PVOID SystemInformation,
                     ULONG SystemInformationLength, PULONG ReturnLength);

using PFN_NtQueryObject =
    NTSTATUS(NTAPI*)(HANDLE Handle, ULONG ObjectInformationClass, PVOID ObjectInformation,
                     ULONG ObjectInformationLength, PULONG ReturnLength);

using PFN_NtDuplicateObject =
    NTSTATUS(NTAPI*)(HANDLE SourceProcessHandle, HANDLE SourceHandle,
                     HANDLE TargetProcessHandle, PHANDLE TargetHandle,
                     ACCESS_MASK DesiredAccess, ULONG HandleAttributes, ULONG Options);

using PFN_RtlNtStatusToDosError = ULONG(NTAPI*)(NTSTATUS Status);

// NtQueryVirtualMemory(MemorySectionName) - lay ten file dang map vao 1 dia chi.
// Bat duoc ca file duoc anh xa bang CreateFileMapping ma khong con file handle.
using PFN_NtQueryVirtualMemory =
    NTSTATUS(NTAPI*)(HANDLE ProcessHandle, PVOID BaseAddress, ULONG MemoryInformationClass,
                     PVOID MemoryInformation, SIZE_T MemoryInformationLength,
                     PSIZE_T ReturnLength);

// Lop wrapper load ntdll
class NtApi {
public:
    static NtApi& Instance();

    // True neu da load thanh cong tat ca symbol can.
    bool Load();
    bool Ready() const { return ready_; }

    PFN_NtQuerySystemInformation NtQuerySystemInformation = nullptr;
    PFN_NtQueryObject            NtQueryObject = nullptr;
    PFN_NtDuplicateObject        NtDuplicateObject = nullptr;
    PFN_RtlNtStatusToDosError    RtlNtStatusToDosError = nullptr;
    PFN_NtQueryVirtualMemory     NtQueryVirtualMemory = nullptr;

private:
    NtApi() = default;
    bool ready_ = false;
    HMODULE ntdll_ = nullptr;
};

}  // namespace mkt

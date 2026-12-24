// UiKit.h - Bo widget dung chung de giao dien nhat quan va chuyen nghiep.
// Muc tieu: gom cac "mau" lap di lap lai (the/card, nhan trang thai, hang thong tin,
// nut co icon) vao 1 noi, thay vi rai rac PushStyleColor/PopStyleColor khap MainWindow.
#pragma once

#include <imgui.h>

namespace mkt::ui {

// ---- Bang mau ngu nghia -------------------------------------------------------------------
// Dung ten theo Y NGHIA (success/warning/danger) thay vi mau cu the, de doi theme 1 cho.
namespace Col {
inline constexpr ImVec4 kSuccess   = ImVec4(0.38f, 0.82f, 0.52f, 1.00f);
inline constexpr ImVec4 kWarning   = ImVec4(0.98f, 0.75f, 0.30f, 1.00f);
inline constexpr ImVec4 kDanger    = ImVec4(0.96f, 0.45f, 0.45f, 1.00f);
inline constexpr ImVec4 kInfo      = ImVec4(0.45f, 0.72f, 0.98f, 1.00f);
inline constexpr ImVec4 kMuted     = ImVec4(0.58f, 0.60f, 0.66f, 1.00f);
inline constexpr ImVec4 kAccent    = ImVec4(0.30f, 0.60f, 0.95f, 1.00f);

// Nen mo cho cac vung nhan manh
inline constexpr ImVec4 kSuccessBg = ImVec4(0.13f, 0.28f, 0.19f, 1.00f);
inline constexpr ImVec4 kWarningBg = ImVec4(0.30f, 0.24f, 0.09f, 1.00f);
inline constexpr ImVec4 kDangerBg  = ImVec4(0.30f, 0.15f, 0.15f, 1.00f);
inline constexpr ImVec4 kInfoBg    = ImVec4(0.12f, 0.20f, 0.30f, 1.00f);
inline constexpr ImVec4 kCardBg    = ImVec4(0.145f, 0.152f, 0.170f, 1.00f);
}  // namespace Col

// ---- Ti le DPI ------------------------------------------------------------------------------
// Doi 1 kich thuoc viet tay (tinh theo 96 DPI) sang pixel that cua man hinh hien tai.
// MOI hang so pixel trong code ve deu phai di qua ham nay, neu khong tren man 150%/200%
// khoang cach se be lai tuong doi so voi chu -> bo cuc chat chi va de bi cat.
float Scaled(float px96);

// ---- The (card): khoi noi dung co nen + vien bo goc ---------------------------------------
// Dung cap: BeginCard(...) / EndCard(). Tra ve true neu than the duoc ve.
bool BeginCard(const char* id, float height = 0.0f, const ImVec4* bg = nullptr,
               const ImVec4* border = nullptr, float borderSize = 1.0f);
void EndCard();

// ---- Nhan trang thai (pill/badge) ----------------------------------------------------------
// Ve 1 nhan bo tron mau nen mo + chu dam mau tuong ung. Dung cho cot "Nguon".
void Badge(const char* text, const ImVec4& color);

// ---- Tieu de muc ---------------------------------------------------------------------------
// Chu in dam mau nhat + duong ke mo ben duoi -> phan tach cac vung ro rang.
void SectionHeader(const char* text);

// Chieu cao ma SectionHeader() se chiem (ke ca khoang cach sau no).
// Dung khi can chia truoc khong gian cho phan noi dung ben duoi.
float SectionHeaderHeight();

// ---- Dong thong bao co mau (callout) -------------------------------------------------------
// Khoi thong bao co dai mau ben trai, dung cho trang thai "tep bi khoa"/"khong bi khoa".
void Callout(const char* text, const ImVec4& accent, const ImVec4& bg);

// Chieu cao ma Callout(text) se chiem (da tinh ca xuong dong khi chu dai).
// Phai goi o dung cho se ve, vi phu thuoc chieu rong con lai.
float CalloutHeight(const char* text);

// ---- Tien ich -------------------------------------------------------------------------------
// Chu mo dan, dung cho ghi chu phu.
void TextMuted(const char* fmt, ...);

// Hien tooltip khi hover item vua ve (bao gom ca truong hop text bi cat).
void TooltipIfHovered(const char* text);

// Ve text bi cat bot o giua neu vuot qua maxWidth, giu phan dau va duoi.
// Vd: "D:\\rat\\dai\\...\\ten_tep.dll". Tra ve true neu da bi cat.
bool TextEllipsisMiddle(const char* text, float maxWidth);

// Nut co chieu rong tu tinh theo nhan, khong bao gio cat chu.
bool AutoButton(const char* label, const ImVec4* tint = nullptr);

// Khoang cach dung nho.
// Tham so tinh theo 96 DPI, ham tu nhan ti le man hinh.
void VSpace(float px96 = 6.0f);

// Chieu cao thuc te ma VSpace(px96) chiem (gom ca ItemSpacing sau no).
float VSpaceHeight(float px96 = 6.0f);

}  // namespace mkt::ui

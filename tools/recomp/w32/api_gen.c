/* DIHASILKAN oleh gen_api.py dari w32/api_*.c -- jangan disunting. */
#include "api.h"
#ifdef W32_REF
#define P(f) (void *)(f)
API void * c__errno(void);
API i32 c_isdigit(i32);
API i32 c_isspace(i32);
API i32 c_isalpha(i32);
API i32 c_isalnum(i32);
API i32 c_isupper(i32);
API i32 c_islower(i32);
API i32 c_isxdigit(i32);
API i32 c_ispunct(i32);
API i32 c_iscntrl(i32);
API i32 c_isgraph(i32);
API i32 c_isprint(i32);
API i32 c_tolower(i32);
API i32 c_toupper(i32);
API u64 c_strlen(void *);
API i32 c_strcmp(void *, void *);
API i32 c_strcoll(void *, void *);
API i32 c__stricmp(void *, void *);
API i32 c__strnicmp(void *, void *, u64);
API u64 c_strcspn(void *, void *);
API u64 c_strspn(void *, void *);
API void * c_strpbrk(void *, void *);
API void * c_strncat(void *, void *, u64);
API void * c__strdup(void *);
API void * c_strtok(void *, void *);
API void * c_strtok_s(void *, void *, void *);
API i32 c_strcpy_s(void *, u64, void *);
API i32 c_strcat_s(void *, u64, void *);
API i32 c_strncpy_s(void *, u64, void *, u64);
API i32 c_strncat_s(void *, u64, void *, u64);
API u64 c_wcslen(void *);
API u64 c_wcsnlen(void *, u64);
API i32 c_wcscmp(void *, void *);
API i32 c_wcscoll(void *, void *);
API i32 c__wcsicmp(void *, void *);
API i32 c__wcsicoll(void *, void *);
API i32 c_wcscpy_s(void *, u64, void *);
API i32 c_wcscat_s(void *, u64, void *);
API i32 c_wcsncpy_s(void *, u64, void *, u64);
API void * c_wcsstr(void *, void *);
API i32 c_strtol(void *, void *, i32);
API u32 c_strtoul(void *, void *, i32);
API i64 c_strtoll(void *, void *, i32);
API u64 c_strtoull(void *, void *, i32);
API i64 c__strtoi64(void *, void *, i32);
API u64 c__strtoui64(void *, void *, i32);
API i32 c_wcstol(void *, void *, i32);
API i64 c__wtoi64(void *);
API i32 c_atoi(void *);
API f64 c_strtod(void *, void *);
API f64 c_atof(void *);
API i32 c__itoa_s(i32, void *, u64, i32);
API i32 c__itow_s(i32, void *, u64, i32);
API u64 c_mbstowcs(void *, void *, u64);
API i32 c_wcstombs_s(void *, void *, u64, void *, u64);
API i32 c__ecvt_s(void *, u64, f64, i32, void *, void *);
API void c_srand(u32);
API i32 c_rand(void);
API void c_qsort(void *, u64, u64, u64);
API void * c_bsearch_s(void *, void *, u64, u64, u64, void *);
API void * c_getenv(void *);
API i32 c_getenv_s(void *, void *, u64, void *);
API void * c_setlocale(i32, void *);
API i32 c____mb_cur_max_func(void);
API void * c_localeconv(void);
API void * c__create_locale(i32, void *);
API u64 f_CreateFileW(void *, u32, u32, void *, u32, u32, u64);
API u64 f_CreateFileA(void *, u32, u32, void *, u32, u32, u64);
API i32 f_ReadFile(u64, void *, u32, void *, void *);
API i32 f_WriteFile(u64, void *, u32, void *, void *);
API i32 f_SetFilePointerEx(u64, i64, void *, u32);
API u32 f_SetFilePointer(u64, i32, void *, u32);
API i32 f_GetFileSizeEx(u64, void *);
API u32 f_GetFileSize(u64, void *);
API u32 f_GetFileType(u64);
API i32 f_FlushFileBuffers(u64);
API i32 f_SetEndOfFile(u64);
API i32 f_GetFileInformationByHandleEx(u64, u32, void *, u32);
API u32 f_GetFileAttributesW(void *);
API u32 f_GetFileAttributesA(void *);
API i32 f_CreateDirectoryW(void *, void *);
API i32 f_CreateDirectoryA(void *, void *);
API i32 f_DeleteFileW(void *);
API i32 f_DeleteFileA(void *);
API i32 f_RemoveDirectoryW(void *);
API i32 f_MoveFileW(void *, void *);
API i32 f_MoveFileA(void *, void *);
API i32 f_CopyFileW(void *, void *, i32);
API u64 f_FindFirstFileW(void *, void *);
API u64 f_FindFirstFileA(void *, void *);
API i32 f_FindNextFileW(u64, void *);
API i32 f_FindClose(u64);
API u32 f_GetModuleFileNameA(u64, void *, u32);
API u64 f_CreateFileMappingA(u64, void *, u32, u32, u32, void *);
API void * f_MapViewOfFile(u64, u32, u32, u32, u64);
API i32 f_UnmapViewOfFile(void *);
API u32 f_GetPrivateProfileIntW(void *, void *, i32, void *);
API u32 f_GetPrivateProfileStringW(void *, void *, void *, void *, u32, void *);
API i32 f_WritePrivateProfileStringW(void *, void *, void *, void *);
API u32 k_GetCurrentDirectoryW(u32, void *);
API void * k_lstrcatW(void *, void *);
API void * k_GetCommandLineW(void);
API u64 k_GetTickCount64(void);
API i32 k_FileTimeToSystemTime(void *, void *);
API i32 k_SystemTimeToFileTime(void *, void *);
API void k_GetSystemTime(void *);
API i32 k_FileTimeToLocalFileTime(void *, void *);
API i32 k_LocalFileTimeToFileTime(void *, void *);
API u32 k_GetTimeZoneInformation(void *);
API i32 k_GetUserDefaultLocaleName(void *, i32);
API u32 k_LocaleNameToLCID(void *, u32);
API u32 k_GetSystemDefaultLCID(void);
API i32 k_MultiByteToWideChar(u32, u32, void *, i32, void *, i32);
API i32 k_WideCharToMultiByte(u32, u32, void *, i32, void *, i32, void *, void *);
API u32 k_ExpandEnvironmentStringsA(void *, void *, u32);
API u32 k_SetErrorMode(u32);
API i32 k_GetDiskFreeSpaceExW(void *, void *, void *, void *);
API i32 k_GlobalMemoryStatusEx(void *);
API void k_OutputDebugStringA(void *);
API u32 k_GetSystemDirectoryA(void *, u32);
API u64 k_GetModuleHandleA(void *);
API u64 k_LoadLibraryExA(void *, u64, u32);
API u64 k_LoadLibraryExW(void *, u64, u32);
API i32 k_FreeLibrary(u64);
API u64 k_VerSetConditionMask(u64, u32, u8);
API i32 k_VerifyVersionInfoA(void *, u32, u64);
API u64 k_GetStdHandle(u32);
API i32 k_PeekNamedPipe(u64, void *, u32, void *, void *, void *);
API u32 k_FormatMessageA(u32, void *, u32, u32, void *, u32, void *);
API u32 k_GetLastError(void);
API void k_SetLastError(u32);
API f64 m_sqrt(f64);
API f32 m_sqrtf(f32);
API f64 m_floor(f64);
API f32 m_floorf(f32);
API f64 m_ceil(f64);
API f64 m_fabs(f64);
API f64 m_fmod(f64, f64);
API f32 m_roundf(f32);
API f64 m_ldexp(f64, i32);
API f64 m_frexp(f64, void *);
API f64 m_modf(f64, void *);
API f32 m_modff(f32, void *);
API f64 m_sin(f64);
API f64 m_cos(f64);
API f64 m_tan(f64);
API f64 m_asin(f64);
API f64 m_acos(f64);
API f64 m_atan(f64);
API f64 m_atan2(f64, f64);
API f64 m_sinh(f64);
API f64 m_cosh(f64);
API f64 m_tanh(f64);
API f64 m_exp(f64);
API f64 m_log(f64);
API f64 m_log10(f64);
API f64 m_pow(f64, f64);
API f32 m_sinf(f32);
API f32 m_cosf(f32);
API f32 m_tanf(f32);
API f32 m_asinf(f32);
API f32 m_acosf(f32);
API f32 m_atanf(f32);
API f32 m_atan2f(f32, f32);
API f32 m_sinhf(f32);
API f32 m_coshf(f32);
API f32 m_tanhf(f32);
API f32 m_expf(f32);
API f32 m_logf(f32);
API f32 m_log10f(f32);
API f32 m_powf(f32, f32);
API i32 m__isnan(f64);
API i32 m__finite(f64);
API i16 m__dtest(void *);
API i64 t__time64(void *);
API i32 t_clock(void);
API f64 t__difftime64(i64, i64);
API i32 t__gmtime64_s(void *, void *);
API i32 t__localtime64_s(void *, void *);
API void * t__gmtime64(void *);
API void * t__localtime64(void *);
API i64 t__mkgmtime64(void *);
API i64 t__mktime64(void *);
API void t__ftime64(void *);
API u64 t_strftime(void *, u64, void *, void *);
API void v_std_exception_copy(void *, void *);
API void v_std_exception_destroy(void *);
API void v_std_type_info_destroy_list(void *);
const w32_api_bind_t W32_API_BIND[] = {
    { "api-ms-win-crt-runtime-l1-1-0", "_errno", P(c__errno) },
    { "api-ms-win-crt-string-l1-1-0", "isdigit", P(c_isdigit) },
    { "api-ms-win-crt-string-l1-1-0", "isspace", P(c_isspace) },
    { "api-ms-win-crt-string-l1-1-0", "isalpha", P(c_isalpha) },
    { "api-ms-win-crt-string-l1-1-0", "isalnum", P(c_isalnum) },
    { "api-ms-win-crt-string-l1-1-0", "isupper", P(c_isupper) },
    { "api-ms-win-crt-string-l1-1-0", "islower", P(c_islower) },
    { "api-ms-win-crt-string-l1-1-0", "isxdigit", P(c_isxdigit) },
    { "api-ms-win-crt-string-l1-1-0", "ispunct", P(c_ispunct) },
    { "api-ms-win-crt-string-l1-1-0", "iscntrl", P(c_iscntrl) },
    { "api-ms-win-crt-string-l1-1-0", "isgraph", P(c_isgraph) },
    { "api-ms-win-crt-string-l1-1-0", "isprint", P(c_isprint) },
    { "api-ms-win-crt-string-l1-1-0", "tolower", P(c_tolower) },
    { "api-ms-win-crt-string-l1-1-0", "toupper", P(c_toupper) },
    { "api-ms-win-crt-string-l1-1-0", "strlen", P(c_strlen) },
    { "api-ms-win-crt-string-l1-1-0", "strcmp", P(c_strcmp) },
    { "api-ms-win-crt-string-l1-1-0", "strcoll", P(c_strcoll) },
    { "api-ms-win-crt-string-l1-1-0", "_stricmp", P(c__stricmp) },
    { "api-ms-win-crt-string-l1-1-0", "_strnicmp", P(c__strnicmp) },
    { "api-ms-win-crt-string-l1-1-0", "strcspn", P(c_strcspn) },
    { "api-ms-win-crt-string-l1-1-0", "strspn", P(c_strspn) },
    { "api-ms-win-crt-string-l1-1-0", "strpbrk", P(c_strpbrk) },
    { "api-ms-win-crt-string-l1-1-0", "strncat", P(c_strncat) },
    { "api-ms-win-crt-string-l1-1-0", "_strdup", P(c__strdup) },
    { "api-ms-win-crt-string-l1-1-0", "strtok", P(c_strtok) },
    { "api-ms-win-crt-string-l1-1-0", "strtok_s", P(c_strtok_s) },
    { "api-ms-win-crt-string-l1-1-0", "strcpy_s", P(c_strcpy_s) },
    { "api-ms-win-crt-string-l1-1-0", "strcat_s", P(c_strcat_s) },
    { "api-ms-win-crt-string-l1-1-0", "strncpy_s", P(c_strncpy_s) },
    { "api-ms-win-crt-string-l1-1-0", "strncat_s", P(c_strncat_s) },
    { "api-ms-win-crt-string-l1-1-0", "wcslen", P(c_wcslen) },
    { "api-ms-win-crt-string-l1-1-0", "wcsnlen", P(c_wcsnlen) },
    { "api-ms-win-crt-string-l1-1-0", "wcscmp", P(c_wcscmp) },
    { "api-ms-win-crt-string-l1-1-0", "wcscoll", P(c_wcscoll) },
    { "api-ms-win-crt-string-l1-1-0", "_wcsicmp", P(c__wcsicmp) },
    { "api-ms-win-crt-string-l1-1-0", "_wcsicoll", P(c__wcsicoll) },
    { "api-ms-win-crt-string-l1-1-0", "wcscpy_s", P(c_wcscpy_s) },
    { "api-ms-win-crt-string-l1-1-0", "wcscat_s", P(c_wcscat_s) },
    { "api-ms-win-crt-string-l1-1-0", "wcsncpy_s", P(c_wcsncpy_s) },
    { "VCRUNTIME140", "wcsstr", P(c_wcsstr) },
    { "api-ms-win-crt-convert-l1-1-0", "strtol", P(c_strtol) },
    { "api-ms-win-crt-convert-l1-1-0", "strtoul", P(c_strtoul) },
    { "api-ms-win-crt-convert-l1-1-0", "strtoll", P(c_strtoll) },
    { "api-ms-win-crt-convert-l1-1-0", "strtoull", P(c_strtoull) },
    { "api-ms-win-crt-convert-l1-1-0", "_strtoi64", P(c__strtoi64) },
    { "api-ms-win-crt-convert-l1-1-0", "_strtoui64", P(c__strtoui64) },
    { "api-ms-win-crt-convert-l1-1-0", "wcstol", P(c_wcstol) },
    { "api-ms-win-crt-convert-l1-1-0", "_wtoi64", P(c__wtoi64) },
    { "api-ms-win-crt-convert-l1-1-0", "atoi", P(c_atoi) },
    { "api-ms-win-crt-convert-l1-1-0", "strtod", P(c_strtod) },
    { "api-ms-win-crt-convert-l1-1-0", "atof", P(c_atof) },
    { "api-ms-win-crt-convert-l1-1-0", "_itoa_s", P(c__itoa_s) },
    { "api-ms-win-crt-convert-l1-1-0", "_itow_s", P(c__itow_s) },
    { "api-ms-win-crt-convert-l1-1-0", "mbstowcs", P(c_mbstowcs) },
    { "api-ms-win-crt-convert-l1-1-0", "wcstombs_s", P(c_wcstombs_s) },
    { "api-ms-win-crt-convert-l1-1-0", "_ecvt_s", P(c__ecvt_s) },
    { "api-ms-win-crt-utility-l1-1-0", "srand", P(c_srand) },
    { "api-ms-win-crt-utility-l1-1-0", "rand", P(c_rand) },
    { "api-ms-win-crt-utility-l1-1-0", "qsort", P(c_qsort) },
    { "api-ms-win-crt-utility-l1-1-0", "bsearch_s", P(c_bsearch_s) },
    { "api-ms-win-crt-environment-l1-1-0", "getenv", P(c_getenv) },
    { "api-ms-win-crt-environment-l1-1-0", "getenv_s", P(c_getenv_s) },
    { "api-ms-win-crt-locale-l1-1-0", "setlocale", P(c_setlocale) },
    { "api-ms-win-crt-locale-l1-1-0", "___mb_cur_max_func", P(c____mb_cur_max_func) },
    { "api-ms-win-crt-locale-l1-1-0", "localeconv", P(c_localeconv) },
    { "api-ms-win-crt-locale-l1-1-0", "_create_locale", P(c__create_locale) },
    { "KERNEL32", "CreateFileW", P(f_CreateFileW) },
    { "KERNEL32", "CreateFileA", P(f_CreateFileA) },
    { "KERNEL32", "ReadFile", P(f_ReadFile) },
    { "KERNEL32", "WriteFile", P(f_WriteFile) },
    { "KERNEL32", "SetFilePointerEx", P(f_SetFilePointerEx) },
    { "KERNEL32", "SetFilePointer", P(f_SetFilePointer) },
    { "KERNEL32", "GetFileSizeEx", P(f_GetFileSizeEx) },
    { "KERNEL32", "GetFileSize", P(f_GetFileSize) },
    { "KERNEL32", "GetFileType", P(f_GetFileType) },
    { "KERNEL32", "FlushFileBuffers", P(f_FlushFileBuffers) },
    { "KERNEL32", "SetEndOfFile", P(f_SetEndOfFile) },
    { "KERNEL32", "GetFileInformationByHandleEx", P(f_GetFileInformationByHandleEx) },
    { "KERNEL32", "GetFileAttributesW", P(f_GetFileAttributesW) },
    { "KERNEL32", "GetFileAttributesA", P(f_GetFileAttributesA) },
    { "KERNEL32", "CreateDirectoryW", P(f_CreateDirectoryW) },
    { "KERNEL32", "CreateDirectoryA", P(f_CreateDirectoryA) },
    { "KERNEL32", "DeleteFileW", P(f_DeleteFileW) },
    { "KERNEL32", "DeleteFileA", P(f_DeleteFileA) },
    { "KERNEL32", "RemoveDirectoryW", P(f_RemoveDirectoryW) },
    { "KERNEL32", "MoveFileW", P(f_MoveFileW) },
    { "KERNEL32", "MoveFileA", P(f_MoveFileA) },
    { "KERNEL32", "CopyFileW", P(f_CopyFileW) },
    { "KERNEL32", "FindFirstFileW", P(f_FindFirstFileW) },
    { "KERNEL32", "FindFirstFileA", P(f_FindFirstFileA) },
    { "KERNEL32", "FindNextFileW", P(f_FindNextFileW) },
    { "KERNEL32", "FindClose", P(f_FindClose) },
    { "KERNEL32", "GetModuleFileNameA", P(f_GetModuleFileNameA) },
    { "KERNEL32", "CreateFileMappingA", P(f_CreateFileMappingA) },
    { "KERNEL32", "MapViewOfFile", P(f_MapViewOfFile) },
    { "KERNEL32", "UnmapViewOfFile", P(f_UnmapViewOfFile) },
    { "KERNEL32", "GetPrivateProfileIntW", P(f_GetPrivateProfileIntW) },
    { "KERNEL32", "GetPrivateProfileStringW", P(f_GetPrivateProfileStringW) },
    { "KERNEL32", "WritePrivateProfileStringW", P(f_WritePrivateProfileStringW) },
    { "KERNEL32", "GetCurrentDirectoryW", P(k_GetCurrentDirectoryW) },
    { "KERNEL32", "lstrcatW", P(k_lstrcatW) },
    { "KERNEL32", "GetCommandLineW", P(k_GetCommandLineW) },
    { "KERNEL32", "GetTickCount64", P(k_GetTickCount64) },
    { "KERNEL32", "FileTimeToSystemTime", P(k_FileTimeToSystemTime) },
    { "KERNEL32", "SystemTimeToFileTime", P(k_SystemTimeToFileTime) },
    { "KERNEL32", "GetSystemTime", P(k_GetSystemTime) },
    { "KERNEL32", "FileTimeToLocalFileTime", P(k_FileTimeToLocalFileTime) },
    { "KERNEL32", "LocalFileTimeToFileTime", P(k_LocalFileTimeToFileTime) },
    { "KERNEL32", "GetTimeZoneInformation", P(k_GetTimeZoneInformation) },
    { "KERNEL32", "GetUserDefaultLocaleName", P(k_GetUserDefaultLocaleName) },
    { "KERNEL32", "LocaleNameToLCID", P(k_LocaleNameToLCID) },
    { "KERNEL32", "GetSystemDefaultLCID", P(k_GetSystemDefaultLCID) },
    { "KERNEL32", "MultiByteToWideChar", P(k_MultiByteToWideChar) },
    { "KERNEL32", "WideCharToMultiByte", P(k_WideCharToMultiByte) },
    { "KERNEL32", "ExpandEnvironmentStringsA", P(k_ExpandEnvironmentStringsA) },
    { "KERNEL32", "SetErrorMode", P(k_SetErrorMode) },
    { "KERNEL32", "GetDiskFreeSpaceExW", P(k_GetDiskFreeSpaceExW) },
    { "KERNEL32", "GlobalMemoryStatusEx", P(k_GlobalMemoryStatusEx) },
    { "KERNEL32", "OutputDebugStringA", P(k_OutputDebugStringA) },
    { "KERNEL32", "GetSystemDirectoryA", P(k_GetSystemDirectoryA) },
    { "KERNEL32", "GetModuleHandleA", P(k_GetModuleHandleA) },
    { "KERNEL32", "LoadLibraryExA", P(k_LoadLibraryExA) },
    { "KERNEL32", "LoadLibraryExW", P(k_LoadLibraryExW) },
    { "KERNEL32", "FreeLibrary", P(k_FreeLibrary) },
    { "KERNEL32", "VerSetConditionMask", P(k_VerSetConditionMask) },
    { "KERNEL32", "VerifyVersionInfoA", P(k_VerifyVersionInfoA) },
    { "KERNEL32", "GetStdHandle", P(k_GetStdHandle) },
    { "KERNEL32", "PeekNamedPipe", P(k_PeekNamedPipe) },
    { "KERNEL32", "FormatMessageA", P(k_FormatMessageA) },
    { "KERNEL32", "GetLastError", P(k_GetLastError) },
    { "KERNEL32", "SetLastError", P(k_SetLastError) },
    { "api-ms-win-crt-math-l1-1-0", "sqrt", P(m_sqrt) },
    { "api-ms-win-crt-math-l1-1-0", "sqrtf", P(m_sqrtf) },
    { "api-ms-win-crt-math-l1-1-0", "floor", P(m_floor) },
    { "api-ms-win-crt-math-l1-1-0", "floorf", P(m_floorf) },
    { "api-ms-win-crt-math-l1-1-0", "ceil", P(m_ceil) },
    { "api-ms-win-crt-math-l1-1-0", "fabs", P(m_fabs) },
    { "api-ms-win-crt-math-l1-1-0", "fmod", P(m_fmod) },
    { "api-ms-win-crt-math-l1-1-0", "roundf", P(m_roundf) },
    { "api-ms-win-crt-math-l1-1-0", "ldexp", P(m_ldexp) },
    { "api-ms-win-crt-math-l1-1-0", "frexp", P(m_frexp) },
    { "api-ms-win-crt-math-l1-1-0", "modf", P(m_modf) },
    { "api-ms-win-crt-math-l1-1-0", "modff", P(m_modff) },
    { "api-ms-win-crt-math-l1-1-0", "sin", P(m_sin) },
    { "api-ms-win-crt-math-l1-1-0", "cos", P(m_cos) },
    { "api-ms-win-crt-math-l1-1-0", "tan", P(m_tan) },
    { "api-ms-win-crt-math-l1-1-0", "asin", P(m_asin) },
    { "api-ms-win-crt-math-l1-1-0", "acos", P(m_acos) },
    { "api-ms-win-crt-math-l1-1-0", "atan", P(m_atan) },
    { "api-ms-win-crt-math-l1-1-0", "atan2", P(m_atan2) },
    { "api-ms-win-crt-math-l1-1-0", "sinh", P(m_sinh) },
    { "api-ms-win-crt-math-l1-1-0", "cosh", P(m_cosh) },
    { "api-ms-win-crt-math-l1-1-0", "tanh", P(m_tanh) },
    { "api-ms-win-crt-math-l1-1-0", "exp", P(m_exp) },
    { "api-ms-win-crt-math-l1-1-0", "log", P(m_log) },
    { "api-ms-win-crt-math-l1-1-0", "log10", P(m_log10) },
    { "api-ms-win-crt-math-l1-1-0", "pow", P(m_pow) },
    { "api-ms-win-crt-math-l1-1-0", "sinf", P(m_sinf) },
    { "api-ms-win-crt-math-l1-1-0", "cosf", P(m_cosf) },
    { "api-ms-win-crt-math-l1-1-0", "tanf", P(m_tanf) },
    { "api-ms-win-crt-math-l1-1-0", "asinf", P(m_asinf) },
    { "api-ms-win-crt-math-l1-1-0", "acosf", P(m_acosf) },
    { "api-ms-win-crt-math-l1-1-0", "atanf", P(m_atanf) },
    { "api-ms-win-crt-math-l1-1-0", "atan2f", P(m_atan2f) },
    { "api-ms-win-crt-math-l1-1-0", "sinhf", P(m_sinhf) },
    { "api-ms-win-crt-math-l1-1-0", "coshf", P(m_coshf) },
    { "api-ms-win-crt-math-l1-1-0", "tanhf", P(m_tanhf) },
    { "api-ms-win-crt-math-l1-1-0", "expf", P(m_expf) },
    { "api-ms-win-crt-math-l1-1-0", "logf", P(m_logf) },
    { "api-ms-win-crt-math-l1-1-0", "log10f", P(m_log10f) },
    { "api-ms-win-crt-math-l1-1-0", "powf", P(m_powf) },
    { "api-ms-win-crt-math-l1-1-0", "_isnan", P(m__isnan) },
    { "api-ms-win-crt-math-l1-1-0", "_finite", P(m__finite) },
    { "api-ms-win-crt-math-l1-1-0", "_dtest", P(m__dtest) },
    { "api-ms-win-crt-time-l1-1-0", "_time64", P(t__time64) },
    { "api-ms-win-crt-time-l1-1-0", "clock", P(t_clock) },
    { "api-ms-win-crt-time-l1-1-0", "_difftime64", P(t__difftime64) },
    { "api-ms-win-crt-time-l1-1-0", "_gmtime64_s", P(t__gmtime64_s) },
    { "api-ms-win-crt-time-l1-1-0", "_localtime64_s", P(t__localtime64_s) },
    { "api-ms-win-crt-time-l1-1-0", "_gmtime64", P(t__gmtime64) },
    { "api-ms-win-crt-time-l1-1-0", "_localtime64", P(t__localtime64) },
    { "api-ms-win-crt-time-l1-1-0", "_mkgmtime64", P(t__mkgmtime64) },
    { "api-ms-win-crt-time-l1-1-0", "_mktime64", P(t__mktime64) },
    { "api-ms-win-crt-time-l1-1-0", "_ftime64", P(t__ftime64) },
    { "api-ms-win-crt-time-l1-1-0", "strftime", P(t_strftime) },
    { "VCRUNTIME140", "__std_exception_copy", P(v_std_exception_copy) },
    { "VCRUNTIME140", "__std_exception_destroy", P(v_std_exception_destroy) },
    { "VCRUNTIME140", "__std_type_info_destroy_list", P(v_std_type_info_destroy_list) },
    { 0, 0, 0 } };
#else
#include "recomp_rt.h"
static inline f32 xf(uint64_t b) { f32 v; uint32_t u = (uint32_t)b; memcpy(&v, &u, 4); return v; }
static inline f64 xd(uint64_t b) { f64 v; memcpy(&v, &b, 8); return v; }
static inline uint64_t bf(f32 v) { uint32_t u; memcpy(&u, &v, 4); return u; }
static inline uint64_t bd(f64 v) { uint64_t u; memcpy(&u, &v, 8); return u; }
API void * c__errno(void);
void imp_api_ms_win_crt_runtime_l1_1_0__errno(cpu_t *c) { c->r[0] = (uint64_t)(uintptr_t)c__errno(); }
API i32 c_isdigit(i32);
void imp_api_ms_win_crt_string_l1_1_0_isdigit(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_isdigit((i32)rt_arg(c, 0)); }
API i32 c_isspace(i32);
void imp_api_ms_win_crt_string_l1_1_0_isspace(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_isspace((i32)rt_arg(c, 0)); }
API i32 c_isalpha(i32);
void imp_api_ms_win_crt_string_l1_1_0_isalpha(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_isalpha((i32)rt_arg(c, 0)); }
API i32 c_isalnum(i32);
void imp_api_ms_win_crt_string_l1_1_0_isalnum(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_isalnum((i32)rt_arg(c, 0)); }
API i32 c_isupper(i32);
void imp_api_ms_win_crt_string_l1_1_0_isupper(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_isupper((i32)rt_arg(c, 0)); }
API i32 c_islower(i32);
void imp_api_ms_win_crt_string_l1_1_0_islower(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_islower((i32)rt_arg(c, 0)); }
API i32 c_isxdigit(i32);
void imp_api_ms_win_crt_string_l1_1_0_isxdigit(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_isxdigit((i32)rt_arg(c, 0)); }
API i32 c_ispunct(i32);
void imp_api_ms_win_crt_string_l1_1_0_ispunct(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_ispunct((i32)rt_arg(c, 0)); }
API i32 c_iscntrl(i32);
void imp_api_ms_win_crt_string_l1_1_0_iscntrl(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_iscntrl((i32)rt_arg(c, 0)); }
API i32 c_isgraph(i32);
void imp_api_ms_win_crt_string_l1_1_0_isgraph(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_isgraph((i32)rt_arg(c, 0)); }
API i32 c_isprint(i32);
void imp_api_ms_win_crt_string_l1_1_0_isprint(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_isprint((i32)rt_arg(c, 0)); }
API i32 c_tolower(i32);
void imp_api_ms_win_crt_string_l1_1_0_tolower(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_tolower((i32)rt_arg(c, 0)); }
API i32 c_toupper(i32);
void imp_api_ms_win_crt_string_l1_1_0_toupper(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_toupper((i32)rt_arg(c, 0)); }
API u64 c_strlen(void *);
void imp_api_ms_win_crt_string_l1_1_0_strlen(cpu_t *c) { c->r[0] = (uint64_t)c_strlen((void *)(uintptr_t)rt_arg(c, 0)); }
API i32 c_strcmp(void *, void *);
void imp_api_ms_win_crt_string_l1_1_0_strcmp(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_strcmp((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API i32 c_strcoll(void *, void *);
void imp_api_ms_win_crt_string_l1_1_0_strcoll(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_strcoll((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API i32 c__stricmp(void *, void *);
void imp_api_ms_win_crt_string_l1_1_0__stricmp(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c__stricmp((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API i32 c__strnicmp(void *, void *, u64);
void imp_api_ms_win_crt_string_l1_1_0__strnicmp(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c__strnicmp((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (u64)rt_arg(c, 2)); }
API u64 c_strcspn(void *, void *);
void imp_api_ms_win_crt_string_l1_1_0_strcspn(cpu_t *c) { c->r[0] = (uint64_t)c_strcspn((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API u64 c_strspn(void *, void *);
void imp_api_ms_win_crt_string_l1_1_0_strspn(cpu_t *c) { c->r[0] = (uint64_t)c_strspn((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API void * c_strpbrk(void *, void *);
void imp_api_ms_win_crt_string_l1_1_0_strpbrk(cpu_t *c) { c->r[0] = (uint64_t)(uintptr_t)c_strpbrk((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API void * c_strncat(void *, void *, u64);
void imp_api_ms_win_crt_string_l1_1_0_strncat(cpu_t *c) { c->r[0] = (uint64_t)(uintptr_t)c_strncat((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (u64)rt_arg(c, 2)); }
API void * c__strdup(void *);
void imp_api_ms_win_crt_string_l1_1_0__strdup(cpu_t *c) { c->r[0] = (uint64_t)(uintptr_t)c__strdup((void *)(uintptr_t)rt_arg(c, 0)); }
API void * c_strtok(void *, void *);
void imp_api_ms_win_crt_string_l1_1_0_strtok(cpu_t *c) { c->r[0] = (uint64_t)(uintptr_t)c_strtok((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API void * c_strtok_s(void *, void *, void *);
void imp_api_ms_win_crt_string_l1_1_0_strtok_s(cpu_t *c) { c->r[0] = (uint64_t)(uintptr_t)c_strtok_s((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (void *)(uintptr_t)rt_arg(c, 2)); }
API i32 c_strcpy_s(void *, u64, void *);
void imp_api_ms_win_crt_string_l1_1_0_strcpy_s(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_strcpy_s((void *)(uintptr_t)rt_arg(c, 0), (u64)rt_arg(c, 1), (void *)(uintptr_t)rt_arg(c, 2)); }
API i32 c_strcat_s(void *, u64, void *);
void imp_api_ms_win_crt_string_l1_1_0_strcat_s(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_strcat_s((void *)(uintptr_t)rt_arg(c, 0), (u64)rt_arg(c, 1), (void *)(uintptr_t)rt_arg(c, 2)); }
API i32 c_strncpy_s(void *, u64, void *, u64);
void imp_api_ms_win_crt_string_l1_1_0_strncpy_s(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_strncpy_s((void *)(uintptr_t)rt_arg(c, 0), (u64)rt_arg(c, 1), (void *)(uintptr_t)rt_arg(c, 2), (u64)rt_arg(c, 3)); }
API i32 c_strncat_s(void *, u64, void *, u64);
void imp_api_ms_win_crt_string_l1_1_0_strncat_s(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_strncat_s((void *)(uintptr_t)rt_arg(c, 0), (u64)rt_arg(c, 1), (void *)(uintptr_t)rt_arg(c, 2), (u64)rt_arg(c, 3)); }
API u64 c_wcslen(void *);
void imp_api_ms_win_crt_string_l1_1_0_wcslen(cpu_t *c) { c->r[0] = (uint64_t)c_wcslen((void *)(uintptr_t)rt_arg(c, 0)); }
API u64 c_wcsnlen(void *, u64);
void imp_api_ms_win_crt_string_l1_1_0_wcsnlen(cpu_t *c) { c->r[0] = (uint64_t)c_wcsnlen((void *)(uintptr_t)rt_arg(c, 0), (u64)rt_arg(c, 1)); }
API i32 c_wcscmp(void *, void *);
void imp_api_ms_win_crt_string_l1_1_0_wcscmp(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_wcscmp((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API i32 c_wcscoll(void *, void *);
void imp_api_ms_win_crt_string_l1_1_0_wcscoll(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_wcscoll((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API i32 c__wcsicmp(void *, void *);
void imp_api_ms_win_crt_string_l1_1_0__wcsicmp(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c__wcsicmp((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API i32 c__wcsicoll(void *, void *);
void imp_api_ms_win_crt_string_l1_1_0__wcsicoll(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c__wcsicoll((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API i32 c_wcscpy_s(void *, u64, void *);
void imp_api_ms_win_crt_string_l1_1_0_wcscpy_s(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_wcscpy_s((void *)(uintptr_t)rt_arg(c, 0), (u64)rt_arg(c, 1), (void *)(uintptr_t)rt_arg(c, 2)); }
API i32 c_wcscat_s(void *, u64, void *);
void imp_api_ms_win_crt_string_l1_1_0_wcscat_s(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_wcscat_s((void *)(uintptr_t)rt_arg(c, 0), (u64)rt_arg(c, 1), (void *)(uintptr_t)rt_arg(c, 2)); }
API i32 c_wcsncpy_s(void *, u64, void *, u64);
void imp_api_ms_win_crt_string_l1_1_0_wcsncpy_s(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_wcsncpy_s((void *)(uintptr_t)rt_arg(c, 0), (u64)rt_arg(c, 1), (void *)(uintptr_t)rt_arg(c, 2), (u64)rt_arg(c, 3)); }
API void * c_wcsstr(void *, void *);
void imp_VCRUNTIME140_wcsstr(cpu_t *c) { c->r[0] = (uint64_t)(uintptr_t)c_wcsstr((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API i32 c_strtol(void *, void *, i32);
void imp_api_ms_win_crt_convert_l1_1_0_strtol(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_strtol((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (i32)rt_arg(c, 2)); }
API u32 c_strtoul(void *, void *, i32);
void imp_api_ms_win_crt_convert_l1_1_0_strtoul(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_strtoul((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (i32)rt_arg(c, 2)); }
API i64 c_strtoll(void *, void *, i32);
void imp_api_ms_win_crt_convert_l1_1_0_strtoll(cpu_t *c) { c->r[0] = (uint64_t)c_strtoll((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (i32)rt_arg(c, 2)); }
API u64 c_strtoull(void *, void *, i32);
void imp_api_ms_win_crt_convert_l1_1_0_strtoull(cpu_t *c) { c->r[0] = (uint64_t)c_strtoull((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (i32)rt_arg(c, 2)); }
API i64 c__strtoi64(void *, void *, i32);
void imp_api_ms_win_crt_convert_l1_1_0__strtoi64(cpu_t *c) { c->r[0] = (uint64_t)c__strtoi64((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (i32)rt_arg(c, 2)); }
API u64 c__strtoui64(void *, void *, i32);
void imp_api_ms_win_crt_convert_l1_1_0__strtoui64(cpu_t *c) { c->r[0] = (uint64_t)c__strtoui64((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (i32)rt_arg(c, 2)); }
API i32 c_wcstol(void *, void *, i32);
void imp_api_ms_win_crt_convert_l1_1_0_wcstol(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_wcstol((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (i32)rt_arg(c, 2)); }
API i64 c__wtoi64(void *);
void imp_api_ms_win_crt_convert_l1_1_0__wtoi64(cpu_t *c) { c->r[0] = (uint64_t)c__wtoi64((void *)(uintptr_t)rt_arg(c, 0)); }
API i32 c_atoi(void *);
void imp_api_ms_win_crt_convert_l1_1_0_atoi(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_atoi((void *)(uintptr_t)rt_arg(c, 0)); }
API f64 c_strtod(void *, void *);
void imp_api_ms_win_crt_convert_l1_1_0_strtod(cpu_t *c) { c->x[0][0] = bd(c_strtod((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1))); c->x[0][1] = 0; }
API f64 c_atof(void *);
void imp_api_ms_win_crt_convert_l1_1_0_atof(cpu_t *c) { c->x[0][0] = bd(c_atof((void *)(uintptr_t)rt_arg(c, 0))); c->x[0][1] = 0; }
API i32 c__itoa_s(i32, void *, u64, i32);
void imp_api_ms_win_crt_convert_l1_1_0__itoa_s(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c__itoa_s((i32)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (u64)rt_arg(c, 2), (i32)rt_arg(c, 3)); }
API i32 c__itow_s(i32, void *, u64, i32);
void imp_api_ms_win_crt_convert_l1_1_0__itow_s(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c__itow_s((i32)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (u64)rt_arg(c, 2), (i32)rt_arg(c, 3)); }
API u64 c_mbstowcs(void *, void *, u64);
void imp_api_ms_win_crt_convert_l1_1_0_mbstowcs(cpu_t *c) { c->r[0] = (uint64_t)c_mbstowcs((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (u64)rt_arg(c, 2)); }
API i32 c_wcstombs_s(void *, void *, u64, void *, u64);
void imp_api_ms_win_crt_convert_l1_1_0_wcstombs_s(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_wcstombs_s((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (u64)rt_arg(c, 2), (void *)(uintptr_t)rt_arg(c, 3), (u64)rt_arg(c, 4)); }
API i32 c__ecvt_s(void *, u64, f64, i32, void *, void *);
void imp_api_ms_win_crt_convert_l1_1_0__ecvt_s(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c__ecvt_s((void *)(uintptr_t)rt_arg(c, 0), (u64)rt_arg(c, 1), xd(c->x[2][0]), (i32)rt_arg(c, 3), (void *)(uintptr_t)rt_arg(c, 4), (void *)(uintptr_t)rt_arg(c, 5)); }
API void c_srand(u32);
void imp_api_ms_win_crt_utility_l1_1_0_srand(cpu_t *c) { c_srand((u32)rt_arg(c, 0)); }
API i32 c_rand(void);
void imp_api_ms_win_crt_utility_l1_1_0_rand(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_rand(); }
API void c_qsort(void *, u64, u64, u64);
void imp_api_ms_win_crt_utility_l1_1_0_qsort(cpu_t *c) { c_qsort((void *)(uintptr_t)rt_arg(c, 0), (u64)rt_arg(c, 1), (u64)rt_arg(c, 2), (u64)rt_arg(c, 3)); }
API void * c_bsearch_s(void *, void *, u64, u64, u64, void *);
void imp_api_ms_win_crt_utility_l1_1_0_bsearch_s(cpu_t *c) { c->r[0] = (uint64_t)(uintptr_t)c_bsearch_s((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (u64)rt_arg(c, 2), (u64)rt_arg(c, 3), (u64)rt_arg(c, 4), (void *)(uintptr_t)rt_arg(c, 5)); }
API void * c_getenv(void *);
void imp_api_ms_win_crt_environment_l1_1_0_getenv(cpu_t *c) { c->r[0] = (uint64_t)(uintptr_t)c_getenv((void *)(uintptr_t)rt_arg(c, 0)); }
API i32 c_getenv_s(void *, void *, u64, void *);
void imp_api_ms_win_crt_environment_l1_1_0_getenv_s(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c_getenv_s((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (u64)rt_arg(c, 2), (void *)(uintptr_t)rt_arg(c, 3)); }
API void * c_setlocale(i32, void *);
void imp_api_ms_win_crt_locale_l1_1_0_setlocale(cpu_t *c) { c->r[0] = (uint64_t)(uintptr_t)c_setlocale((i32)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API i32 c____mb_cur_max_func(void);
void imp_api_ms_win_crt_locale_l1_1_0____mb_cur_max_func(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)c____mb_cur_max_func(); }
API void * c_localeconv(void);
void imp_api_ms_win_crt_locale_l1_1_0_localeconv(cpu_t *c) { c->r[0] = (uint64_t)(uintptr_t)c_localeconv(); }
API void * c__create_locale(i32, void *);
void imp_api_ms_win_crt_locale_l1_1_0__create_locale(cpu_t *c) { c->r[0] = (uint64_t)(uintptr_t)c__create_locale((i32)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API u64 f_CreateFileW(void *, u32, u32, void *, u32, u32, u64);
void imp_KERNEL32_CreateFileW(cpu_t *c) { c->r[0] = (uint64_t)f_CreateFileW((void *)(uintptr_t)rt_arg(c, 0), (u32)rt_arg(c, 1), (u32)rt_arg(c, 2), (void *)(uintptr_t)rt_arg(c, 3), (u32)rt_arg(c, 4), (u32)rt_arg(c, 5), (u64)rt_arg(c, 6)); }
API u64 f_CreateFileA(void *, u32, u32, void *, u32, u32, u64);
void imp_KERNEL32_CreateFileA(cpu_t *c) { c->r[0] = (uint64_t)f_CreateFileA((void *)(uintptr_t)rt_arg(c, 0), (u32)rt_arg(c, 1), (u32)rt_arg(c, 2), (void *)(uintptr_t)rt_arg(c, 3), (u32)rt_arg(c, 4), (u32)rt_arg(c, 5), (u64)rt_arg(c, 6)); }
API i32 f_ReadFile(u64, void *, u32, void *, void *);
void imp_KERNEL32_ReadFile(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_ReadFile((u64)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (u32)rt_arg(c, 2), (void *)(uintptr_t)rt_arg(c, 3), (void *)(uintptr_t)rt_arg(c, 4)); }
API i32 f_WriteFile(u64, void *, u32, void *, void *);
void imp_KERNEL32_WriteFile(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_WriteFile((u64)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (u32)rt_arg(c, 2), (void *)(uintptr_t)rt_arg(c, 3), (void *)(uintptr_t)rt_arg(c, 4)); }
API i32 f_SetFilePointerEx(u64, i64, void *, u32);
void imp_KERNEL32_SetFilePointerEx(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_SetFilePointerEx((u64)rt_arg(c, 0), (i64)rt_arg(c, 1), (void *)(uintptr_t)rt_arg(c, 2), (u32)rt_arg(c, 3)); }
API u32 f_SetFilePointer(u64, i32, void *, u32);
void imp_KERNEL32_SetFilePointer(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_SetFilePointer((u64)rt_arg(c, 0), (i32)rt_arg(c, 1), (void *)(uintptr_t)rt_arg(c, 2), (u32)rt_arg(c, 3)); }
API i32 f_GetFileSizeEx(u64, void *);
void imp_KERNEL32_GetFileSizeEx(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_GetFileSizeEx((u64)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API u32 f_GetFileSize(u64, void *);
void imp_KERNEL32_GetFileSize(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_GetFileSize((u64)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API u32 f_GetFileType(u64);
void imp_KERNEL32_GetFileType(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_GetFileType((u64)rt_arg(c, 0)); }
API i32 f_FlushFileBuffers(u64);
void imp_KERNEL32_FlushFileBuffers(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_FlushFileBuffers((u64)rt_arg(c, 0)); }
API i32 f_SetEndOfFile(u64);
void imp_KERNEL32_SetEndOfFile(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_SetEndOfFile((u64)rt_arg(c, 0)); }
API i32 f_GetFileInformationByHandleEx(u64, u32, void *, u32);
void imp_KERNEL32_GetFileInformationByHandleEx(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_GetFileInformationByHandleEx((u64)rt_arg(c, 0), (u32)rt_arg(c, 1), (void *)(uintptr_t)rt_arg(c, 2), (u32)rt_arg(c, 3)); }
API u32 f_GetFileAttributesW(void *);
void imp_KERNEL32_GetFileAttributesW(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_GetFileAttributesW((void *)(uintptr_t)rt_arg(c, 0)); }
API u32 f_GetFileAttributesA(void *);
void imp_KERNEL32_GetFileAttributesA(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_GetFileAttributesA((void *)(uintptr_t)rt_arg(c, 0)); }
API i32 f_CreateDirectoryW(void *, void *);
void imp_KERNEL32_CreateDirectoryW(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_CreateDirectoryW((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API i32 f_CreateDirectoryA(void *, void *);
void imp_KERNEL32_CreateDirectoryA(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_CreateDirectoryA((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API i32 f_DeleteFileW(void *);
void imp_KERNEL32_DeleteFileW(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_DeleteFileW((void *)(uintptr_t)rt_arg(c, 0)); }
API i32 f_DeleteFileA(void *);
void imp_KERNEL32_DeleteFileA(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_DeleteFileA((void *)(uintptr_t)rt_arg(c, 0)); }
API i32 f_RemoveDirectoryW(void *);
void imp_KERNEL32_RemoveDirectoryW(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_RemoveDirectoryW((void *)(uintptr_t)rt_arg(c, 0)); }
API i32 f_MoveFileW(void *, void *);
void imp_KERNEL32_MoveFileW(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_MoveFileW((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API i32 f_MoveFileA(void *, void *);
void imp_KERNEL32_MoveFileA(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_MoveFileA((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API i32 f_CopyFileW(void *, void *, i32);
void imp_KERNEL32_CopyFileW(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_CopyFileW((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (i32)rt_arg(c, 2)); }
API u64 f_FindFirstFileW(void *, void *);
void imp_KERNEL32_FindFirstFileW(cpu_t *c) { c->r[0] = (uint64_t)f_FindFirstFileW((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API u64 f_FindFirstFileA(void *, void *);
void imp_KERNEL32_FindFirstFileA(cpu_t *c) { c->r[0] = (uint64_t)f_FindFirstFileA((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API i32 f_FindNextFileW(u64, void *);
void imp_KERNEL32_FindNextFileW(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_FindNextFileW((u64)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API i32 f_FindClose(u64);
void imp_KERNEL32_FindClose(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_FindClose((u64)rt_arg(c, 0)); }
API u32 f_GetModuleFileNameA(u64, void *, u32);
void imp_KERNEL32_GetModuleFileNameA(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_GetModuleFileNameA((u64)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (u32)rt_arg(c, 2)); }
API u64 f_CreateFileMappingA(u64, void *, u32, u32, u32, void *);
void imp_KERNEL32_CreateFileMappingA(cpu_t *c) { c->r[0] = (uint64_t)f_CreateFileMappingA((u64)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (u32)rt_arg(c, 2), (u32)rt_arg(c, 3), (u32)rt_arg(c, 4), (void *)(uintptr_t)rt_arg(c, 5)); }
API void * f_MapViewOfFile(u64, u32, u32, u32, u64);
void imp_KERNEL32_MapViewOfFile(cpu_t *c) { c->r[0] = (uint64_t)(uintptr_t)f_MapViewOfFile((u64)rt_arg(c, 0), (u32)rt_arg(c, 1), (u32)rt_arg(c, 2), (u32)rt_arg(c, 3), (u64)rt_arg(c, 4)); }
API i32 f_UnmapViewOfFile(void *);
void imp_KERNEL32_UnmapViewOfFile(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_UnmapViewOfFile((void *)(uintptr_t)rt_arg(c, 0)); }
API u32 f_GetPrivateProfileIntW(void *, void *, i32, void *);
void imp_KERNEL32_GetPrivateProfileIntW(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_GetPrivateProfileIntW((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (i32)rt_arg(c, 2), (void *)(uintptr_t)rt_arg(c, 3)); }
API u32 f_GetPrivateProfileStringW(void *, void *, void *, void *, u32, void *);
void imp_KERNEL32_GetPrivateProfileStringW(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_GetPrivateProfileStringW((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (void *)(uintptr_t)rt_arg(c, 2), (void *)(uintptr_t)rt_arg(c, 3), (u32)rt_arg(c, 4), (void *)(uintptr_t)rt_arg(c, 5)); }
API i32 f_WritePrivateProfileStringW(void *, void *, void *, void *);
void imp_KERNEL32_WritePrivateProfileStringW(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)f_WritePrivateProfileStringW((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (void *)(uintptr_t)rt_arg(c, 2), (void *)(uintptr_t)rt_arg(c, 3)); }
API u32 k_GetCurrentDirectoryW(u32, void *);
void imp_KERNEL32_GetCurrentDirectoryW(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)k_GetCurrentDirectoryW((u32)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API void * k_lstrcatW(void *, void *);
void imp_KERNEL32_lstrcatW(cpu_t *c) { c->r[0] = (uint64_t)(uintptr_t)k_lstrcatW((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API void * k_GetCommandLineW(void);
void imp_KERNEL32_GetCommandLineW(cpu_t *c) { c->r[0] = (uint64_t)(uintptr_t)k_GetCommandLineW(); }
API u64 k_GetTickCount64(void);
void imp_KERNEL32_GetTickCount64(cpu_t *c) { c->r[0] = (uint64_t)k_GetTickCount64(); }
API i32 k_FileTimeToSystemTime(void *, void *);
void imp_KERNEL32_FileTimeToSystemTime(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)k_FileTimeToSystemTime((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API i32 k_SystemTimeToFileTime(void *, void *);
void imp_KERNEL32_SystemTimeToFileTime(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)k_SystemTimeToFileTime((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API void k_GetSystemTime(void *);
void imp_KERNEL32_GetSystemTime(cpu_t *c) { k_GetSystemTime((void *)(uintptr_t)rt_arg(c, 0)); }
API i32 k_FileTimeToLocalFileTime(void *, void *);
void imp_KERNEL32_FileTimeToLocalFileTime(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)k_FileTimeToLocalFileTime((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API i32 k_LocalFileTimeToFileTime(void *, void *);
void imp_KERNEL32_LocalFileTimeToFileTime(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)k_LocalFileTimeToFileTime((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API u32 k_GetTimeZoneInformation(void *);
void imp_KERNEL32_GetTimeZoneInformation(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)k_GetTimeZoneInformation((void *)(uintptr_t)rt_arg(c, 0)); }
API i32 k_GetUserDefaultLocaleName(void *, i32);
void imp_KERNEL32_GetUserDefaultLocaleName(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)k_GetUserDefaultLocaleName((void *)(uintptr_t)rt_arg(c, 0), (i32)rt_arg(c, 1)); }
API u32 k_LocaleNameToLCID(void *, u32);
void imp_KERNEL32_LocaleNameToLCID(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)k_LocaleNameToLCID((void *)(uintptr_t)rt_arg(c, 0), (u32)rt_arg(c, 1)); }
API u32 k_GetSystemDefaultLCID(void);
void imp_KERNEL32_GetSystemDefaultLCID(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)k_GetSystemDefaultLCID(); }
API i32 k_MultiByteToWideChar(u32, u32, void *, i32, void *, i32);
void imp_KERNEL32_MultiByteToWideChar(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)k_MultiByteToWideChar((u32)rt_arg(c, 0), (u32)rt_arg(c, 1), (void *)(uintptr_t)rt_arg(c, 2), (i32)rt_arg(c, 3), (void *)(uintptr_t)rt_arg(c, 4), (i32)rt_arg(c, 5)); }
API i32 k_WideCharToMultiByte(u32, u32, void *, i32, void *, i32, void *, void *);
void imp_KERNEL32_WideCharToMultiByte(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)k_WideCharToMultiByte((u32)rt_arg(c, 0), (u32)rt_arg(c, 1), (void *)(uintptr_t)rt_arg(c, 2), (i32)rt_arg(c, 3), (void *)(uintptr_t)rt_arg(c, 4), (i32)rt_arg(c, 5), (void *)(uintptr_t)rt_arg(c, 6), (void *)(uintptr_t)rt_arg(c, 7)); }
API u32 k_ExpandEnvironmentStringsA(void *, void *, u32);
void imp_KERNEL32_ExpandEnvironmentStringsA(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)k_ExpandEnvironmentStringsA((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (u32)rt_arg(c, 2)); }
API u32 k_SetErrorMode(u32);
void imp_KERNEL32_SetErrorMode(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)k_SetErrorMode((u32)rt_arg(c, 0)); }
API i32 k_GetDiskFreeSpaceExW(void *, void *, void *, void *);
void imp_KERNEL32_GetDiskFreeSpaceExW(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)k_GetDiskFreeSpaceExW((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (void *)(uintptr_t)rt_arg(c, 2), (void *)(uintptr_t)rt_arg(c, 3)); }
API i32 k_GlobalMemoryStatusEx(void *);
void imp_KERNEL32_GlobalMemoryStatusEx(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)k_GlobalMemoryStatusEx((void *)(uintptr_t)rt_arg(c, 0)); }
API void k_OutputDebugStringA(void *);
void imp_KERNEL32_OutputDebugStringA(cpu_t *c) { k_OutputDebugStringA((void *)(uintptr_t)rt_arg(c, 0)); }
API u32 k_GetSystemDirectoryA(void *, u32);
void imp_KERNEL32_GetSystemDirectoryA(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)k_GetSystemDirectoryA((void *)(uintptr_t)rt_arg(c, 0), (u32)rt_arg(c, 1)); }
API u64 k_GetModuleHandleA(void *);
void imp_KERNEL32_GetModuleHandleA(cpu_t *c) { c->r[0] = (uint64_t)k_GetModuleHandleA((void *)(uintptr_t)rt_arg(c, 0)); }
API u64 k_LoadLibraryExA(void *, u64, u32);
void imp_KERNEL32_LoadLibraryExA(cpu_t *c) { c->r[0] = (uint64_t)k_LoadLibraryExA((void *)(uintptr_t)rt_arg(c, 0), (u64)rt_arg(c, 1), (u32)rt_arg(c, 2)); }
API u64 k_LoadLibraryExW(void *, u64, u32);
void imp_KERNEL32_LoadLibraryExW(cpu_t *c) { c->r[0] = (uint64_t)k_LoadLibraryExW((void *)(uintptr_t)rt_arg(c, 0), (u64)rt_arg(c, 1), (u32)rt_arg(c, 2)); }
API i32 k_FreeLibrary(u64);
void imp_KERNEL32_FreeLibrary(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)k_FreeLibrary((u64)rt_arg(c, 0)); }
API u64 k_VerSetConditionMask(u64, u32, u8);
void imp_KERNEL32_VerSetConditionMask(cpu_t *c) { c->r[0] = (uint64_t)k_VerSetConditionMask((u64)rt_arg(c, 0), (u32)rt_arg(c, 1), (u8)rt_arg(c, 2)); }
API i32 k_VerifyVersionInfoA(void *, u32, u64);
void imp_KERNEL32_VerifyVersionInfoA(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)k_VerifyVersionInfoA((void *)(uintptr_t)rt_arg(c, 0), (u32)rt_arg(c, 1), (u64)rt_arg(c, 2)); }
API u64 k_GetStdHandle(u32);
void imp_KERNEL32_GetStdHandle(cpu_t *c) { c->r[0] = (uint64_t)k_GetStdHandle((u32)rt_arg(c, 0)); }
API i32 k_PeekNamedPipe(u64, void *, u32, void *, void *, void *);
void imp_KERNEL32_PeekNamedPipe(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)k_PeekNamedPipe((u64)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (u32)rt_arg(c, 2), (void *)(uintptr_t)rt_arg(c, 3), (void *)(uintptr_t)rt_arg(c, 4), (void *)(uintptr_t)rt_arg(c, 5)); }
API u32 k_FormatMessageA(u32, void *, u32, u32, void *, u32, void *);
void imp_KERNEL32_FormatMessageA(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)k_FormatMessageA((u32)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1), (u32)rt_arg(c, 2), (u32)rt_arg(c, 3), (void *)(uintptr_t)rt_arg(c, 4), (u32)rt_arg(c, 5), (void *)(uintptr_t)rt_arg(c, 6)); }
API u32 k_GetLastError(void);
void imp_KERNEL32_GetLastError(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)k_GetLastError(); }
API void k_SetLastError(u32);
void imp_KERNEL32_SetLastError(cpu_t *c) { k_SetLastError((u32)rt_arg(c, 0)); }
API f64 m_sqrt(f64);
void imp_api_ms_win_crt_math_l1_1_0_sqrt(cpu_t *c) { c->x[0][0] = bd(m_sqrt(xd(c->x[0][0]))); c->x[0][1] = 0; }
API f32 m_sqrtf(f32);
void imp_api_ms_win_crt_math_l1_1_0_sqrtf(cpu_t *c) { c->x[0][0] = bf(m_sqrtf(xf(c->x[0][0]))); c->x[0][1] = 0; }
API f64 m_floor(f64);
void imp_api_ms_win_crt_math_l1_1_0_floor(cpu_t *c) { c->x[0][0] = bd(m_floor(xd(c->x[0][0]))); c->x[0][1] = 0; }
API f32 m_floorf(f32);
void imp_api_ms_win_crt_math_l1_1_0_floorf(cpu_t *c) { c->x[0][0] = bf(m_floorf(xf(c->x[0][0]))); c->x[0][1] = 0; }
API f64 m_ceil(f64);
void imp_api_ms_win_crt_math_l1_1_0_ceil(cpu_t *c) { c->x[0][0] = bd(m_ceil(xd(c->x[0][0]))); c->x[0][1] = 0; }
API f64 m_fabs(f64);
void imp_api_ms_win_crt_math_l1_1_0_fabs(cpu_t *c) { c->x[0][0] = bd(m_fabs(xd(c->x[0][0]))); c->x[0][1] = 0; }
API f64 m_fmod(f64, f64);
void imp_api_ms_win_crt_math_l1_1_0_fmod(cpu_t *c) { c->x[0][0] = bd(m_fmod(xd(c->x[0][0]), xd(c->x[1][0]))); c->x[0][1] = 0; }
API f32 m_roundf(f32);
void imp_api_ms_win_crt_math_l1_1_0_roundf(cpu_t *c) { c->x[0][0] = bf(m_roundf(xf(c->x[0][0]))); c->x[0][1] = 0; }
API f64 m_ldexp(f64, i32);
void imp_api_ms_win_crt_math_l1_1_0_ldexp(cpu_t *c) { c->x[0][0] = bd(m_ldexp(xd(c->x[0][0]), (i32)rt_arg(c, 1))); c->x[0][1] = 0; }
API f64 m_frexp(f64, void *);
void imp_api_ms_win_crt_math_l1_1_0_frexp(cpu_t *c) { c->x[0][0] = bd(m_frexp(xd(c->x[0][0]), (void *)(uintptr_t)rt_arg(c, 1))); c->x[0][1] = 0; }
API f64 m_modf(f64, void *);
void imp_api_ms_win_crt_math_l1_1_0_modf(cpu_t *c) { c->x[0][0] = bd(m_modf(xd(c->x[0][0]), (void *)(uintptr_t)rt_arg(c, 1))); c->x[0][1] = 0; }
API f32 m_modff(f32, void *);
void imp_api_ms_win_crt_math_l1_1_0_modff(cpu_t *c) { c->x[0][0] = bf(m_modff(xf(c->x[0][0]), (void *)(uintptr_t)rt_arg(c, 1))); c->x[0][1] = 0; }
API f64 m_sin(f64);
void imp_api_ms_win_crt_math_l1_1_0_sin(cpu_t *c) { c->x[0][0] = bd(m_sin(xd(c->x[0][0]))); c->x[0][1] = 0; }
API f64 m_cos(f64);
void imp_api_ms_win_crt_math_l1_1_0_cos(cpu_t *c) { c->x[0][0] = bd(m_cos(xd(c->x[0][0]))); c->x[0][1] = 0; }
API f64 m_tan(f64);
void imp_api_ms_win_crt_math_l1_1_0_tan(cpu_t *c) { c->x[0][0] = bd(m_tan(xd(c->x[0][0]))); c->x[0][1] = 0; }
API f64 m_asin(f64);
void imp_api_ms_win_crt_math_l1_1_0_asin(cpu_t *c) { c->x[0][0] = bd(m_asin(xd(c->x[0][0]))); c->x[0][1] = 0; }
API f64 m_acos(f64);
void imp_api_ms_win_crt_math_l1_1_0_acos(cpu_t *c) { c->x[0][0] = bd(m_acos(xd(c->x[0][0]))); c->x[0][1] = 0; }
API f64 m_atan(f64);
void imp_api_ms_win_crt_math_l1_1_0_atan(cpu_t *c) { c->x[0][0] = bd(m_atan(xd(c->x[0][0]))); c->x[0][1] = 0; }
API f64 m_atan2(f64, f64);
void imp_api_ms_win_crt_math_l1_1_0_atan2(cpu_t *c) { c->x[0][0] = bd(m_atan2(xd(c->x[0][0]), xd(c->x[1][0]))); c->x[0][1] = 0; }
API f64 m_sinh(f64);
void imp_api_ms_win_crt_math_l1_1_0_sinh(cpu_t *c) { c->x[0][0] = bd(m_sinh(xd(c->x[0][0]))); c->x[0][1] = 0; }
API f64 m_cosh(f64);
void imp_api_ms_win_crt_math_l1_1_0_cosh(cpu_t *c) { c->x[0][0] = bd(m_cosh(xd(c->x[0][0]))); c->x[0][1] = 0; }
API f64 m_tanh(f64);
void imp_api_ms_win_crt_math_l1_1_0_tanh(cpu_t *c) { c->x[0][0] = bd(m_tanh(xd(c->x[0][0]))); c->x[0][1] = 0; }
API f64 m_exp(f64);
void imp_api_ms_win_crt_math_l1_1_0_exp(cpu_t *c) { c->x[0][0] = bd(m_exp(xd(c->x[0][0]))); c->x[0][1] = 0; }
API f64 m_log(f64);
void imp_api_ms_win_crt_math_l1_1_0_log(cpu_t *c) { c->x[0][0] = bd(m_log(xd(c->x[0][0]))); c->x[0][1] = 0; }
API f64 m_log10(f64);
void imp_api_ms_win_crt_math_l1_1_0_log10(cpu_t *c) { c->x[0][0] = bd(m_log10(xd(c->x[0][0]))); c->x[0][1] = 0; }
API f64 m_pow(f64, f64);
void imp_api_ms_win_crt_math_l1_1_0_pow(cpu_t *c) { c->x[0][0] = bd(m_pow(xd(c->x[0][0]), xd(c->x[1][0]))); c->x[0][1] = 0; }
API f32 m_sinf(f32);
void imp_api_ms_win_crt_math_l1_1_0_sinf(cpu_t *c) { c->x[0][0] = bf(m_sinf(xf(c->x[0][0]))); c->x[0][1] = 0; }
API f32 m_cosf(f32);
void imp_api_ms_win_crt_math_l1_1_0_cosf(cpu_t *c) { c->x[0][0] = bf(m_cosf(xf(c->x[0][0]))); c->x[0][1] = 0; }
API f32 m_tanf(f32);
void imp_api_ms_win_crt_math_l1_1_0_tanf(cpu_t *c) { c->x[0][0] = bf(m_tanf(xf(c->x[0][0]))); c->x[0][1] = 0; }
API f32 m_asinf(f32);
void imp_api_ms_win_crt_math_l1_1_0_asinf(cpu_t *c) { c->x[0][0] = bf(m_asinf(xf(c->x[0][0]))); c->x[0][1] = 0; }
API f32 m_acosf(f32);
void imp_api_ms_win_crt_math_l1_1_0_acosf(cpu_t *c) { c->x[0][0] = bf(m_acosf(xf(c->x[0][0]))); c->x[0][1] = 0; }
API f32 m_atanf(f32);
void imp_api_ms_win_crt_math_l1_1_0_atanf(cpu_t *c) { c->x[0][0] = bf(m_atanf(xf(c->x[0][0]))); c->x[0][1] = 0; }
API f32 m_atan2f(f32, f32);
void imp_api_ms_win_crt_math_l1_1_0_atan2f(cpu_t *c) { c->x[0][0] = bf(m_atan2f(xf(c->x[0][0]), xf(c->x[1][0]))); c->x[0][1] = 0; }
API f32 m_sinhf(f32);
void imp_api_ms_win_crt_math_l1_1_0_sinhf(cpu_t *c) { c->x[0][0] = bf(m_sinhf(xf(c->x[0][0]))); c->x[0][1] = 0; }
API f32 m_coshf(f32);
void imp_api_ms_win_crt_math_l1_1_0_coshf(cpu_t *c) { c->x[0][0] = bf(m_coshf(xf(c->x[0][0]))); c->x[0][1] = 0; }
API f32 m_tanhf(f32);
void imp_api_ms_win_crt_math_l1_1_0_tanhf(cpu_t *c) { c->x[0][0] = bf(m_tanhf(xf(c->x[0][0]))); c->x[0][1] = 0; }
API f32 m_expf(f32);
void imp_api_ms_win_crt_math_l1_1_0_expf(cpu_t *c) { c->x[0][0] = bf(m_expf(xf(c->x[0][0]))); c->x[0][1] = 0; }
API f32 m_logf(f32);
void imp_api_ms_win_crt_math_l1_1_0_logf(cpu_t *c) { c->x[0][0] = bf(m_logf(xf(c->x[0][0]))); c->x[0][1] = 0; }
API f32 m_log10f(f32);
void imp_api_ms_win_crt_math_l1_1_0_log10f(cpu_t *c) { c->x[0][0] = bf(m_log10f(xf(c->x[0][0]))); c->x[0][1] = 0; }
API f32 m_powf(f32, f32);
void imp_api_ms_win_crt_math_l1_1_0_powf(cpu_t *c) { c->x[0][0] = bf(m_powf(xf(c->x[0][0]), xf(c->x[1][0]))); c->x[0][1] = 0; }
API i32 m__isnan(f64);
void imp_api_ms_win_crt_math_l1_1_0__isnan(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)m__isnan(xd(c->x[0][0])); }
API i32 m__finite(f64);
void imp_api_ms_win_crt_math_l1_1_0__finite(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)m__finite(xd(c->x[0][0])); }
API i16 m__dtest(void *);
void imp_api_ms_win_crt_math_l1_1_0__dtest(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)m__dtest((void *)(uintptr_t)rt_arg(c, 0)); }
API i64 t__time64(void *);
void imp_api_ms_win_crt_time_l1_1_0__time64(cpu_t *c) { c->r[0] = (uint64_t)t__time64((void *)(uintptr_t)rt_arg(c, 0)); }
API i32 t_clock(void);
void imp_api_ms_win_crt_time_l1_1_0_clock(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)t_clock(); }
API f64 t__difftime64(i64, i64);
void imp_api_ms_win_crt_time_l1_1_0__difftime64(cpu_t *c) { c->x[0][0] = bd(t__difftime64((i64)rt_arg(c, 0), (i64)rt_arg(c, 1))); c->x[0][1] = 0; }
API i32 t__gmtime64_s(void *, void *);
void imp_api_ms_win_crt_time_l1_1_0__gmtime64_s(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)t__gmtime64_s((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API i32 t__localtime64_s(void *, void *);
void imp_api_ms_win_crt_time_l1_1_0__localtime64_s(cpu_t *c) { c->r[0] = (uint64_t)(uint32_t)t__localtime64_s((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API void * t__gmtime64(void *);
void imp_api_ms_win_crt_time_l1_1_0__gmtime64(cpu_t *c) { c->r[0] = (uint64_t)(uintptr_t)t__gmtime64((void *)(uintptr_t)rt_arg(c, 0)); }
API void * t__localtime64(void *);
void imp_api_ms_win_crt_time_l1_1_0__localtime64(cpu_t *c) { c->r[0] = (uint64_t)(uintptr_t)t__localtime64((void *)(uintptr_t)rt_arg(c, 0)); }
API i64 t__mkgmtime64(void *);
void imp_api_ms_win_crt_time_l1_1_0__mkgmtime64(cpu_t *c) { c->r[0] = (uint64_t)t__mkgmtime64((void *)(uintptr_t)rt_arg(c, 0)); }
API i64 t__mktime64(void *);
void imp_api_ms_win_crt_time_l1_1_0__mktime64(cpu_t *c) { c->r[0] = (uint64_t)t__mktime64((void *)(uintptr_t)rt_arg(c, 0)); }
API void t__ftime64(void *);
void imp_api_ms_win_crt_time_l1_1_0__ftime64(cpu_t *c) { t__ftime64((void *)(uintptr_t)rt_arg(c, 0)); }
API u64 t_strftime(void *, u64, void *, void *);
void imp_api_ms_win_crt_time_l1_1_0_strftime(cpu_t *c) { c->r[0] = (uint64_t)t_strftime((void *)(uintptr_t)rt_arg(c, 0), (u64)rt_arg(c, 1), (void *)(uintptr_t)rt_arg(c, 2), (void *)(uintptr_t)rt_arg(c, 3)); }
API void v_std_exception_copy(void *, void *);
void imp_VCRUNTIME140___std_exception_copy(cpu_t *c) { v_std_exception_copy((void *)(uintptr_t)rt_arg(c, 0), (void *)(uintptr_t)rt_arg(c, 1)); }
API void v_std_exception_destroy(void *);
void imp_VCRUNTIME140___std_exception_destroy(cpu_t *c) { v_std_exception_destroy((void *)(uintptr_t)rt_arg(c, 0)); }
API void v_std_type_info_destroy_list(void *);
void imp_VCRUNTIME140___std_type_info_destroy_list(cpu_t *c) { v_std_type_info_destroy_list((void *)(uintptr_t)rt_arg(c, 0)); }
#endif

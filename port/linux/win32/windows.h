/* The part of Win32 the port uses: windows and controls on Qt (launcher/win32_qt.cpp),
 * the rest on POSIX and SDL (src/win32.c). */
#ifndef REWRAITHED_WIN32_QT_H
#define REWRAITHED_WIN32_QT_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <wchar.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef int BOOL; typedef uint32_t DWORD, UINT; typedef int32_t LONG; typedef uint16_t WORD; typedef uint8_t BYTE;
typedef uintptr_t WPARAM, UINT_PTR, DWORD_PTR; typedef intptr_t LPARAM, LRESULT, INT_PTR;
typedef void *LPVOID, *HANDLE, *HINSTANCE, *HMODULE, *HMENU, *HFONT, *HDC, *HBRUSH, *HCURSOR, *HICON, *HGDIOBJ;
typedef struct PortWindow *HWND; typedef wchar_t WCHAR, *PWSTR, *LPWSTR; typedef const wchar_t *LPCWSTR;
typedef struct { LONG left, top, right, bottom; } RECT;
typedef struct { LONG cx, cy; } SIZE;
typedef struct { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; } MSG;
#define WINAPI
#define CALLBACK
#define TRUE 1
#define FALSE 0
#define INFINITE 0xFFFFFFFFu
#define MAX_PATH 1024
typedef LRESULT (*WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef BOOL (*WNDENUMPROC)(HWND, LPARAM);
typedef DWORD (*LPTHREAD_START_ROUTINE)(void *);
typedef struct { UINT style; WNDPROC lpfnWndProc; HINSTANCE hInstance; HICON hIcon; HCURSOR hCursor;
    HBRUSH hbrBackground; LPCWSTR lpszClassName; } WNDCLASSW;
typedef struct { LONG lfHeight, lfWeight; } LOGFONTW;
typedef struct { UINT cbSize; LOGFONTW lfMessageFont; } NONCLIENTMETRICSW;
typedef struct { WORD dmSize; DWORD dmPelsWidth, dmPelsHeight, dmDisplayFrequency; } DEVMODEW, DEVMODEA;
typedef struct { DWORD cb; } STARTUPINFOW, STARTUPINFOA;
typedef struct { HANDLE hProcess, hThread; DWORD dwProcessId; } PROCESS_INFORMATION;
#define LOWORD(v) ((int)((uintptr_t)(v) & 0xFFFF))
#define HIWORD(v) ((int)(((uintptr_t)(v) >> 16) & 0xFFFF))
#define MAKEWPARAM(l, h) ((WPARAM)(((l) & 0xFFFF) | ((uintptr_t)(h) << 16)))
#define MAKEINTRESOURCE(i) (i)
#define IDI_APPLICATION 0
enum { WM_NULL = 0, WM_DESTROY = 2, WM_SETREDRAW = 0xB, WM_PAINT = 0xF, WM_CLOSE = 0x10, WM_SETFONT = 0x30,
    WM_NOTIFY = 0x4E,
    WM_KEYDOWN = 0x100, WM_SYSKEYDOWN = 0x104, WM_COMMAND = 0x111, WM_CTLCOLORSTATIC = 0x138, WM_APP = 0x8000,
    EM_LIMITTEXT = 0xC5, EM_SETLIMITTEXT = 0xC5, BM_GETCHECK = 0xF0, BM_SETCHECK = 0xF1,
    CB_ADDSTRING = 0x143, CB_DELETESTRING = 0x144, CB_GETCOUNT = 0x146, CB_GETCURSEL = 0x147, CB_GETLBTEXT = 0x148,
    CB_SETCURSEL = 0x14E,
    LB_ADDSTRING = 0x180, LB_RESETCONTENT = 0x184, LB_SETCURSEL = 0x186, LB_GETCURSEL = 0x188,
    LB_SETCOLUMNWIDTH = 0x195, LB_GETITEMDATA = 0x199, LB_SETITEMDATA = 0x19A,
    TTM_SETDELAYTIME = 0x403, TTM_SETMAXTIPWIDTH = 0x418, TTM_ADDTOOLW = 0x432 };
enum { BN_CLICKED = 0, CBN_SELCHANGE = 1, LBN_SELCHANGE = 1, LBN_DBLCLK = 2, EN_CHANGE = 0x300, BST_UNCHECKED = 0,
    BST_CHECKED = 1, TTDT_AUTOPOP = 2 };
#define WS_OVERLAPPED 0u
#define WS_POPUP 0x80000000u
#define WS_CHILD 0x40000000u
#define WS_VISIBLE 0x10000000u
#define WS_DISABLED 0x08000000u
#define WS_CAPTION 0x00C00000u
#define WS_BORDER 0x00800000u
#define WS_VSCROLL 0x00200000u
#define WS_HSCROLL 0x00100000u
#define WS_SYSMENU 0x00080000u
#define WS_MINIMIZEBOX 0x00020000u
#define WS_TABSTOP 0x00010000u
#define WS_EX_DLGMODALFRAME 1u
#define WS_EX_TOPMOST 8u
#define CW_USEDEFAULT ((int)0x80000000)
enum { BS_PUSHBUTTON = 0, BS_DEFPUSHBUTTON = 1, BS_CHECKBOX = 2, BS_AUTOCHECKBOX = 3, BS_GROUPBOX = 7, SS_CENTER = 1,
    SS_RIGHT = 2, SS_NOTIFY = 0x100, SS_CENTERIMAGE = 0x200,
    SS_ENDELLIPSIS = 0x4000, SS_PATHELLIPSIS = 0x8000, ES_PASSWORD = 0x20, ES_AUTOHSCROLL = 0x80,
    CBS_DROPDOWNLIST = 3, LBS_NOTIFY = 1, LBS_NOINTEGRALHEIGHT = 0x100, LBS_MULTICOLUMN = 0x200 };
enum { MB_OK = 0, MB_YESNOCANCEL = 3, MB_YESNO = 4, MB_ICONERROR = 0x10, MB_ICONQUESTION = 0x20,
    MB_ICONWARNING = 0x30, MB_ICONINFORMATION = 0x40, MB_DEFBUTTON2 = 0x100,
    IDOK = 1, IDCANCEL = 2, IDYES = 6, IDNO = 7 };
enum { SW_SHOWNORMAL = 1, SW_SHOW = 5, COLOR_BTNFACE = 15, IDC_ARROW = 0, IDC_WAIT = 1, LOGPIXELSY = 90,
    SM_CXVSCROLL = 2, FW_BOLD = 700, TRANSPARENT = 1, SPI_GETNONCLIENTMETRICS = 41,
    PM_REMOVE = 1, GW_OWNER = 4, RDW_INVALIDATE = 1, RDW_ERASE = 4, RDW_UPDATENOW = 0x100, RDW_FRAME = 0x400,
    CREATE_NO_WINDOW = 0x8000000, CP_ACP = 0, CP_UTF8 = 65001 };
#define WAIT_OBJECT_0 0u
#define ENUM_CURRENT_SETTINGS 0xFFFFFFFFu
enum { VK_BACK = 8, VK_TAB = 9, VK_RETURN = 13, VK_SHIFT = 16, VK_CONTROL, VK_MENU, VK_CAPITAL = 20, VK_ESCAPE = 27,
    VK_SPACE = 32, VK_PRIOR, VK_NEXT, VK_END, VK_HOME, VK_LEFT, VK_UP, VK_RIGHT, VK_DOWN,
    VK_INSERT = 45, VK_DELETE, VK_NUMPAD0 = 0x60, VK_NUMPAD9 = 0x69, VK_MULTIPLY, VK_ADD, VK_SUBTRACT = 0x6D,
    VK_DECIMAL, VK_DIVIDE, VK_F1 = 0x70, VK_F11 = 0x7A, VK_F12,
    VK_OEM_1 = 0xBA, VK_OEM_PLUS, VK_OEM_COMMA, VK_OEM_MINUS, VK_OEM_PERIOD, VK_OEM_2, VK_OEM_3, VK_OEM_4 = 0xDB,
    VK_OEM_5, VK_OEM_6, VK_OEM_7 };
HWND CreateWindowExW(DWORD ex, LPCWSTR cls, LPCWSTR text, DWORD style, int x, int y, int w, int h, HWND parent,
    HMENU id, HINSTANCE inst, LPVOID param);
#define CreateWindowW(c, t, s, x, y, w, h, p, m, i, l) CreateWindowExW(0, c, t, s, x, y, w, h, p, m, i, l)
WORD RegisterClassW(const WNDCLASSW *wc);
BOOL GetClassInfoW(HINSTANCE inst, LPCWSTR cls, WNDCLASSW *wc);
LRESULT SendMessageW(HWND, UINT, WPARAM, LPARAM);
BOOL PostMessageW(HWND, UINT, WPARAM, LPARAM);
LRESULT SendDlgItemMessageW(HWND, int, UINT, WPARAM, LPARAM);
LRESULT DefWindowProcW(HWND, UINT, WPARAM, LPARAM);
void PostQuitMessage(int);
BOOL GetMessageW(MSG *, HWND, UINT, UINT);
BOOL PeekMessageW(MSG *, HWND, UINT, UINT, UINT);
BOOL IsDialogMessageW(HWND, MSG *);
BOOL TranslateMessage(const MSG *);
LRESULT DispatchMessageW(const MSG *);
HWND GetDlgItem(HWND, int);
BOOL CheckDlgButton(HWND, int, UINT);
UINT IsDlgButtonChecked(HWND, int);
UINT GetDlgItemTextW(HWND, int, wchar_t *, int);
BOOL SetDlgItemTextW(HWND, int, LPCWSTR);
BOOL SetWindowTextW(HWND, LPCWSTR);
BOOL SetWindowTextA(HWND, const char *);
int GetWindowTextW(HWND, wchar_t *, int);
BOOL DestroyWindow(HWND);
BOOL ShowWindow(HWND, int);
BOOL UpdateWindow(HWND);
BOOL EnableWindow(HWND, BOOL);
BOOL IsWindowEnabled(HWND);
BOOL IsWindow(HWND);
BOOL IsWindowVisible(HWND);
HWND SetFocus(HWND);
BOOL SetForegroundWindow(HWND);
BOOL GetWindowRect(HWND, RECT *);
BOOL AdjustWindowRect(RECT *, DWORD, BOOL);
BOOL RedrawWindow(HWND, const RECT *, HANDLE, UINT);
BOOL EnumWindows(WNDENUMPROC, LPARAM);
DWORD GetWindowThreadProcessId(HWND, DWORD *);
HWND GetWindow(HWND, UINT);
BOOL AllowSetForegroundWindow(DWORD);
int MessageBoxW(HWND, LPCWSTR, LPCWSTR, UINT);
HCURSOR LoadCursor(HINSTANCE, int);
HCURSOR SetCursor(HCURSOR);
HICON LoadIcon(HINSTANCE, int);
HFONT CreateFontIndirectW(const LOGFONTW *);
int GetObjectW(HGDIOBJ, int, void *);
BOOL DeleteObject(HGDIOBJ);
HGDIOBJ SelectObject(HDC, HGDIOBJ);
HDC GetDC(HWND);
int ReleaseDC(HWND, HDC);
int GetDeviceCaps(HDC, int);
BOOL GetTextExtentPoint32W(HDC, LPCWSTR, int, SIZE *);
int SetBkMode(HDC, int);
HBRUSH GetSysColorBrush(int);
int GetSystemMetrics(int);
BOOL SystemParametersInfoW(UINT, UINT, void *, UINT);
BOOL EnumDisplaySettingsW(LPCWSTR, DWORD, DEVMODEW *);
BOOL SetProcessDPIAware(void);
static inline HMODULE GetModuleHandleW(LPCWSTR n) { (void)n; return NULL; }
DWORD GetModuleFileNameW(HMODULE, wchar_t *, DWORD);
BOOL CreateProcessW(LPCWSTR app, wchar_t *cmd, void *, void *, BOOL, DWORD, void *, LPCWSTR dir, STARTUPINFOW *,
    PROCESS_INFORMATION *);
HANDLE CreateThread(void *, size_t, LPTHREAD_START_ROUTINE, void *, DWORD, DWORD *);
DWORD WaitForSingleObject(HANDLE, DWORD);
BOOL CloseHandle(HANDLE);
void Sleep(DWORD);
DWORD GetTickCount(void);
int MultiByteToWideChar(UINT, DWORD, const char *, int, wchar_t *, int);
int WideCharToMultiByte(UINT, DWORD, LPCWSTR, int, char *, int, const char *, BOOL *);
static inline int MulDiv(int a, int b, int c) { return (int)(((int64_t)a * b + c / 2) / c); }
#define SecureZeroMemory(p, n) explicit_bzero(p, n)
#ifndef _stricmp
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#endif
/* --- files; paths may have backslashes and another case --- */
typedef struct { DWORD dwFileAttributes, nFileSizeHigh, nFileSizeLow; char cFileName[256]; } WIN32_FIND_DATAA;
typedef WIN32_FIND_DATAA WIN32_FILE_ATTRIBUTE_DATA;
#define INVALID_HANDLE_VALUE ((HANDLE)-1)
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFu
enum { FILE_ATTRIBUTE_DIRECTORY = 16, GetFileExInfoStandard = 0, MOVEFILE_REPLACE_EXISTING = 1, OPEN_EXISTING = 3 };
#define GENERIC_READ 1
#define GENERIC_WRITE 2
int port_host_path(const char *path, char *out);
DWORD GetModuleFileNameA(HMODULE, char *, DWORD);
DWORD GetFileAttributesA(const char *);
BOOL GetFileAttributesExA(const char *, int, void *);
BOOL CreateDirectoryA(const char *, void *);
BOOL MoveFileExA(const char *, const char *, DWORD);
BOOL DeleteFileA(const char *);
BOOL RemoveDirectoryA(const char *);
BOOL GetDiskFreeSpaceExA(const char *, void *, void *, void *);
HANDLE FindFirstFileA(const char *, WIN32_FIND_DATAA *);
BOOL FindNextFileA(HANDLE, WIN32_FIND_DATAA *);
BOOL FindClose(HANDLE);
/* --- pipes: Discord's socket --- */
HANDLE CreateFileA(const char *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
BOOL PeekNamedPipe(HANDLE, void *, DWORD, DWORD *, DWORD *, DWORD *);
BOOL ReadFile(HANDLE, void *, DWORD, DWORD *, void *);
BOOL WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
/* --- system --- */
typedef enum { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE } HKEY;
enum { ERROR_SUCCESS = 0, RRF_RT_REG_SZ = 2, RRF_SUBKEY_WOW6464KEY = 0x10000, THREAD_PRIORITY_BELOW_NORMAL = -1,
    MEM_COMMIT = 0x1000, MEM_RESERVE = 0x2000, PAGE_READWRITE = 4 };
LONG RegGetValueA(HKEY, const char *key, const char *value, DWORD, DWORD *, void *, DWORD *);
BOOL CreateProcessA(const char *, char *, void *, void *, BOOL, DWORD, void *, const char *, STARTUPINFOA *,
    PROCESS_INFORMATION *);
BOOL GetExitCodeProcess(HANDLE, DWORD *);
BOOL EnumDisplaySettingsA(const char *, DWORD, DEVMODEA *);
void *VirtualAlloc(void *, size_t, DWORD, DWORD);
DWORD GetCurrentProcessId(void);
static inline unsigned GetSystemDirectoryA(char *out, UINT size) { (void)size; *out = 0; return 0; }
static inline unsigned long GetLastError(void) { return 0; }
static inline BOOL SetThreadPriority(HANDLE h, int p) { (void)h; (void)p; return TRUE; }
typedef struct { DWORD dwOSVersionInfoSize, dwMajorVersion, dwBuildNumber; } OSVERSIONINFOW;
static inline void *GetProcAddress(HMODULE m, const char *n) { (void)m; (void)n; return NULL; }
typedef struct { uint64_t QuadPart; } LARGE_INTEGER, ULARGE_INTEGER;
BOOL QueryPerformanceCounter(LARGE_INTEGER *);
BOOL QueryPerformanceFrequency(LARGE_INTEGER *);
typedef struct PortLock { void *mutex; } CRITICAL_SECTION;
#define EnterCriticalSection port_lock /* PsyQ has functions of these names */
#define LeaveCriticalSection port_unlock
void InitializeCriticalSection(CRITICAL_SECTION *);
void EnterCriticalSection(CRITICAL_SECTION *);
void LeaveCriticalSection(CRITICAL_SECTION *);
#define InterlockedIncrement(p) __sync_add_and_fetch(p, 1)
#define InterlockedDecrement(p) __sync_sub_and_fetch(p, 1)
#ifndef __cplusplus
#define min(a, b) (((a) < (b)) ? (a) : (b))
#define max(a, b) (((a) > (b)) ? (a) : (b))
#endif
#ifndef __cplusplus /* Windows reads %s in a wide format as a wide string */
int port_swprintf(wchar_t *out, size_t size, const wchar_t *format, ...);
#define swprintf port_swprintf
#define _snwprintf port_swprintf
#endif
#ifdef __cplusplus
}
#endif
#endif

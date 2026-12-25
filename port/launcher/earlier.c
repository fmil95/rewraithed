/*
 * Earlier areas and Lost Levels windows (earlier.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "defiance_level.h"
#include "find_folder.h"
#include "game_folders.h"
#include "earlier.h"
#include "lost_levels.h"
#include "proto_areas.h"
#include "proto_disc.h"

#include <commctrl.h>
#include <shlobj.h>

#define MAX_DATES   32
#define MAX_UNITS   1024
#define WM_APP_DONE (WM_APP + 20)

enum { ID_DATE = 600, ID_MAPS, ID_NOTE, ID_LOAD, ID_CANCEL };

void earlier_date_text(const char *date, wchar_t *out, int size)
{
    static const wchar_t *const months[] = {
        L"Jan", L"Feb", L"Mar", L"Apr", L"May", L"Jun", L"Jul", L"Aug", L"Sep", L"Oct", L"Nov", L"Dec",
    };
    int y, m, d;

    if (strcmp(date, "lost") == 0)
    {
        _snwprintf(out, size, L"Lost Levels");
    }
    else if ((sscanf(date, "%d-%d-%d", &y, &m, &d) == 3) && (m >= 1) && (m <= 12))
    {
        _snwprintf(out, size, L"%s %d, %d", months[m - 1], d, y);
    }
    else
    {
        _snwprintf(out, size, L"%hs", date);
    }

    out[size - 1] = L'\0';
}

#define S(v) MulDiv((v), dpi, 96)
#define CHILD(cls, text, style, x, y, w, h, id) \
    CreateWindowW(cls, text, WS_CHILD | WS_VISIBLE | (style), S(x), S(y), S(w), S(h), hwnd, (HMENU)(INT_PTR)(id), inst, NULL)
#define FONT(w) SendMessageW((w), WM_SETFONT, (WPARAM)font, TRUE)

/* a popup window of the given client size near the owner */
static HWND popup(HWND owner, const wchar_t *cls, WNDPROC proc, const wchar_t *title, int w, int h, int dpi)
{
    HINSTANCE inst = GetModuleHandleW(NULL);
    WNDCLASSW wc;
    RECT r;
    RECT o;

    if (!GetClassInfoW(inst, cls, &wc))
    {
        memset(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = proc;
        wc.hInstance = inst;
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = cls;
        RegisterClassW(&wc);
    }

    r.left = 0;
    r.top = 0;
    r.right = S(w);
    r.bottom = S(h);
    AdjustWindowRect(&r, WS_CAPTION | WS_SYSMENU, FALSE);
    GetWindowRect(owner, &o);

    return CreateWindowExW(WS_EX_DLGMODALFRAME, cls, title, WS_CAPTION | WS_SYSMENU | WS_POPUP,
        o.left + S(30), o.top + S(20), r.right - r.left, r.bottom - r.top, owner, NULL, inst, NULL);
}

/* runs the window's messages until *done is set */
static void modal_loop(HWND owner, HWND hwnd, volatile int *done, int escapeCloses)
{
    MSG msg;

    EnableWindow(owner, FALSE);
    ShowWindow(hwnd, SW_SHOW);

    while (!*done)
    {
        if (!GetMessageW(&msg, NULL, 0, 0))
        {
            /* the launcher is quitting: leave it for its own loop */
            PostQuitMessage((int)msg.wParam);
            *done = -1;
            break;
        }

        if (escapeCloses && (msg.message == WM_KEYDOWN) && (msg.wParam == VK_ESCAPE))
        {
            *done = -1;
            continue;
        }

        if (!IsDialogMessageW(hwnd, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    EnableWindow(owner, TRUE);
    DestroyWindow(hwnd);
    SetForegroundWindow(owner);
}

/* --- a window while something works (it can't be stopped halfway) --- */

typedef int (*Work)(ProtoAreasProgress progress, void *ctx, char *report, size_t reportSize);

typedef struct
{
    HWND window;
    HWND status;
    volatile int done;
    Work work;
    int result;
    char report[4096];
} WorkState;

static WorkState *ws;

static void work_progress(void *ctx, const char *text)
{
    WorkState *state = (WorkState *)ctx;

    SetWindowTextA(state->status, text);
}

static DWORD WINAPI work_thread(void *param)
{
    WorkState *state = (WorkState *)param;

    state->result = state->work(work_progress, state, state->report, sizeof(state->report));
    PostMessageW(state->window, WM_APP_DONE, 0, 0);

    return 0;
}

static LRESULT CALLBACK work_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_APP_DONE)
    {
        ws->done = 1;
        return 0;
    }

    if (msg == WM_CLOSE)
    {
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* Runs `work` on a thread with a window that shows its progress; its result,
 * and its report in `report` */
static int run_work(HWND owner, const wchar_t *title, const wchar_t *intro, const wchar_t *first, Work work,
    char *report, size_t reportSize, HFONT font, int dpi)
{
    static WorkState state;
    HINSTANCE inst = GetModuleHandleW(NULL);
    HANDLE thread;
    HWND hwnd;
    HWND c;

    memset(&state, 0, sizeof(state));
    ws = &state;
    state.work = work;

    hwnd = popup(owner, L"RewraithedWork", work_proc, title, 420, 96, dpi);
    state.window = hwnd;

    c = CHILD(L"STATIC", intro, 0, 16, 12, 388, 36, 0);
    FONT(c);
    state.status = CHILD(L"STATIC", first, SS_ENDELLIPSIS, 16, 56, 388, 24, 0);
    FONT(state.status);

    thread = CreateThread(NULL, 0, work_thread, &state, 0, NULL);

    if (thread == NULL)
    {
        DestroyWindow(hwnd);
        return 0;
    }

    modal_loop(owner, hwnd, &state.done, 0);
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
    snprintf(report, reportSize, "%s", state.report);

    return state.result;
}

/* --- Load Earlier Areas --- */

typedef struct
{
    char dates[MAX_DATES][PROTO_DATE_SIZE];
    int formats[MAX_DATES];
    int dateCount;
    char units[MAX_UNITS][PROTO_UNIT_SIZE];
    char startable[MAX_UNITS];
    int unitCount;
    HWND dateList;
    HWND mapList;
    HWND note;
    HWND load;
    int date;
    int chosen;             /* the map chosen with Load */
    volatile int done;      /* 1 Load, -1 cancel */
} LoadState;

static LoadState *ls;

static void add_unit(void *ctx, const char *unit, int startable)
{
    LoadState *state = (LoadState *)ctx;

    if (state->unitCount < MAX_UNITS)
    {
        state->startable[state->unitCount] = (char)startable;
        snprintf(state->units[state->unitCount++], PROTO_UNIT_SIZE, "%s", unit);
    }
}

/* Load needs a map Raziel can start in; the note says why not */
static void update_load_button(void)
{
    int sel = (int)SendMessageW(ls->mapList, LB_GETCURSEL, 0, 0);
    int ok = (ls->formats[ls->date] == 1) && (sel >= 0) && (sel < ls->unitCount) && ls->startable[sel];

    if ((ls->formats[ls->date] == 1) && (sel >= 0) && (sel < ls->unitCount) && !ls->startable[sel])
    {
        wchar_t text[160];

        _snwprintf(text, 160, L"%hs has no place for Raziel to start in: walk into it from a map next to it.",
            ls->units[sel]);
        text[159] = L'\0';
        SetWindowTextW(ls->note, text);
    }
    else if (ls->formats[ls->date] == 1)
    {
        wchar_t text[96];

        _snwprintf(text, 96, L"%d maps. Choose one to start in, then Load.", ls->unitCount);
        text[95] = L'\0';
        SetWindowTextW(ls->note, text);
    }

    EnableWindow(ls->load, ok);
}

/* the maps of the chosen prototype; `select` is selected if it's one */
static void show_maps(const char *select)
{
    int i;

    ls->unitCount = 0;
    ls->formats[ls->date] = proto_areas_read(ls->dates[ls->date], add_unit, NULL, ls);

    SendMessageW(ls->mapList, WM_SETREDRAW, FALSE, 0);
    SendMessageW(ls->mapList, LB_RESETCONTENT, 0, 0);

    for (i = 0; i < ls->unitCount; i++)
    {
        wchar_t text[PROTO_UNIT_SIZE];

        MultiByteToWideChar(CP_UTF8, 0, ls->units[i], -1, text, PROTO_UNIT_SIZE);
        SendMessageW(ls->mapList, LB_ADDSTRING, 0, (LPARAM)text);

        if ((select != NULL) && (_stricmp(select, ls->units[i]) == 0))
        {
            SendMessageW(ls->mapList, LB_SETCURSEL, i, 0);
        }
    }

    SendMessageW(ls->mapList, WM_SETREDRAW, TRUE, 0);
    RedrawWindow(ls->mapList, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_UPDATENOW);

    if (ls->formats[ls->date] != 1)
    {
        SetWindowTextW(ls->note, L"This prototype's maps are in an older level format than the game's, "
            L"so the game can't load them.");
    }

    update_load_button();
}

static LRESULT CALLBACK load_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_COMMAND)
    {
        int id = LOWORD(wp);
        int code = HIWORD(wp);

        if ((id == ID_DATE) && (code == CBN_SELCHANGE))
        {
            ls->date = (int)SendMessageW(ls->dateList, CB_GETCURSEL, 0, 0);
            show_maps(NULL);
        }
        else if ((id == ID_MAPS) && (code == LBN_SELCHANGE))
        {
            update_load_button();
        }
        else if (((id == ID_MAPS) && (code == LBN_DBLCLK)) || (id == ID_LOAD))
        {
            if (IsWindowEnabled(ls->load))
            {
                ls->chosen = (int)SendMessageW(ls->mapList, LB_GETCURSEL, 0, 0);
                ls->done = 1;
            }
        }
        else if (id == ID_CANCEL)
        {
            ls->done = -1;
        }

        return 0;
    }

    if (msg == WM_CLOSE)
    {
        ls->done = -1;
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* Extracts the prototypes that aren't yet, unless the drive has no room for them and
 * the user would rather not */
static void extract(HWND owner, char *report, size_t reportSize, HFONT font, int dpi)
{
    char folder[FOLDER_PATH];
    int needed;
    int available;

    report[0] = '\0';

    if (!proto_areas_space(&needed, &available, folder, sizeof(folder)))
    {
        wchar_t text[1000];

        _snwprintf(text, 1000, L"There isn't enough drive space to unpack the prototypes.\n\nThey need %.1f GB, and the "
            L"drive of this folder has %.1f GB free:\n%hs\n\nUnpack as many as fit anyway?",
            needed / 1024.0, available / 1024.0, folder);
        text[999] = L'\0';

        if (MessageBoxW(owner, text, L"Load Earlier Areas", MB_ICONWARNING | MB_YESNO | MB_DEFBUTTON2) != IDYES)
        {
            return;
        }
    }

    run_work(owner, L"Load Earlier Areas", L"Looking for prototypes to extract. This can take some minutes "
        L"the first time: each prototype's disc is unpacked, then its maps are copied out.",
        L"Looking for the prototypes...", proto_areas_extract, report, reportSize, font, dpi);
}

/* find_folder's check: the prototypes extracted from the folder chosen */
typedef struct
{
    HWND owner;
    HFONT font;
    int dpi;
    char *report;
    size_t reportSize;
} ExtractAgain;

static int extract_again(void *ctx)
{
    ExtractAgain *a = (ExtractAgain *)ctx;
    char dates[MAX_DATES][PROTO_DATE_SIZE];

    extract(a->owner, a->report, a->reportSize, a->font, a->dpi);

    return proto_areas_dates(dates, MAX_DATES) > 0;
}

int earlier_load_dialog(HWND owner, PortSettings *s, HFONT font, int dpi)
{
    HINSTANCE inst = GetModuleHandleW(NULL);
    LoadState *state = (LoadState *)calloc(1, sizeof(LoadState));
    HWND hwnd;
    HWND c;
    int i;
    int result = 0;
    int chosen = 0;

    if (state == NULL)
    {
        return 0;
    }

    /* the prototypes not extracted yet first (the others are skipped) */
    {
        char report[4096];
        wchar_t text[4500];

        extract(owner, report, sizeof(report), font, dpi);

        ls = state;
        state->dateCount = proto_areas_dates(state->dates, MAX_DATES);

        if (state->dateCount > MAX_DATES)
        {
            state->dateCount = MAX_DATES;
        }

        if (state->dateCount == 0)
        {
            ExtractAgain again;

            again.owner = owner;
            again.font = font;
            again.dpi = dpi;
            again.report = report;
            again.reportSize = sizeof(report);

            _snwprintf(text, 4500,
                L"No prototypes were found: their archives (.7z or .zip, with the date in their names, like "
                L"\"Legacy of Kain - Soul Reaver (Jun 18, 1999 prototype).7z\"), or their disc images (in "
                L"folders with any name).%hs%hs", report[0] ? "\n\n" : "", report);
            text[4499] = L'\0';

            if (!find_folder(owner, s, FOLDER_PROTO, L"Load Earlier Areas", text, extract_again, &again))
            {
                free(state);
                ls = NULL;
                return 0;
            }

            state->dateCount = proto_areas_dates(state->dates, MAX_DATES);

            if (state->dateCount > MAX_DATES)
            {
                state->dateCount = MAX_DATES;
            }
        }

        if (report[0] != '\0')
        {
            _snwprintf(text, 4500, L"What was found:\n\n%hs", report);
            text[4499] = L'\0';
            MessageBoxW(owner, text, L"Load Earlier Areas", MB_ICONINFORMATION);
        }
    }

    hwnd = popup(owner, L"RewraithedEarlier", load_proc, L"Load Earlier Areas", 340, 444, dpi);

    c = CHILD(L"STATIC", L"Prototype", SS_CENTERIMAGE, 16, 14, 70, 24, 0);
    FONT(c);
    state->dateList = CHILD(WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 92, 14, 232, 300, ID_DATE);
    FONT(state->dateList);

    c = CHILD(L"STATIC", L"Maps", SS_CENTERIMAGE, 16, 48, 70, 24, 0);
    FONT(c);
    state->mapList = CHILD(L"LISTBOX", L"", LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | LBS_MULTICOLUMN | WS_HSCROLL | WS_BORDER | WS_TABSTOP,
        16, 74, 308, 284, ID_MAPS);
    FONT(state->mapList);
    SendMessageW(state->mapList, LB_SETCOLUMNWIDTH, S(76), 0);

    state->note = CHILD(L"STATIC", L"", 0, 16, 364, 308, 34, ID_NOTE);
    FONT(state->note);

    state->load = CHILD(L"BUTTON", L"Load", WS_TABSTOP | BS_DEFPUSHBUTTON, 148, 404, 84, 30, ID_LOAD);
    FONT(state->load);
    c = CHILD(L"BUTTON", L"Cancel", WS_TABSTOP | BS_PUSHBUTTON, 240, 404, 84, 30, ID_CANCEL);
    FONT(c);

    for (i = 0; i < state->dateCount; i++)
    {
        wchar_t text[48];

        earlier_date_text(state->dates[i], text, 32);

        if (proto_areas_read(state->dates[i], NULL, NULL, NULL) != 1)
        {
            wcscat(text, L" (older format)");
        }
        SendMessageW(state->dateList, CB_ADDSTRING, 0, (LPARAM)text);

        if (strcmp(state->dates[i], s->earlierAreas) == 0)
        {
            state->date = i;
            chosen = 1;
        }
    }

    /* the newest, unless one is chosen already */
    if (!chosen)
    {
        state->date = state->dateCount - 1;
    }

    SendMessageW(state->dateList, CB_SETCURSEL, state->date, 0);
    show_maps(chosen ? s->area : NULL);

    modal_loop(owner, hwnd, &state->done, 1);

    if (state->done == 1)
    {
        int sel = state->chosen;

        if ((sel >= 0) && (sel < state->unitCount) && (state->formats[state->date] == 1) && state->startable[sel])
        {
            snprintf(s->earlierAreas, sizeof(s->earlierAreas), "%s", state->dates[state->date]);
            snprintf(s->area, sizeof(s->area), "%s", state->units[sel]);
            result = 1;
        }
    }

    free(state);
    ls = NULL;

    return result;
}

/* --- Load Lost Levels --- */

static char remaster_folder[MAX_PATH];

static int convert_lost_levels(ProtoAreasProgress progress, void *ctx, char *report, size_t reportSize)
{
    return lost_levels_extract(remaster_folder, progress, ctx, report, reportSize);
}

/* the Remaster's folder, from Steam or chosen by hand */
static int find_remaster(HWND owner)
{
    BROWSEINFOW bi;
    PIDLIST_ABSOLUTE list;
    wchar_t chosen[MAX_PATH];
    char folder[MAX_PATH];

    if (lost_levels_find_remaster(remaster_folder, sizeof(remaster_folder)))
    {
        return 1;
    }

    if (MessageBoxW(owner, L"Soul Reaver 1 & 2 Remastered wasn't found in Steam's libraries. The Lost Levels come from "
        L"its files.\n\nChoose the folder it is installed in (Soul Reaver I-II)?", L"Load Lost Levels",
        MB_ICONQUESTION | MB_YESNO) != IDYES)
    {
        return 0;
    }

    memset(&bi, 0, sizeof(bi));
    bi.hwndOwner = owner;
    bi.lpszTitle = L"The folder Soul Reaver 1 & 2 Remastered is installed in (Soul Reaver I-II)";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    list = SHBrowseForFolderW(&bi);

    if (list == NULL)
    {
        return 0;
    }

    SHGetPathFromIDListW(list, chosen);
    CoTaskMemFree(list);
    WideCharToMultiByte(CP_ACP, 0, chosen, -1, folder, sizeof(folder), NULL, NULL);

    if (!lost_levels_check_remaster(folder, remaster_folder, sizeof(remaster_folder)))
    {
        MessageBoxW(owner, L"That folder doesn't have the Remaster's files (TEXTURES.BIG and the AREA folder, "
            L"in Soul Reaver I-II\\1).", L"Load Lost Levels", MB_ICONWARNING);
        return 0;
    }

    return 1;
}

typedef struct
{
    HWND list;
    HWND load;
    int chosen;
    volatile int done;
} LostState;

static LostState *lst;

static LRESULT CALLBACK lost_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_COMMAND)
    {
        int id = LOWORD(wp);
        int code = HIWORD(wp);
        int sel = (int)SendMessageW(lst->list, LB_GETCURSEL, 0, 0);
        int level = (sel >= 0) ? (int)SendMessageW(lst->list, LB_GETITEMDATA, sel, 0) : -1;

        if ((id == ID_MAPS) && (code == LBN_SELCHANGE))
        {
            EnableWindow(lst->load, level >= 0);
        }
        else if (((id == ID_MAPS) && (code == LBN_DBLCLK)) || (id == ID_LOAD))
        {
            if (level >= 0)
            {
                lst->chosen = level;
                lst->done = 1;
            }
        }
        else if (id == ID_CANCEL)
        {
            lst->done = -1;
        }

        return 0;
    }

    if (msg == WM_CLOSE)
    {
        lst->done = -1;
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wp, lp);
}

int lost_levels_convert(HWND owner, HFONT font, int dpi)
{
    char report[4096];

    if (!find_remaster(owner))
    {
        return 0;
    }

    if (!run_work(owner, L"Load Lost Levels", L"Converting the Lost Levels from Soul Reaver 1 & 2 Remastered, "
        L"once: their textures are laid out as the PlayStation's. This can take a minute or two.",
        L"Reading the Remaster's areas...", convert_lost_levels, report, sizeof(report), font, dpi))
    {
        wchar_t text[4300];

        _snwprintf(text, 4300, L"The Lost Levels couldn't be converted.\n\n%hs", report);
        text[4299] = L'\0';
        MessageBoxW(owner, text, L"Load Lost Levels", MB_ICONWARNING);
        return 0;
    }

    return 1;
}

/* Cathedral Pinnacle, from the Defiance Remaster: found in Steam's libraries
 * or chosen by hand, converted once (a moment) */
static int convert_defiance(HWND owner)
{
    char folder[MAX_PATH];
    char error[512];
    wchar_t text[800];

    if (defiance_converted())
    {
        return 1;
    }

    if (!defiance_find(folder, sizeof(folder)))
    {
        BROWSEINFOW bi;
        PIDLIST_ABSOLUTE list;
        wchar_t chosen[MAX_PATH];
        DWORD attr;
        char file[MAX_PATH];

        if (MessageBoxW(owner, L"Cathedral Pinnacle comes from Legacy of Kain: Defiance Remastered, which wasn't "
            L"found in Steam's libraries.\n\nChoose the folder it is installed in?", L"Load Lost Levels",
            MB_ICONQUESTION | MB_YESNO) != IDYES)
        {
            return 0;
        }

        memset(&bi, 0, sizeof(bi));
        bi.hwndOwner = owner;
        bi.lpszTitle = L"The folder Legacy of Kain: Defiance Remastered is installed in";
        bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
        CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
        list = SHBrowseForFolderW(&bi);

        if (list == NULL)
        {
            return 0;
        }

        SHGetPathFromIDListW(list, chosen);
        CoTaskMemFree(list);
        WideCharToMultiByte(CP_ACP, 0, chosen, -1, folder, sizeof(folder), NULL, NULL);
        snprintf(file, sizeof(file), "%s\\bigfile.x64.dat", folder);
        attr = GetFileAttributesA(file);

        if ((attr == INVALID_FILE_ATTRIBUTES) || (attr & FILE_ATTRIBUTE_DIRECTORY))
        {
            MessageBoxW(owner, L"That folder doesn't have the Defiance Remaster's files (bigfile.x64.dat).",
                L"Load Lost Levels", MB_ICONWARNING);
            return 0;
        }
    }

    {
        HCURSOR old = SetCursor(LoadCursor(NULL, IDC_WAIT));
        int ok = defiance_convert(folder, error, sizeof(error));

        SetCursor(old);

        if (ok)
        {
            return 1;
        }
    }

    _snwprintf(text, 800, L"Cathedral Pinnacle couldn't be converted.\n\n%hs", error);
    text[799] = L'\0';
    MessageBoxW(owner, text, L"Load Lost Levels", MB_ICONWARNING);
    return 0;
}

int lost_load_dialog(HWND owner, PortSettings *s, HFONT font, int dpi)
{
    HINSTANCE inst = GetModuleHandleW(NULL);
    LostState state;
    const char *group = "";
    HWND hwnd;
    HWND c;
    int i;

    if (!lost_levels_ready() && !lost_levels_convert(owner, font, dpi))
    {
        return 0;
    }

    memset(&state, 0, sizeof(state));
    state.chosen = -1;
    lst = &state;

    hwnd = popup(owner, L"RewraithedLost", lost_proc, L"Load Lost Levels", 340, 444, dpi);

    c = CHILD(L"STATIC", L"The cut areas that Soul Reaver 1 & 2 Remastered and Defiance Remastered bring back. "
        L"Choose one to start in:", 0, 16, 12, 308, 36, 0);
    FONT(c);
    state.list = CHILD(L"LISTBOX", L"", LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_VSCROLL | WS_BORDER | WS_TABSTOP,
        16, 54, 308, 292, ID_MAPS);
    FONT(state.list);

    c = CHILD(L"STATIC", L"Not done yet: the textures of their own objects (doors, levers, bosses), animated "
        L"textures, and sound.", 0, 16, 352, 308, 44, ID_NOTE);
    FONT(c);

    state.load = CHILD(L"BUTTON", L"Load", WS_TABSTOP | BS_DEFPUSHBUTTON, 148, 404, 84, 30, ID_LOAD);
    FONT(state.load);
    c = CHILD(L"BUTTON", L"Cancel", WS_TABSTOP | BS_PUSHBUTTON, 240, 404, 84, 30, ID_CANCEL);
    FONT(c);

    /* the group as a heading, then its levels */
    for (i = 0; i < LOST_LEVEL_COUNT; i++)
    {
        wchar_t text[96];
        int row;

        if (strcmp(group, lost_levels[i].group) != 0)
        {
            group = lost_levels[i].group;
            _snwprintf(text, 96, L"%hs", group);
            text[95] = L'\0';
            row = (int)SendMessageW(state.list, LB_ADDSTRING, 0, (LPARAM)text);
            SendMessageW(state.list, LB_SETITEMDATA, row, (LPARAM)-1);
        }

        _snwprintf(text, 96, L"      %hs", lost_levels[i].name);
        text[95] = L'\0';
        row = (int)SendMessageW(state.list, LB_ADDSTRING, 0, (LPARAM)text);
        SendMessageW(state.list, LB_SETITEMDATA, row, (LPARAM)i);

        if ((strcmp(s->earlierAreas, "lost") == 0) && (_stricmp(s->area, lost_levels[i].unit) == 0))
        {
            SendMessageW(state.list, LB_SETCURSEL, row, 0);
        }
    }

    EnableWindow(state.load, SendMessageW(state.list, LB_GETCURSEL, 0, 0) >= 0);
    modal_loop(owner, hwnd, &state.done, 1);
    lst = NULL;

    if ((state.done == 1) && (state.chosen >= 0) && (_stricmp(lost_levels[state.chosen].unit, DEFIANCE_UNIT) == 0) &&
        !convert_defiance(owner))
    {
        return 0;
    }

    if ((state.done == 1) && (state.chosen >= 0))
    {
        snprintf(s->earlierAreas, sizeof(s->earlierAreas), "lost");
        snprintf(s->area, sizeof(s->area), "%s", lost_levels[state.chosen].unit);
        return 1;
    }

    return 0;
}

#undef FONT
#undef CHILD
#undef S

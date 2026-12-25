/* The Win32 calls of port/shared, port/src/native and the launcher that are not windows
 * (those: launcher/win32_qt.cpp), on POSIX and SDL. */
#define _GNU_SOURCE
#include <windows.h>

#include <ctype.h>
#include <dirent.h>
#include <fnmatch.h>
#include <pthread.h>
#include <spawn.h>
#include <stdarg.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#include <SDL.h>

#undef fopen
#undef freopen

/* --- paths --- */

/* A Windows path as the file system has it: slashes, and each missing part by its name in
 * another case. A name found nowhere is kept, for new files. */
int port_host_path(const char *path, char *out)
{
    char copy[MAX_PATH];
    char *part, *state;
    size_t n;

    if (snprintf(copy, sizeof(copy), "%s", path) >= MAX_PATH)
    {
        return 0;
    }
    for (part = copy; *part; part++)
    {
        *part = (*part == '\\') ? '/' : *part;
    }
    strcpy(out, copy);
    if (access(out, F_OK) == 0)
    {
        return 1;
    }
    strcpy(out, (*copy == '/') ? "/" : "./");
    for (part = strtok_r(copy, "/", &state); part; part = strtok_r(NULL, "/", &state))
    {
        DIR *dir = NULL;
        struct dirent *item;

        n = strlen(out);
        if (n + NAME_MAX + 2 > MAX_PATH)
        {
            return 0;
        }
        strcpy(out + n, part);
        if (access(out, F_OK) != 0)
        {
            out[n] = 0;
            dir = opendir(out);
            while (dir && (item = readdir(dir)) && strcasecmp(item->d_name, part))
            {
            }
            strcpy(out + n, (dir && item) ? item->d_name : part);
            if (dir)
            {
                closedir(dir);
            }
        }
        strcat(out, *state ? "/" : "");
    }
    return 1;
}

FILE *port_fopen(const char *path, const char *mode)
{
    char file[MAX_PATH];
    return port_host_path(path, file) ? fopen(file, mode) : NULL;
}

FILE *port_freopen(const char *path, const char *mode, FILE *stream)
{
    char file[MAX_PATH];
    return port_host_path(path, file) ? freopen(file, mode, stream) : NULL;
}

int strcmpi(char *left, char *right) { return strcasecmp(left, right); }

/* In an AppImage, the AppImage's own path: settings, saves and discs are kept beside it. A
 * program started from another AppImage inherits its variables, but is not inside its folder. */
DWORD GetModuleFileNameA(HMODULE module, char *out, DWORD size)
{
    const char *folder = getenv("APPDIR"), *image = getenv("APPIMAGE");
    size_t length = folder ? strlen(folder) : 0;
    ssize_t n = readlink("/proc/self/exe", out, size - 1);

    (void)module;
    out[n < 0 ? 0 : n] = 0;
    if (image && length && strncmp(out, folder, length) == 0 && out[length] == '/')
    {
        snprintf(out, size, "%s", image);
    }
    for (char *p = out; *p; p++)
    {
        *p = (*p == '/') ? '\\' : *p;
    }
    return (DWORD)strlen(out);
}

BOOL GetFileAttributesExA(const char *path, int level, void *out)
{
    WIN32_FIND_DATAA *data = out;
    char file[MAX_PATH];
    struct stat st;

    (void)level;
    if (!port_host_path(path, file) || stat(file, &st) != 0)
    {
        return FALSE;
    }
    data->dwFileAttributes = S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : 0;
    data->nFileSizeHigh = (DWORD)((uint64_t)st.st_size >> 32);
    data->nFileSizeLow = (DWORD)st.st_size;
    return TRUE;
}

DWORD GetFileAttributesA(const char *path)
{
    WIN32_FIND_DATAA data;
    return GetFileAttributesExA(path, 0, &data) ? data.dwFileAttributes : INVALID_FILE_ATTRIBUTES;
}

BOOL CreateDirectoryA(const char *path, void *security)
{
    char file[MAX_PATH];
    (void)security;
    return port_host_path(path, file) && mkdir(file, 0755) == 0;
}

BOOL MoveFileExA(const char *from, const char *to, DWORD flags)
{
    char source[MAX_PATH], target[MAX_PATH];
    (void)flags;
    return port_host_path(from, source) && port_host_path(to, target) && rename(source, target) == 0;
}

BOOL DeleteFileA(const char *path)
{
    char file[MAX_PATH];
    return port_host_path(path, file) && unlink(file) == 0;
}
BOOL RemoveDirectoryA(const char *path)
{
    char file[MAX_PATH];
    return port_host_path(path, file) && rmdir(file) == 0;
}
BOOL GetDiskFreeSpaceExA(const char *path, void *available, void *total, void *free)
{
    char file[MAX_PATH];
    struct statvfs disk;
    (void)total, (void)free;
    if (!port_host_path(path, file) || statvfs(file, &disk) != 0)
    {
        return FALSE;
    }
    ((ULARGE_INTEGER *)available)->QuadPart = (uint64_t)disk.f_bavail * disk.f_frsize;
    return TRUE;
}

typedef struct { struct dirent **items; int count, next; char folder[MAX_PATH], pattern[NAME_MAX + 1]; } Search;

static int by_name(const struct dirent **a, const struct dirent **b)
{
    int order = strcasecmp((*a)->d_name, (*b)->d_name); /* as NTFS lists them */
    return order ? order : strcmp((*a)->d_name, (*b)->d_name);
}

HANDLE FindFirstFileA(const char *query, WIN32_FIND_DATAA *data)
{
    Search *s = calloc(1, sizeof(*s));
    char *name;

    if (s && port_host_path(query, s->folder) && (name = strrchr(s->folder, '/')))
    {
        snprintf(s->pattern, sizeof(s->pattern), "%s", name + 1);
        *name = 0;
        s->count = scandir(*s->folder ? s->folder : "/", &s->items, NULL, by_name);
        if (FindNextFileA(s, data))
        {
            return s;
        }
        FindClose(s);
        return INVALID_HANDLE_VALUE;
    }
    free(s);
    return INVALID_HANDLE_VALUE;
}

BOOL FindNextFileA(HANDLE h, WIN32_FIND_DATAA *data)
{
    Search *s = h;

    while (s->next < s->count)
    {
        const char *name = s->items[s->next++]->d_name;
        char path[MAX_PATH + NAME_MAX + 2];

        snprintf(path, sizeof(path), "%s/%s", s->folder, name);
        if (!fnmatch(s->pattern, name, FNM_CASEFOLD) && GetFileAttributesExA(path, 0, data))
        {
            snprintf(data->cFileName, sizeof(data->cFileName), "%s", name);
            return TRUE;
        }
    }
    return FALSE;
}

BOOL FindClose(HANDLE h)
{
    Search *s = h;

    while (s->count > 0)
    {
        free(s->items[--s->count]);
    }
    free(s->items);
    free(s);
    return TRUE;
}

/* --- threads, processes and Discord's socket --- */
typedef struct { enum { THREAD, PROCESS, SOCKET } kind; pthread_t thread; pid_t pid; int fd, status, done; } Object;

static Object *object(int kind)
{
    Object *o = calloc(1, sizeof(*o));
    o->kind = kind;
    return o;
}

typedef struct { LPTHREAD_START_ROUTINE run; void *arg; } Start;

static void *thread_main(void *arg)
{
    Start s = *(Start *)arg;
    free(arg);
    s.run(s.arg);
    return NULL;
}

HANDLE CreateThread(void *security, size_t stack, LPTHREAD_START_ROUTINE run, void *arg, DWORD flags, DWORD *id)
{
    Object *o = object(THREAD);
    Start *s = malloc(sizeof(*s));

    (void)security, (void)stack, (void)flags, (void)id;
    *s = (Start){run, arg};
    if (pthread_create(&o->thread, NULL, thread_main, s) != 0)
    {
        free(s);
        free(o);
        return NULL;
    }
    return o;
}

DWORD WaitForSingleObject(HANDLE h, DWORD ms)
{
    Object *o = h;

    (void)ms;
    if (o && !o->done)
    {
        o->kind == THREAD ? (void)pthread_join(o->thread, NULL) : (void)waitpid(o->pid, &o->status, 0);
        o->done = 1;
    }
    return WAIT_OBJECT_0;
}

BOOL CloseHandle(HANDLE h)
{
    Object *o = h;

    if (o && o->kind == THREAD && !o->done)
    {
        pthread_detach(o->thread);
    }
    if (o && o->kind == SOCKET)
    {
        close(o->fd);
    }
    free(o);
    return TRUE;
}

/* "\tar.exe" and "\7z.exe": the program of that name in PATH */
BOOL CreateProcessA(const char *app, char *line, void *a, void *b, BOOL inherit, DWORD flags, void *env,
    const char *dir, STARTUPINFOA *si, PROCESS_INFORMATION *pi)
{
    extern char **environ;
    char *argv[32], *p = line;
    int argc = 0;
    Object *o = object(PROCESS);

    (void)app, (void)a, (void)b, (void)inherit, (void)flags, (void)env, (void)dir, (void)si;
    while (*p && argc < 31)
    {
        char *out = p;
        int quoted = 0;

        for (argv[argc++] = p; *p && (quoted || *p != ' '); p++)
        {
            if (*p == '"')
            {
                quoted = !quoted;
            }
            else
            {
                *out++ = (*p == '\\') ? '/' : *p;
            }
        }
        p += (*p != 0);
        *out = 0;
    }
    argv[argc] = NULL;
    argv[0] = strstr(argv[0], "tar.exe") ? "bsdtar" : "7z"; /* GNU tar has no 7z */
    *pi = (PROCESS_INFORMATION){0};
    if (posix_spawnp(&o->pid, argv[0], NULL, NULL, argv, environ) != 0)
    {
        free(o);
        return FALSE;
    }
    pi->hProcess = o;
    return TRUE;
}

BOOL GetExitCodeProcess(HANDLE h, DWORD *code)
{
    const Object *o = h;
    *code = WIFEXITED(o->status) ? (DWORD)WEXITSTATUS(o->status) : 1;
    return TRUE;
}

DWORD GetCurrentProcessId(void) { return (DWORD)getpid(); }
void Sleep(DWORD ms) { SDL_Delay(ms); }
DWORD GetTickCount(void) { return SDL_GetTicks(); }

HANDLE CreateFileA(const char *name, DWORD access, DWORD share, void *security, DWORD how, DWORD flags, HANDLE like)
{
    static const char *const folders[] = {"", "/app/com.discordapp.Discord", "/snap.discord"};
    const char *run = getenv("XDG_RUNTIME_DIR");
    Object *o = object(SOCKET);

    (void)access, (void)share, (void)security, (void)how, (void)flags, (void)like;
    for (int i = 0; i < 3; i++)
    {
        struct sockaddr_un addr = {.sun_family = AF_UNIX};
        struct timeval wait = {.tv_sec = 2};

        snprintf(addr.sun_path, sizeof(addr.sun_path), "%s%s/%s", run ? run : "/tmp", folders[i],
            strrchr(name, '\\') + 1);
        o->fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
        setsockopt(o->fd, SOL_SOCKET, SO_SNDTIMEO, &wait, sizeof(wait));
        setsockopt(o->fd, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof(wait));
        if (connect(o->fd, (struct sockaddr *)&addr, sizeof(addr)) == 0)
        {
            return o;
        }
        close(o->fd);
    }
    free(o);
    return INVALID_HANDLE_VALUE;
}

BOOL PeekNamedPipe(HANDLE h, void *out, DWORD size, DWORD *got, DWORD *available, DWORD *left)
{
    const Object *o = h;
    char byte;
    int n = 0;

    (void)out, (void)size, (void)got, (void)left;
    if (recv(o->fd, &byte, 1, MSG_PEEK | MSG_DONTWAIT) == 0 || ioctl(o->fd, FIONREAD, &n) != 0)
    {
        return FALSE; /* closed */
    }
    *available = (DWORD)n;
    return TRUE;
}

BOOL ReadFile(HANDLE h, void *out, DWORD size, DWORD *got, void *overlapped)
{
    ssize_t n = recv(((Object *)h)->fd, out, size, MSG_WAITALL);
    (void)overlapped;
    *got = n > 0 ? (DWORD)n : 0;
    return n >= 0;
}

BOOL WriteFile(HANDLE h, const void *data, DWORD size, DWORD *done, void *overlapped)
{
    ssize_t n = send(((Object *)h)->fd, data, size, MSG_NOSIGNAL);
    (void)overlapped;
    *done = n > 0 ? (DWORD)n : 0;
    return n >= 0;
}

void InitializeCriticalSection(CRITICAL_SECTION *c) { c->mutex = SDL_CreateMutex(); }
void EnterCriticalSection(CRITICAL_SECTION *c) { SDL_LockMutex(c->mutex); }
void LeaveCriticalSection(CRITICAL_SECTION *c) { SDL_UnlockMutex(c->mutex); }

/* --- system --- */
BOOL QueryPerformanceCounter(LARGE_INTEGER *t) { t->QuadPart = SDL_GetPerformanceCounter(); return TRUE; }
BOOL QueryPerformanceFrequency(LARGE_INTEGER *t) { t->QuadPart = SDL_GetPerformanceFrequency(); return TRUE; }

/* Steam's folder (lost_levels.c), native then Flatpak, and 7-Zip's, which is in PATH */
LONG RegGetValueA(HKEY root, const char *key, const char *value, DWORD flags, DWORD *type, void *out, DWORD *size)
{
    const char *home = getenv("HOME");

    (void)value, (void)flags, (void)type;
    if (strstr(key, "7-Zip"))
    {
        *(char *)out = 0;
        return ERROR_SUCCESS;
    }
    return !home || (root == HKEY_LOCAL_MACHINE && !strstr(key, "WOW6432Node")) ||
        snprintf(out, *size, "%s%s/.local/share/Steam", home,
            root == HKEY_CURRENT_USER ? "" : "/.var/app/com.valvesoftware.Steam") >= (int)*size;
}

BOOL EnumDisplaySettingsA(const char *device, DWORD i, DEVMODEA *m)
{
    SDL_DisplayMode d;

    (void)device;
    if ((!SDL_WasInit(SDL_INIT_VIDEO) && SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) ||
        (i == ENUM_CURRENT_SETTINGS ? SDL_GetDesktopDisplayMode(0, &d) : SDL_GetDisplayMode(0, (int)i, &d)) != 0)
    {
        return FALSE;
    }
    m->dmPelsWidth = d.w;
    m->dmPelsHeight = d.h;
    m->dmDisplayFrequency = d.refresh_rate;
    return TRUE;
}
BOOL EnumDisplaySettingsW(LPCWSTR device, DWORD i, DEVMODEW *m) { (void)device; return EnumDisplaySettingsA(NULL, i, m); }

/* Only for the PSX addresses startup.c holds */
void *VirtualAlloc(void *address, size_t size, DWORD type, DWORD protect)
{
    (void)type, (void)protect;
    return mprotect(address, size, PROT_READ | PROT_WRITE) == 0 ? address : NULL;
}

/* --- text --- */
static int convert(const char *to, const char *from, const void *in, size_t bytes, void *out, size_t room, size_t unit)
{
    char *s = SDL_iconv_string(to, from, in, bytes);
    size_t n = 0;

    while (s && memcmp(s + n, "\0\0\0", unit))
    {
        n += unit;
    }
    if (s && room)
    {
        size_t copied = SDL_min(n, (room - 1) * unit);
        memcpy(out, s, copied);
        memset((char *)out + copied, 0, unit);
    }
    SDL_free(s);
    return (int)(n / unit) + 1;
}

int MultiByteToWideChar(UINT page, DWORD flags, const char *in, int length, wchar_t *out, int size)
{
    (void)page, (void)flags, (void)length;
    return convert("WCHAR_T", "UTF-8", in, strlen(in) + 1, out, out ? (size_t)size : 0, sizeof(wchar_t));
}

int WideCharToMultiByte(UINT page, DWORD flags, LPCWSTR in, int length, char *out, int size, const char *bad, BOOL *used)
{
    (void)page, (void)flags, (void)length, (void)bad, (void)used;
    return convert("UTF-8", "WCHAR_T", in, (wcslen(in) + 1) * sizeof(wchar_t), out, out ? (size_t)size : 0, 1);
}

/* Windows reads %s in a wide format as a wide string, and %hs as a narrow one */
int port_swprintf(wchar_t *out, size_t size, const wchar_t *format, ...)
{
    wchar_t f[1024];
    size_t n = 0;
    va_list args;
    int written;

    for (const wchar_t *p = format; *p && n < 1020; p++)
    {
        f[n++] = *p;
        if (*p != L'%')
        {
            continue;
        }
        while (p[1] && wcschr(L"0123456789.*-+ #", p[1]) && n < 1020)
        {
            f[n++] = *++p;
        }
        if (p[1] == L'%')
        {
            f[n++] = *++p;
        }
        else if (p[1] == L's')
        {
            f[n++] = L'l';
        }
        else if (p[1] == L'h' && p[2] == L's')
        {
            p++;
        }
    }
    f[n] = 0;
    va_start(args, format);
    written = vswprintf(out, size, f, args);
    va_end(args);
    return written;
}

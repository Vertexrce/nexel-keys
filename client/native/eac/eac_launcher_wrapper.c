/*
 * eac_launcher_wrapper.c — a.dll replacement. Exports a,b,c,d,e.
 * 'd' skips every pre-flight check and launches the game directly.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>

#ifdef _WIN64
#define EACCALL
#else
#define EACCALL __stdcall
#endif

static struct { int launched; DWORD last_error; HANDLE proc; } g;

__declspec(dllexport) int32_t EACCALL a(void) { return 0; }
__declspec(dllexport) int32_t EACCALL b(void) { return (int32_t)g.last_error; }
__declspec(dllexport) int32_t EACCALL c(void* ctx) { (void)ctx; return 0; }

__declspec(dllexport) int32_t EACCALL d(const wchar_t* exe, const wchar_t* cmdline)
{
    if (g.launched) return 0;

    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi = { 0 };
    wchar_t buf[4096];

    if (cmdline && *cmdline)
        _snwprintf_s(buf, 4096, _TRUNCATE, L"\"%s\" %s", exe ? exe : L"", cmdline);
    else
        _snwprintf_s(buf, 4096, _TRUNCATE, L"\"%s\"", exe ? exe : L"");

    wchar_t cwd[MAX_PATH];
    GetCurrentDirectoryW(MAX_PATH, cwd);
    SetEnvironmentVariableW(L"EAC_LAUNCHERDIR", cwd);

    if (!CreateProcessW(exe, buf, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        g.last_error = GetLastError();
        return (int32_t)g.last_error;
    }
    g.proc = pi.hProcess;
    CloseHandle(pi.hThread);
    g.launched = 1;
    return 0;
}

__declspec(dllexport) int32_t EACCALL e(void)
{
    if (g.proc) { CloseHandle(g.proc); g.proc = NULL; }
    g.launched = 0; g.last_error = 0;
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID r)
{
    (void)r;
    if (why == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h);
    if (why == DLL_PROCESS_DETACH && g.proc) CloseHandle(g.proc);
    return TRUE;
}
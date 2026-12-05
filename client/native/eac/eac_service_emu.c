/*
 * eac_service_emu.c — fake EasyAntiCheat_EOSSys service.
 * Pipe server, 3 Global\ events, 64KB mapping, ErrRpt_* baseline.
 * Build as EasyAntiCheat_EOS.exe.
 */
#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <sddl.h>
#include <stdio.h>
#include <stdint.h>

#define SERVICE_NAME  L"EasyAntiCheat_EOSSys"
#define PIPE_NAME     L"\\\\.\\pipe\\EasyAntiCheat_EOS"
#define SM_NAME       L"Global\\EasyAntiCheat_EOSBin"
#define EV_DRIVER     L"Global\\EasyAntiCheat_EOSEventDriver"
#define EV_GAME       L"Global\\EasyAntiCheat_EOSEventGame"
#define EV_MODULE     L"Global\\EasyAntiCheat_EOSEventModule"
#define REG_ROOT      L"Software\\EasyAntiCheat_EOS"
#define REG_ATTEST    L"SYSTEM\\CurrentControlSet\\Services\\EasyAntiCheat_EOS\\Attestation"
#define SM_SIZE       0x10000

static SERVICE_STATUS g_status;
static SERVICE_STATUS_HANDLE g_sh;
static HANDLE g_stop, g_sm, g_evd, g_evg, g_evm;
static LPVOID g_view;

static LONG set_dword(const wchar_t* k, const wchar_t* n, DWORD v)
{
    HKEY h; LONG r = RegCreateKeyExW(HKEY_LOCAL_MACHINE, k, 0, NULL, 0, KEY_SET_VALUE, NULL, &h, NULL);
    if (r) return r;
    r = RegSetValueExW(h, n, 0, REG_DWORD, (BYTE*)&v, sizeof(v));
    RegCloseKey(h); return r;
}

static LONG set_qword(const wchar_t* k, const wchar_t* n, uint64_t v)
{
    HKEY h; LONG r = RegCreateKeyExW(HKEY_LOCAL_MACHINE, k, 0, NULL, 0, KEY_SET_VALUE, NULL, &h, NULL);
    if (r) return r;
    r = RegSetValueExW(h, n, 0, REG_QWORD, (BYTE*)&v, sizeof(v));
    RegCloseKey(h); return r;
}

static LONG set_str(const wchar_t* k, const wchar_t* n, const wchar_t* v)
{
    HKEY h; LONG r = RegCreateKeyExW(HKEY_LOCAL_MACHINE, k, 0, NULL, 0, KEY_SET_VALUE, NULL, &h, NULL);
    if (r) return r;
    r = RegSetValueExW(h, n, 0, REG_SZ, (BYTE*)v, (DWORD)((wcslen(v) + 1) * sizeof(wchar_t)));
    RegCloseKey(h); return r;
}

static void seed_registry(void)
{
    FILETIME ft; GetSystemTimeAsFileTime(&ft);
    uint64_t now = ((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;

    set_dword(REG_ROOT, L"ErrRpt_ServiceState", 1);
    set_dword(REG_ROOT, L"ErrRpt_GameState", 0);
    set_qword(REG_ROOT, L"ErrRpt_LastInitTime", now);
    set_qword(REG_ROOT, L"ErrRpt_LastUnloadDuration", 0);
    set_str  (REG_ROOT, L"ErrRpt_LastInitProductId", L"95e760e6a6a447c28dc50db3e78d060f");
    set_str  (REG_ROOT, L"ErrRpt_LastInitDeploymentId", L"nexel");
    set_str  (REG_ROOT, L"ErrRpt_LastInitSandboxId", L"nexel");
    set_str  (REG_ROOT, L"ErrRpt_LastInitBuildId", L"0.0.0.0");
    set_str  (REG_ROOT, L"ErrRpt_LastProductId", L"95e760e6a6a447c28dc50db3e78d060f");
    set_dword(REG_ROOT, L"ErrRpt_LastInitInfo1", 0);
    set_dword(REG_ROOT, L"ErrRpt_LastInitInfo2", 0);

    set_qword(REG_ROOT, L"ErrRpt_GameCrashCreateTime", 0);
    set_qword(REG_ROOT, L"ErrRpt_GameCrashExitTime", 0);
    set_dword(REG_ROOT, L"ErrRpt_GameCrashExitStatus", 0);
    set_dword(REG_ROOT, L"ErrRpt_GameCrashPID", 0);
    set_str  (REG_ROOT, L"ErrRpt_GameCrashProductId", L"");
    for (int i = 1; i <= 14; i++) {
        wchar_t n[64]; wsprintfW(n, L"ErrRpt_GameCrashInfo%02d", i);
        set_dword(REG_ROOT, n, 0);
    }

    set_dword(REG_ATTEST, L"QuoteKeyStatus", 1);
    set_dword(REG_ATTEST, L"QuoteKeyStatusCode", 0);
}

static int create_ipc(void)
{
    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, FALSE };
    PSECURITY_DESCRIPTOR psd = NULL;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
            L"D:(A;;GA;;;WD)", SDDL_REVISION_1, &psd, NULL)) return 0;
    sa.lpSecurityDescriptor = psd;

    g_sm = CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, SM_SIZE, SM_NAME);
    if (!g_sm) { LocalFree(psd); return 0; }
    g_view = MapViewOfFile(g_sm, FILE_MAP_ALL_ACCESS, 0, 0, SM_SIZE);
    if (!g_view) { LocalFree(psd); return 0; }
    ZeroMemory(g_view, SM_SIZE);

    uint32_t* hdr = (uint32_t*)g_view;
    hdr[0] = 'E' | ('A' << 8) | ('C' << 16) | ('S' << 24);
    hdr[1] = 1; hdr[2] = 0x100; hdr[3] = 0x7000;
    hdr[4] = 0x7100; hdr[5] = 0x8F00;

    g_evd = CreateEventW(&sa, FALSE, FALSE, EV_DRIVER);
    g_evg = CreateEventW(&sa, FALSE, FALSE, EV_GAME);
    g_evm = CreateEventW(&sa, FALSE, FALSE, EV_MODULE);
    LocalFree(psd);
    return g_evd && g_evg && g_evm;
}

static void destroy_ipc(void)
{
    if (g_view) { UnmapViewOfFile(g_view); g_view = NULL; }
    if (g_sm)   { CloseHandle(g_sm);   g_sm = NULL; }
    if (g_evd)  { CloseHandle(g_evd);  g_evd = NULL; }
    if (g_evg)  { CloseHandle(g_evg);  g_evg = NULL; }
    if (g_evm)  { CloseHandle(g_evm);  g_evm = NULL; }
}

typedef struct { uint32_t len, seq, opcode, flags; } frame_hdr;

static DWORD WINAPI pipe_worker(LPVOID p)
{
    HANDLE pipe = (HANDLE)p;
    uint8_t buf[0x4000];
    for (;;) {
        DWORD got = 0;
        if (!ReadFile(pipe, buf, sizeof(buf), &got, NULL) || got < sizeof(frame_hdr)) break;
        frame_hdr* in = (frame_hdr*)buf;
        frame_hdr out = { 0, in->seq, in->opcode, 1 };
        DWORD wrote = 0;
        if (!WriteFile(pipe, &out, sizeof(out), &wrote, NULL)) break;
    }
    FlushFileBuffers(pipe);
    DisconnectNamedPipe(pipe);
    CloseHandle(pipe);
    return 0;
}

static DWORD WINAPI pipe_server(LPVOID u)
{
    (void)u;
    while (WaitForSingleObject(g_stop, 0) != WAIT_OBJECT_0) {
        HANDLE pipe = CreateNamedPipeW(PIPE_NAME, PIPE_ACCESS_DUPLEX,
            PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES, 0x10000, 0x10000, 0, NULL);
        if (pipe == INVALID_HANDLE_VALUE) { Sleep(100); continue; }
        if (!ConnectNamedPipe(pipe, NULL) && GetLastError() != ERROR_PIPE_CONNECTED) {
            CloseHandle(pipe); continue;
        }
        HANDLE t = CreateThread(NULL, 0, pipe_worker, pipe, 0, NULL);
        if (t) CloseHandle(t);
    }
    return 0;
}

static void WINAPI svc_ctrl(DWORD c)
{
    if (c == SERVICE_CONTROL_STOP || c == SERVICE_CONTROL_SHUTDOWN) {
        g_status.dwCurrentState = SERVICE_STOP_PENDING;
        g_status.dwControlsAccepted = 0;
        SetServiceStatus(g_sh, &g_status);
        SetEvent(g_stop);
    } else if (c == SERVICE_CONTROL_INTERROGATE) {
        SetServiceStatus(g_sh, &g_status);
    }
}

static void WINAPI svc_main(DWORD argc, LPWSTR* argv)
{
    (void)argc; (void)argv;
    g_sh = RegisterServiceCtrlHandlerW(SERVICE_NAME, svc_ctrl);
    if (!g_sh) return;

    g_status.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    g_status.dwCurrentState = SERVICE_START_PENDING;
    SetServiceStatus(g_sh, &g_status);

    g_stop = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!g_stop) goto done;

    seed_registry();
    if (!create_ipc()) goto done;

    { HANDLE t = CreateThread(NULL, 0, pipe_server, NULL, 0, NULL);
      if (!t) goto done;
      CloseHandle(t); }

    g_status.dwCurrentState = SERVICE_RUNNING;
    g_status.dwControlsAccepted = SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN;
    SetServiceStatus(g_sh, &g_status);

    WaitForSingleObject(g_stop, INFINITE);

done:
    destroy_ipc();
    if (g_stop) CloseHandle(g_stop);
    g_status.dwCurrentState = SERVICE_STOPPED;
    g_status.dwWin32ExitCode = 0;
    SetServiceStatus(g_sh, &g_status);
}

static int cli_install(const wchar_t* pid) { (void)pid; seed_registry(); wprintf(L"install ok\n"); return 0; }
static int cli_uninstall(void)
{
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, REG_ROOT);
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, REG_ATTEST);
    wprintf(L"uninstall ok\n"); return 0;
}

static int wmain(int argc, wchar_t** argv)
{
    if (argc < 2) {
        SERVICE_TABLE_ENTRYW ste[] = { { (LPWSTR)SERVICE_NAME, svc_main }, { NULL, NULL } };
        return StartServiceCtrlDispatcherW(ste) ? 0 : 1;
    }
    if (!wcscmp(argv[1], L"install") && argc >= 3)            return cli_install(argv[2]);
    if (!wcscmp(argv[1], L"uninstall"))                        return cli_uninstall();
    if (!wcscmp(argv[1], L"repair"))                           return cli_install(L"");
    if (!wcscmp(argv[1], L"verify-and-install") && argc >= 3)  return cli_install(argv[2]);
    if (!wcscmp(argv[1], L"verify-installation") && argc >= 3) return 0;
    if (!wcscmp(argv[1], L"qa-factory-reset"))                 return cli_uninstall();
    fwprintf(stderr, L"unknown: %ls\n", argv[1]);
    return 2;
}
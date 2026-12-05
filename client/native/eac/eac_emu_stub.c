/*
 * eac_emu_stub.c — client-side EOS AntiCheat interface stub.
 * Builds to EasyAntiCheat_EOS_x64.dll. All exports return success.
 */
#include <windows.h>
#include <stdint.h>

typedef int32_t EOS_EResult;
#define EOS_SUCCESS            ((EOS_EResult)0)
#define EOS_NOT_FOUND          ((EOS_EResult)35)

typedef void*    EOS_HAntiCheatClient;
typedef uint64_t EOS_AntiCheatCommon_ClientHandle;
typedef uint64_t EOS_NotificationId;

typedef enum {
    EOS_ACCCS_Disconnected = 0, EOS_ACCCS_Connected = 1,
    EOS_ACCCS_ConnectFailed = 2, EOS_ACCCS_Protected = 3, EOS_ACCCS_Error = 4
} EOS_EAntiCheatClientSessionState;

typedef void (*EOS_AntiCheatClient_OnClientIntegrityViolatedCallback)(const void*);

static struct {
    EOS_AntiCheatClient_OnClientIntegrityViolatedCallback cb;
    const void* ctx;
    int active;
    uint64_t next;
} g;

__declspec(dllexport) EOS_HAntiCheatClient
EOS_Platform_GetAntiCheatClientInterface(void* platform)
{
    (void)platform;
    return (EOS_HAntiCheatClient)(uintptr_t)0xEAC1DEADBEEFEAC1ULL;
}

__declspec(dllexport) EOS_EResult
EOS_AntiCheatClient_BeginSession(EOS_HAntiCheatClient h, const void* opts)
{
    (void)h; (void)opts;
    g.active = 1; g.next = 1;
    return EOS_SUCCESS;
}

__declspec(dllexport) EOS_EResult
EOS_AntiCheatClient_EndSession(EOS_HAntiCheatClient h, const void* opts)
{
    (void)h; (void)opts;
    g.active = 0;
    return EOS_SUCCESS;
}

__declspec(dllexport) EOS_EResult
EOS_AntiCheatClient_PollStatus(EOS_HAntiCheatClient h, const void* opts,
                               void* out, uint32_t* out_sz)
{
    (void)h; (void)opts; (void)out;
    if (out_sz) *out_sz = 0;
    return EOS_NOT_FOUND;
}

__declspec(dllexport) EOS_EResult
EOS_AntiCheatClient_ReceiveMessageFromServer(EOS_HAntiCheatClient h, const void* opts)
{ (void)h; (void)opts; return EOS_SUCCESS; }

__declspec(dllexport) EOS_EResult
EOS_AntiCheatClient_RegisterPeer(EOS_HAntiCheatClient h, const void* opts)
{ (void)h; (void)opts; return EOS_SUCCESS; }

__declspec(dllexport) EOS_EResult
EOS_AntiCheatClient_UnregisterPeer(EOS_HAntiCheatClient h, const void* opts)
{ (void)h; (void)opts; return EOS_SUCCESS; }

__declspec(dllexport) EOS_EResult
EOS_AntiCheatClient_ReceiveMessageFromPeer(EOS_HAntiCheatClient h, const void* opts)
{ (void)h; (void)opts; return EOS_SUCCESS; }

__declspec(dllexport) EOS_NotificationId
EOS_AntiCheatClient_AddNotifyClientIntegrityViolated(
    EOS_HAntiCheatClient h, const void* opts, const void* ctx,
    EOS_AntiCheatClient_OnClientIntegrityViolatedCallback cb)
{
    (void)h; (void)opts;
    g.cb = cb; g.ctx = ctx;
    return (EOS_NotificationId)0x1234ULL;
}

__declspec(dllexport) void
EOS_AntiCheatClient_RemoveNotifyClientIntegrityViolated(
    EOS_HAntiCheatClient h, EOS_NotificationId id)
{ (void)h; (void)id; g.cb = NULL; g.ctx = NULL; }

/* classic EAC compat */
__declspec(dllexport) int32_t EAC_Client_Init(void* c)     { (void)c; return 0; }
__declspec(dllexport) int32_t EAC_Client_Shutdown(void* c) { (void)c; return 0; }
__declspec(dllexport) int32_t EAC_Client_PollStatus(void* c, void* o) { (void)c; (void)o; return 0; }
__declspec(dllexport) int32_t EAC_Client_GetProtectedData(void* c, void* o, uint32_t* l)
{ (void)c; (void)o; if (l) *l = 0; return 0; }

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID r)
{
    (void)r;
    if (why == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h);
    return TRUE;
}
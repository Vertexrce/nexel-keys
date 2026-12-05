/*
 * b_dll_ordinals.c — agent stub matching the 5-NONAME ordinal shape.
 * Builds to EasyAntiCheat_EOS.dll (the manual-mapped scanner slot).
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>

static struct { int init, active; void* cb; void* user; } s;

__declspec(dllexport) int32_t b_dll_ord1_init(void* ctx, void* platform)
{ (void)ctx; (void)platform; s.init = 1; return 0; }

__declspec(dllexport) int32_t b_dll_ord2_begin(void* ctx, uint32_t mode, void* opts)
{ (void)ctx; (void)mode; (void)opts; s.active = 1; return 0; }

__declspec(dllexport) int32_t b_dll_ord3_poll(void* ctx, void* out, uint32_t* sz)
{ (void)ctx; (void)out; if (sz) *sz = 0; return 2; }

__declspec(dllexport) int32_t b_dll_ord4_end(void* ctx)
{ (void)ctx; s.active = 0; return 0; }

__declspec(dllexport) int32_t b_dll_ord5_regcb(void* ctx, void* cb, void* user)
{ (void)ctx; s.cb = cb; s.user = user; return 0x1234; }
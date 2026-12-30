/* Loader: the game imports DINPUT.dll, and a copy next to comm2.exe is loaded instead of the system one.
   It forwards DirectInput to the real DLL and loads comm2enhanced.dll just before the game's own code starts.
   comm2.exe is never modified on disk. */
#include <windows.h>

#define GAME_BASE 0x400000
#define GAME_ENTRY 0x4f7599      /* relative entry point of the GOG comm2.exe, version 1.20 */
#define GAME_SIZE 0x821000
#define GAME_STAMP 0x3bb9dee7
#define BETA_ENTRY 0x3d00        /* exe that already loads the mod by itself */

static HMODULE self, real;
static BYTE saved[5];

static FARPROC real_proc(const char *name)
{
    if (!real) {
        char path[MAX_PATH + 16];
        UINT n = GetSystemDirectoryA(path, MAX_PATH);
        lstrcpyA(path + n, "\\dinput.dll");
        real = LoadLibraryA(path);
    }
    return real ? GetProcAddress(real, name) : NULL;
}

#define FORWARD(name, params, args)                          \
    HRESULT WINAPI name params                               \
    {                                                        \
        HRESULT(WINAPI * f) params = (void *)real_proc(#name); \
        return f ? f args : E_FAIL;                          \
    }
FORWARD(DirectInputCreateA, (HINSTANCE i, DWORD v, void **o, void *u), (i, v, o, u))
FORWARD(DirectInputCreateW, (HINSTANCE i, DWORD v, void **o, void *u), (i, v, o, u))
FORWARD(DirectInputCreateEx, (HINSTANCE i, DWORD v, REFIID r, void **o, void *u), (i, v, r, o, u))
FORWARD(DllGetClassObject, (REFCLSID c, REFIID r, void **o), (c, r, o))
HRESULT WINAPI DllCanUnloadNow(void) { return S_FALSE; }

static BOOL write_code(void *to, const void *from, SIZE_T n)
{
    DWORD old;
    if (!VirtualProtect(to, n, PAGE_EXECUTE_READWRITE, &old)) return FALSE;
    CopyMemory(to, from, n);
    VirtualProtect(to, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), to, n);
    return TRUE;
}

/* runs in place of the game's entry point, outside the Windows loader lock */
void __cdecl start_mod(void)
{
    char path[MAX_PATH + 32];
    write_code((void *)(GAME_BASE + GAME_ENTRY), saved, 5);
    DWORD n = GetModuleFileNameA(self, path, MAX_PATH);
    while (n && path[n - 1] != '\\') n--;
    lstrcpyA(path + n, "comm2enhanced.dll");
    if (!LoadLibraryA(path))
        MessageBoxA(NULL, "comm2enhanced.dll could not be loaded.\nThe game will start without the mod.", "comm2enhanced", MB_ICONWARNING);
}
extern void entry_hook(void);
__asm__(".globl _entry_hook\n_entry_hook:\n pushal\n pushfl\n call _start_mod\n popfl\n popal\n pushl $0x8f7599\n ret\n");

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, void *reserved)
{
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    self = h;
    DisableThreadLibraryCalls(h);
    BYTE *base = (BYTE *)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    DWORD entry = nt->OptionalHeader.AddressOfEntryPoint;
    if ((DWORD)base == GAME_BASE && entry == BETA_ENTRY) return TRUE;
    if ((DWORD)base != GAME_BASE || entry != GAME_ENTRY || nt->OptionalHeader.SizeOfImage != GAME_SIZE || nt->FileHeader.TimeDateStamp != GAME_STAMP) {
        MessageBoxA(NULL, "This comm2.exe is not the supported version (GOG, 1.20).\nThe game will start without the mod.", "comm2enhanced", MB_ICONWARNING);
        return TRUE;
    }
    BYTE jump[5] = {0xe9};
    *(DWORD *)(jump + 1) = (DWORD)entry_hook - (GAME_BASE + GAME_ENTRY + 5);
    CopyMemory(saved, base + entry, 5);
    write_code(base + entry, jump, 5);
    return TRUE;
}

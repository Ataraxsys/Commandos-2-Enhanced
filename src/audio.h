/* ================= Wine: sound device that cannot be read =================
 * When a sound device cannot be loaded, Wine's winmm.dll keeps an empty entry for it in its list, and waveOutGetDevCaps reads it all the
 * same: the game, which lists the devices for its videos, stopped at start. The access error is caught here and the device is reported as
 * missing. The lock of winmm is already released at that point. Only installed on Wine's code, recognised by its first bytes */
u32 au_esp, au_tr[2];
static volatile DWORD au_fil;
u32 __cdecl au_appel(u32 f, u32 id, u32 caps, u32 n);
extern void au_fin(void);
__asm__(".globl _au_appel\n_au_appel:\n pushl %ebp\n movl %esp,%ebp\n pushl %ebx\n pushl %esi\n pushl %edi\n movl %esp,_au_esp\n pushl "
        "20(%ebp)\n pushl 16(%ebp)\n pushl 12(%ebp)\n call *8(%ebp)\n.globl _au_fin\n_au_fin:\n movl _au_esp,%esp\n popl %edi\n popl "
        "%esi\n popl "
        "%ebx\n popl %ebp\n ret\n");
/* the list itself: Wine keeps its first place for the default device and starts writing at the second one. When the default device is not
 * among those listed, the first place stays empty and the last device is written past the end of the list, which damages the memory of the
 * game. One more place is given to these lists, and an empty first place takes the next device */
static void *(__cdecl *au_calloc)(size_t, size_t);
static u32 *au_li[2];
static void *__cdecl au_place(size_t n, size_t t)
{
    static size_t n_, t_;
    if (t != 4) {
        n_ = n;
        t_ = t;
        return au_calloc(n, t);
    }
    u32 *p = au_calloc(n + 1, t);
    if (p && n == n_ && t_ > 256) {
        if (!au_li[0])
            au_li[0] = p;
        else if (!au_li[1])
            au_li[1] = p;
    }
    t_ = 0;
    return p;
}
static void au_liste(void)
{
    static int fait;
    if (fait) return;
    fait = 1;
    waveOutGetNumDevs(); /* makes the lists */
    for (int k = 0; k < 2; k++)
        if (au_li[k] && !au_li[k][0] && au_li[k][1]) {
            au_li[k][0] = au_li[k][1];
            L("sound: list without default device, repaired\n");
        }
}
static void au_importe(HMODULE m)
{
    HMODULE nt = GetModuleHandleA("ntdll.dll");
    if (!m || !nt || !GetProcAddress(nt, "wine_get_version")) return;
    u8 *b = (u8 *)m;
    IMAGE_NT_HEADERS *h = (void *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    u32 d = h->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if (!d) return;
    for (IMAGE_IMPORT_DESCRIPTOR *i = (void *)(b + d); i->Name; i++) {
        if (!i->OriginalFirstThunk) continue;
        u32 *o = (u32 *)(b + i->OriginalFirstThunk), *f = (u32 *)(b + i->FirstThunk);
        for (; *o; o++, f++)
            if (!(*o >> 31) && !strcmp((char *)b + *o + 2, "calloc")) {
                DWORD v;
                if (!VirtualProtect(f, 4, PAGE_READWRITE, &v)) return;
                au_calloc = (void *)*f;
                *f = (u32)au_place;
                VirtualProtect(f, 4, v, &v);
                return;
            }
    }
}
static u32 au_lit(int k, u32 id, u32 caps, u32 n)
{
    if (au_calloc) au_liste();
    if (au_fil) return ((u32(WINAPI *)(u32, u32, u32))au_tr[k])(id, caps, n);
    au_fil = GetCurrentThreadId();
    u32 r = au_appel(au_tr[k], id, caps, n);
    au_fil = 0;
    return r;
}
static u32 WINAPI au_sortie(u32 id, u32 caps, u32 n) { return au_lit(0, id, caps, n); }
static u32 WINAPI au_entree(u32 id, u32 caps, u32 n) { return au_lit(1, id, caps, n); }
static int au_faute(EXCEPTION_POINTERS *e)
{
    if (e->ExceptionRecord->ExceptionCode != 0xc0000005 || !au_fil || au_fil != GetCurrentThreadId()) return 0;
    CONTEXT *c = e->ContextRecord;
    static int n;
    if (c->Esi >= 0x1000) return 0; /* only the empty entry */
    if (n++ < 8) L("sound: unreadable device skipped\n");
    c->Eip = (DWORD)au_fin;
    c->Eax = MMSYSERR_BADDEVICEID;
    return 1;
}
static void au_pose(void)
{
    static const u8 v[5] = {0x55, 0x89, 0xe5, 0x57, 0x56};
    HMODULE m = GetModuleHandleA("winmm.dll");
    au_importe(m);
    u32 f[2] = {m ? (u32)GetProcAddress(m, "waveOutGetDevCapsW") : 0, m ? (u32)GetProcAddress(m, "waveInGetDevCapsW") : 0};
    void *h[2] = {au_sortie, au_entree};
    for (int k = 0; k < 2; k++)
        if (f[k] && !memcmp((void *)f[k], v, 5)) {
            au_tr[k] = mktramp(f[k], 5);
            jmp(f[k], h[k], 5);
        }
}

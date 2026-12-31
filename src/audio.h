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
static u32 au_lit(int k, u32 id, u32 caps, u32 n)
{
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
    u32 f[2] = {m ? (u32)GetProcAddress(m, "waveOutGetDevCapsW") : 0, m ? (u32)GetProcAddress(m, "waveInGetDevCapsW") : 0};
    void *h[2] = {au_sortie, au_entree};
    for (int k = 0; k < 2; k++)
        if (f[k] && !memcmp((void *)f[k], v, 5)) {
            au_tr[k] = mktramp(f[k], 5);
            jmp(f[k], h[k], 5);
        }
}

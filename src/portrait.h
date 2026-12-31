/* ================= loop of the portraits at the top left =================
 * A face moves on to the next animation 5 pictures before the end of the current one, to leave time for a transition (0x6CED50). When the
 * expression stays the same, which is nearly always the case, the game makes no transition and the face jumps from picture 19 to picture 0.
 * The animation is now played up to its end in that case, as for the large portrait. 0x59A540(type,expression) gives the number of pictures
 */
u32 __cdecl c_boucle(u32 m, u32 type, u32 expr, u32 f)
{
    u32 a[2] = {type, expr}, n = appel(0x59a540, m, a, 2);
    u32 *l = *(u32 **)(f + 8), *e = l && l[3] ? (u32 *)l[1] : 0, *s = e && e != l ? (u32 *)e[2] : 0; /* next animation of the queue */
    return s && s[0] == type && s[1] == expr ? 0x7fffffff : n;
}
__asm__(
    ".globl _h_boucle\n_h_boucle:\n pushl %esi\n pushl 12(%esp)\n pushl 12(%esp)\n pushl %ecx\n call _c_boucle\n addl $16,%esp\n ret $8\n");
extern void h_boucle(void);
static void bo_pose(void)
{
    if (!ci_app(0x6cedb5, 0x59a540, h_boucle, 1)) L("portraits: unexpected code, left as is\n");
}

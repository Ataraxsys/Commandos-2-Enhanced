/* ================= rain and snow at screen rate =================
 * 0x9513C0(output,side) and 0x9504B0(output,side) move the drops with the camera, then draw them point by point in the 25 fps picture. Here
 * they draw nothing (empty output): the drops are read, and the display thread places them between their last two positions */
typedef struct {
    short x0, y0, x1, y1;
    u8 c[4];
} Goutte;
#define NGO 400000
static Goutte *pl_g[2];
static int pl_n[2], pl_pris;
static struct {
    u32 obj;
    int n, cap, w, h;
    short *p;
} pl_av[2];
static u32 tr_pluie, tr_neige;
static void pl_point(int k, int x0, int y0, int x, int y, u32 c)
{
    if (pl_n[k] >= NGO) return;
    Goutte *g = &pl_g[k][pl_n[k]++];
    g->x0 = x0;
    g->y0 = y0;
    g->x1 = x;
    g->y1 = y;
    g->c[0] = ((c >> 11) * 255 + 15) / 31;
    g->c[1] = ((c >> 5 & 63) * 255 + 31) / 63;
    g->c[2] = ((c & 31) * 255 + 15) / 31;
    g->c[3] = k ? 255 : 128;
}
static u32 pl_gouttes(int k, u32 *a, u32 ecx)
{
    if (!actif || !rc || GetCurrentThreadId() != tid || !t_fil || !mv_on || uion != 1 || !ok((void *)ecx, 0x48) || !plein(a[1])) return 0;
    if (!pl_g[k] && !(pl_g[k] = malloc(NGO * sizeof(Goutte)))) return 0;
    if (pl_pris) {
        pl_pris = 0;
        pl_n[0] = pl_n[1] = 0;
    }
    pl_n[k] = 0;
    u32 vide[8], b[2] = {(u32)vide, a[2]}, *o = (u32 *)ecx;
    memcpy(vide, (void *)a[1], 20);
    vide[3] = vide[4] = 0;
    float cx = ((float *)ecx)[k ? 3 : 4], cy = ((float *)ecx)[k ? 4 : 5];
    appel(k ? tr_neige : tr_pluie, ecx, b, 2);
    int n = o[k ? 8 : 10], w = o[k ? 5 : 6], h = o[k ? 6 : 7];
    u8 *l = (u8 *)o[k ? 10 : 11];
    if (n <= 0 || w <= 0 || h <= 0 || !ok(l, n * 10)) return 1;
    int suite = pl_av[k].obj == ecx && pl_av[k].w == w && pl_av[k].h == h;
    if (pl_av[k].cap < n) {
        short *p = realloc(pl_av[k].p, n * 4);
        if (!p) return 1;
        pl_av[k].p = p;
        pl_av[k].cap = n;
    }
    for (int i = 0; i < n; i++, l += 10) {
        short *q = (short *)l, *v = pl_av[k].p + 2 * i;
        int x = k ? q[0] : q[3], y = k ? q[1] : q[4], x0 = x, y0 = y;
        if (suite && i < pl_av[k].n) {
            /* the drops go round the screen: the old position is taken on the same side */
            int X = v[0], Y = v[1];
            float dx = x - X + cx, dy = y - Y + cy;
            dx -= w * floorf(dx / w + .5f);
            dy -= h * floorf(dy / h + .5f);
            if (fabsf(dx) < 40 && fabsf(dy) < 40) {
                x0 = x - (int)floorf(dx - cx + .5f);
                y0 = y - (int)floorf(dy - cy + .5f);
            }
        }
        v[0] = x;
        v[1] = y;
        x0 -= x;
        y0 -= y;
        if (!k) {
            int s = q[2] >> 4, d = l[1];
            if (!(a[2] & 1)) s = 6 - s;
            if (s < 0) s = 0;
            if (s > 6) s = 6;
            if (d > 3) d = 0;
            int *t = (int *)0xb4a198 + s * 8;
            u16 *c = (u16 *)0xba16c4 + (l[0] % 12) * 8;
            for (int j = d; j < 8; j++) pl_point(0, x + t[j] + x0, y + j + y0, x + t[j], y + j, c[j]);
        } else {
            int f = q[2] & 255, X = ((int *)ecx)[14 + f] + x, Y = y;
            if (!l[8]) X += ((int *)ecx)[0x438 / 4 + f * 3 / 5], Y++;
            if (X < 0) X += w;
            if (X >= w) X -= w;
            if (Y >= h) Y -= h;
            if (l[8])
                pl_point(1, X + x0, Y + y0, X, Y, 0x8410);
            else
                for (int j = 0; j < 5; j++) {
                    static const int D[5][2] = {{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}};
                    int A = X + D[j][0], B = Y + D[j][1];
                    pl_point(1, A + x0, B + y0, A, B, j ? 0x3186 : 0xc618);
                }
        }
    }
    pl_av[k].obj = ecx;
    pl_av[k].n = n;
    pl_av[k].w = w;
    pl_av[k].h = h;
    return 1;
}
u32 __cdecl c_pluie(u32 *a, u32 ecx) { return pl_gouttes(0, a, ecx); }
u32 __cdecl c_neige(u32 *a, u32 ecx) { return pl_gouttes(1, a, ecx); }
#define PL(n)                                                                                                                              \
    __asm__(".globl _h_" #n "\n_h_" #n ":\n pushal\n leal 32(%esp),%eax\n pushl %ecx\n pushl %eax\n call _c_" #n                           \
            "\n addl $8,%esp\n testl %eax,%eax\n popal\n jnz 1f\n jmp *_tr_" #n "\n1: ret $8\n");
PL(pluie) PL(neige) extern void h_pluie(void), h_neige(void);
/* game thread: the drops of the frame go to the graphics card */
static void pl_publie(Tr *s)
{
    if (!neuf && pl_pris) pl_n[0] = pl_n[1] = 0; /* no rain in this frame */
    if (!neuf) pl_pris = 1;
    s->np[0] = pl_n[0];
    s->np[1] = pl_n[1];
    for (int k = 0; k < 2; k++) {
        if (!pl_n[k]) continue;
        if (!s->pb[k]) pglGenBuffers(1, &s->pb[k]);
        pglBindBuffer(GL_ARRAY_BUFFER, s->pb[k]);
        pglBufferData(GL_ARRAY_BUFFER, pl_n[k] * sizeof(Goutte), pl_g[k], GL_STREAM_DRAW);
        pglBindBuffer(GL_ARRAY_BUFFER, vbo);
    }
}
/* display thread */
static void pl_dessine(Tr *s, float a)
{
    if (!s->np[0] && !s->np[1]) return;
    pglUseProgram(pl_pr);
    pglUniform4f(pl_uS, s->W, s->H, a, 0);
    glEnable(GL_BLEND);
    pglEnableVertexAttribArray(0);
    pglEnableVertexAttribArray(1);
    float e = (float)s->w / s->W;
    glPointSize(e > 1 ? e : 1);
    for (int k = 0; k < 2; k++) {
        if (!s->np[k]) continue;
        glBlendFunc(k ? GL_ONE : GL_SRC_ALPHA, k ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
        pglBindBuffer(GL_ARRAY_BUFFER, s->pb[k]);
        pglVertexAttribPointer(0, 4, GL_SHORT, 0, 12, (void *)0);
        pglVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, 1, 12, (void *)8);
        glDrawArrays(GL_POINTS, 0, s->np[k]);
    }
    pglBindBuffer(GL_ARRAY_BUFFER, 0);
    pglDisableVertexAttribArray(0);
    pglDisableVertexAttribArray(1);
    glDisable(GL_BLEND);
    pglUseProgram(0);
}
static void pl_pose(void)
{
    static const u8 v[3] = {0x55, 0x8b, 0xec};
    if (memcmp((void *)0x9513c0, v, 3) || memcmp((void *)0x9504b0, v, 3)) {
        L("rain: unexpected code, left as is\n");
        return;
    }
    tr_pluie = mktramp(0x9513c0, 6);
    jmp(0x9513c0, h_pluie, 6);
    tr_neige = mktramp(0x9504b0, 6);
    jmp(0x9504b0, h_neige, 6);
}

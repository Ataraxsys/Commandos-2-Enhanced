/* ================= scope of an enemy sniper, on the map =================
 * The game (0x947ef0) distorts its own low-resolution picture, without the models drawn here, then enlarges it with the zoom; the ring comes
 * just after. Here only their place on the map is kept, and what hides them; both are drawn on the final picture, like the player's scope
 */
static struct {
    float x, y;
    int cache, anneau;
    u8 m[LOM * LOM];
} lo_[4];
u32 __cdecl __attribute__((used)) c_lentille(u32 bp, float *vue, u32 obj)
{
    if (!actif || !rc || GetCurrentThreadId() != tid || ci || W <= 640 || uion != 1 || neuf || !ca_ok || pi_m || ui_cur >= 0 || !ui_act() ||
        fabsf(vue[2] - ca_z) > .001f || lo_n >= 4)
        return 0;
    int *fe = *(int **)(bp + 8);
    u32 g = *(u32 *)0xb58488;
    if (fe[1] || fe[2] || fe[3] != W || fe[4] != H || !lu_table(g) || lu_w > LOM || lu_h > LOM || obj != *(u32 *)(*(u32 *)(g + 0xb0) + 4)) return 0;
    lo_[lo_n].x = (*(float *)(bp - 8) - ca_x) / ca_z;
    lo_[lo_n].y = (*(float *)(bp - 4) - ca_y) / ca_z;
    lo_[lo_n].cache = lo_[lo_n].anneau = 0;
    u32 *mk = *(u32 **)(bp + 0x18);
    if (mk) {
        u32 *vt = *(u32 **)mk;
        u32 r;
        __asm__ volatile("call *%2" : "=a"(r) : "c"(mk), "r"(vt[5]) : "edx", "memory", "cc");
        if ((u8)r) {
            if (vt[3] != 0x951970 && vt[3] != 0x982d20) return 0;
            for (int j = 0; j < lu_h; j++) {
                u8 *l = lo_[lo_n].m + j * lu_w;
                memset(l, 0, lu_w);
                masque_(vt[3], (u32)mk, j, 0, lu_w, l, 0);
                for (int i = 0; i < lu_w; i++) l[i] = l[i] == 2 ? 255 : l[i] == 1 ? 128 : 0;
            }
            lo_[lo_n].cache = 1;
        }
    }
    lo_n++;
    return 1;
}
#define LOC 128 /* largest ring */
static GLuint lo_t, lo_pr;
static GLint lo_u[3];
static u32 lo_s;
static int lo_w, lo_h, lo_ox, lo_oy;
/* picture of the game at its original size, premultiplied: drawn on black then on white, the difference gives its transparency. x0, y0: where,
 * in the target ecx, which is put back as it was */
static int sprite_rvba(u32 s, u32 ecx, int x0, int y0, u32 *im)
{
    u32 *q = (u32 *)s, self = *(u32 *)ecx, *out = 0, b[11] = {0, 0, 0x3f800000, s, 0, 0, 1, 0x20, 0, 0, 0x3f800000};
    int w = q[1], h = q[2], *fe = (int *)ecx, r = 0;
    u16 *av = malloc(w * h * 4), *no = av + w * h;
    if (!av) return 0;
    ((float *)b)[0] = x0 + (int)q[4];
    ((float *)b)[1] = y0 + (int)q[5];
    for (int t = 0; t < 3; t++) {
        out = 0;
        if (cs(0x42feb0, self, (u32)&out) || !out) break;
        u16 *px = (u16 *)out[0];
        int pt = out[1] / 2;
        if ((void *)px != lastsrc || pt < W) {
            cs(0x42fee0, self, (u32)&out);
            break;
        }
        for (int j = 0; j < h; j++) {
            u16 *l = px + (fe[2] + y0 + j) * pt + fe[1] + x0;
            if (!t) memcpy(av + j * w, l, w * 2);
            if (t == 1) memcpy(no + j * w, l, w * 2);
            for (int i = 0; t == 2 && i < w; i++) {
                int N = no[j * w + i], B = l[i], al = 255 - (((B >> 5 & 63) - (N >> 5 & 63)) * 255 + 31) / 63;
                if (al > 255) al = 255;
                im[j * w + i] =
                    al < 5 ? 0 : (u32)al << 24 | ((N & 31) * 255 / 31) << 16 | ((N >> 5 & 63) * 255 / 63) << 8 | (N >> 11) * 255 / 31;
            }
            if (t == 2)
                memcpy(l, av + j * w, w * 2);
            else
                memset(l, t ? 255 : 0, w * 2);
        }
        cs(0x42fee0, self, (u32)&out);
        if (t < 2) appel(tr_colle, ecx, b, 11);
        r = t == 2;
    }
    free(av);
    return r;
}
static int lo_image(u32 *a, u32 ecx)
{
    u32 *q = (u32 *)a[4];
    static u32 im[LOC * LOC];
    if (lo_t && lo_s == a[4] && lo_w == (int)q[1] && lo_h == (int)q[2]) return 1;
    if (!sprite_rvba(a[4], ecx, W / 2 - q[1] / 2, H / 2 - q[2] / 2, im)) return 0;
    if (!lo_t) glGenTextures(1, &lo_t);
    pglActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, lo_t);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, q[1], q[2], 0, GL_RGBA, GL_UNSIGNED_BYTE, im);
    filtre(0);
    lo_s = a[4];
    lo_w = q[1];
    lo_h = q[2];
    lo_ox = q[4];
    lo_oy = q[5];
    return 1;
}
/* drawing of a picture on the map: 1 when it is the ring of a scope kept apart */
static int lo_cercle(u32 *a, u32 ecx)
{
    u32 *q = (u32 *)a[4];
    int *fe = (int *)ecx;
    if (!lo_n || neuf || ui_cur >= 0 || !ok(q, 40) || q[1] < 64 || q[2] < 64 || q[1] > LOC || q[2] > LOC || W < LOC || H < LOC) return 0;
    float x = (((float *)a)[1] - ca_x) / ca_z, y = (((float *)a)[2] - ca_y) / ca_z;
    if (fabsf(((float *)a)[3] - ca_z) > .001f || fe[1] || fe[2] || fe[3] != W || fe[4] != H) return 0;
    for (int k = 0; k < lo_n; k++)
        if (fabsf(lo_[k].x - x) < 2 && fabsf(lo_[k].y - y) < 2) return lo_[k].anneau = lo_image(a, ecx);
    return 0;
}
/* display thread: x, y = corner of the ring, e = size of a map pixel, in pixels of the screen */
static void lo_dessine(Tr *s, float x, float y, float e, int b)
{
    if (!lo_pr) {
        lo_pr = mkprog("#version 130\nvoid main(){gl_Position=ftransform();}",
                       "#version 130\nuniform sampler2D a;uniform vec4 A;uniform vec4 G;out vec4 c;\n"
                       "vec4 TX(sampler2D s,ivec2 i,ivec2 z){if(any(lessThan(i,ivec2(0)))||any(greaterThanEqual(i,z)))return vec4(0.);"
                       "return texelFetch(s,i,0);}\n" LIB
                       "void main(){vec2 P=vec2(gl_FragCoord.x-G.x,G.z-(gl_FragCoord.y-G.y)),g=(P-A.xy)/A.w;"
                       "c=clamp(F(a,g,textureSize(a,0),vec2(1./A.w,0.),vec2(0.,1./A.w)),0.,1.);c.rgb=min(c.rgb,c.aaa);if(c.a<.01)discard;}");
        lo_u[0] = pglGetUniformLocation(lo_pr, "A");
        lo_u[1] = pglGetUniformLocation(lo_pr, "G");
        lo_u[2] = pglGetUniformLocation(lo_pr, "fl");
    }
    float X = x + lo_w * e + 1, Y = y + lo_h * e + 1;
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    pglUseProgram(lo_pr);
    pglUniform1i(lo_u[2], op_f2);
    pglUniform4f(lo_u[0], x, y, 0, e);
    pglUniform4f(lo_u[1], s->vx, b, s->h, 0);
    glBindTexture(GL_TEXTURE_2D, lo_t);
    glBegin(GL_TRIANGLE_STRIP);
    glVertex2f(x - 1, y - 1);
    glVertex2f(X, y - 1);
    glVertex2f(x - 1, Y);
    glVertex2f(X, Y);
    glEnd();
    pglUseProgram(0);
}
/* av: progress between the last two frames; x, y, z: camera shown */
static void lo_affiche(Tr *s, Tr *p, float av, float x, float y, float z, int b)
{
    if (!s->cam || !lu_d) return;
    for (int k = 0; k < s->ln; k++) {
        float X = s->lx[k], Y = s->ly[k], e = z * s->w / s->W;
        for (int j = 0; p && j < p->ln; j++) /* it follows its target: between its last two places */
            if (fabsf(p->lx[j] - X) < 40 && fabsf(p->ly[j] - Y) < 40) {
                X += (p->lx[j] - X) * (1 - av);
                Y += (p->ly[j] - Y) * (1 - av);
                break;
            }
        X = (x + X * z) * s->w / s->W;
        Y = (y + Y * z) * s->h / s->H;
        t_lentille(s, X + .5f * e, Y + .5f * e, b, e, 0, s->lc[k] ? s->lm[k] : 0);
        if (s->la[k]) lo_dessine(s, X - lo_ox * e, Y - lo_oy * e, e, b);
    }
}
static void lo_publie(Tr *s)
{
    for (int k = 0; k < s->ln; k++) {
        s->lx[k] = lo_[k].x;
        s->ly[k] = lo_[k].y;
        s->la[k] = lo_[k].anneau;
        s->lc[k] = lo_[k].cache;
        if (s->lc[k]) memcpy(s->lm[k], lo_[k].m, lu_w * lu_h);
    }
}

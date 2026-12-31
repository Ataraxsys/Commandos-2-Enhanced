/* ================= pause menu over the mission =================
 * The game switched to 640x480 for its pause menu. The game resolution is kept: the mission is drawn as usual, the menu believes the screen
 * is 640x480 and is drawn in the corner of the picture, once on black and once on white, which gives its colour and opacity. The corner is
 * then put back, and the menu is enlarged over the scene. The idea of a full-screen pause menu in HD, and part of the addresses, come from
 * Commandos2-ModernPatch by TweenzY-Y (MIT) */
#define PA_N (640 * 480)
static int pa_menu;            /* the pause menu is the current screen */
static int pa_op = 1;          /* setting */
static int pa_monde_, pa_vu;   /* world being drawn; menu drawn in this frame */
static u16 *pa_p[2][2], *pa_s; /* backdrop and windows, on black and on white; corner of the scene */
static int pa_neuf[2], pa_a[2];
static GLuint pa_t[3], pa_pr; /* backdrop, windows, backdrop of the first page */
static int pa_un;             /* first page not seen yet */
static int pa_hd(void) { return pa_menu && W > 640; }
static void pa_cadre(float *x, float *f)
{
    *f = H / 480.f;
    *x = (W - 640 * *f) / 2;
}
static u32 pa_cv;
static u16 *pa_verrou(u32 **out, int *pas)
{
    *out = 0;
    if (cs(0x42feb0, pa_cv, (u32)out) || !*out) return 0;
    if ((*out)[1] < 1280) {
        cs(0x42fee0, pa_cv, (u32)out);
        return 0;
    }
    *pas = (*out)[1] / 2;
    return (u16 *)(*out)[0];
}
static void pa_libere(u32 **out) { cs(0x42fee0, pa_cv, (u32)out); }
static void pa_alloue(void)
{
    if (pa_s) return;
    pa_s = malloc(PA_N * 2);
    for (int i = 0; i < 4; i++) pa_p[i >> 1][i & 1] = calloc(PA_N, 2);
}
/* k: 0 backdrop, 1 windows. f is called twice */
static u32 pa_rend(int k, u32 cible, u32 f, u32 ecx, u32 *a, int n)
{
    u32 *out, r = 0;
    int pas;
    u16 *o;
    pa_cv = *(u32 *)cible;
    pa_alloue();
    if (!(o = pa_verrou(&out, &pas))) return appel(f, ecx, a, n);
    for (int y = 0; y < 480; y++) memcpy(pa_s + y * 640, o + y * pas, 1280);
    pa_libere(&out);
    for (int t = 0; t < 2; t++) {
        if (!(o = pa_verrou(&out, &pas))) break;
        for (int y = 0; y < 480; y++) memset(o + y * pas, t ? 255 : 0, 1280);
        pa_libere(&out);
        r = appel(f, ecx, a, n);
        if (!(o = pa_verrou(&out, &pas))) break;
        for (int y = 0; y < 480; y++) {
            u16 *l = o + y * pas, *d = pa_p[k][t] + y * 640;
            if (memcmp(d, l, 1280)) {
                memcpy(d, l, 1280);
                pa_neuf[k] = 1;
            }
            memcpy(l, pa_s + y * 640, 1280);
        }
        pa_libere(&out);
    }
    pa_a[k] = 1;
    return r;
}
static void __attribute__((thiscall)) pa_monde(u32 g, u32 cible)
{
    pa_monde_ = 1;
    cs(0x51c810, g, cible);
    pa_monde_ = 0;
    pa_a[0] = pa_a[1] = 0;
    pa_vu = 0;
}
static u32 __attribute__((thiscall)) pa_fond(u32 c, u32 a0, u32 a1, u32 a2, u32 a3, u32 a4, u32 a5, u32 a6, u32 a7, u32 a8, u32 a9)
{
    u32 a[10] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9};
    return pa_hd() ? pa_rend(0, c, 0x4325c0, c, a, 10) : appel(0x4325c0, c, a, 10);
}
static u32 __attribute__((thiscall)) pa_voile(u32 c, int *r, u32 coul, u32 mode)
{
    int q[4] = {0, 0, 640, 480};
    u32 a[3] = {(u32)(pa_hd() ? q : r), coul, mode};
    return pa_hd() ? pa_rend(0, c, 0x4235e0, c, a, 3) : appel(0x4235e0, c, a, 3);
}
static u32 __attribute__((thiscall)) pa_fen(u32 w, u32 cible)
{
    u32 a[1] = {cible};
    if (!pa_hd()) return appel(0x8d9940, w, a, 1);
    pa_vu = 1;
    return pa_rend(1, cible, 0x8d9940, w, a, 1);
}
/* screen size: 640x480 for everything that belongs to the menu */
static u32 tr_ecran, tr_pae, tr_pas_;
static u32 __attribute__((thiscall)) h_ecran(u32 s, u32 *t)
{
    u32 r = cs(tr_ecran, s, (u32)t);
    if (pa_hd() && !pa_monde_ && GetCurrentThreadId() == tid && (u32)__builtin_return_address(0) >= 0x452000 &&
        (u32)__builtin_return_address(0) < 0x4a0000) {
        t[0] = 640;
        t[1] = 480;
    }
    return r;
}
static u32 __attribute__((thiscall)) pa_l(u32 g) { return pa_menu ? res_l[op_res] : 640; }
static u32 __attribute__((thiscall)) pa_h(u32 g) { return pa_menu ? res_h[op_res] : 480; }
static void __attribute__((thiscall)) h_pae(u32 s)
{
    pa_menu = pa_op && op_res > 0 && *(u32 *)0xb5a650 && rc && actif;
    ct0(tr_pae, s);
    pa_un = pa_neuf[0] = 1;
    if (pa_menu) L("pause menu: %dx%d\n", W, H);
}
static void __attribute__((thiscall)) h_pas_(u32 s)
{
    ct0(tr_pas_, s);
    pa_menu = pa_vu = 0;
}
/* loading and saving show a 640x480 picture: back to that size, before the game starts to take the mission apart */
static int pa_petit(void)
{
    if (!pa_hd()) return 0;
    pa_menu = pa_vu = 0;
    ct2(0x474f60, 0, 640, 480);
    return 1;
}
static void __attribute__((thiscall)) pa_refait(u32 s) /* restart, saved game: end of the old mission. The new one sets its own size */
{
    pa_petit();
    ct0(0x5177b0, s);
}
static u32 __attribute__((thiscall)) pa_sauve(u32 s, u32 a) /* save: the menu stays */
{
    int p = pa_petit();
    u32 r = cs(0x51a4b0, s, a);
    if (p) {
        ct2(0x474f60, 0, res_l[op_res], res_h[op_res]);
        pa_menu = op_res > 0;
    }
    return r;
}
static void pa_pose(void)
{
    struct {
        u32 a, av;
        void *to;
    } t[] = {{0x464168, 0x51c810, pa_monde}, {0x4641f0, 0x4325c0, pa_fond},   {0x464237, 0x4235e0, pa_voile},
             {0x4641f9, 0x8d9940, pa_fen},   {0x464240, 0x8d9940, pa_fen},    {0x46427d, 0x4ed060, pa_h},
             {0x464289, 0x4ed050, pa_l},     {0x453ad9, 0x5177b0, pa_refait}, {0x45320d, 0x5177b0, pa_refait},
             {0x45252f, 0x51a4b0, pa_sauve}, {0x453a4c, 0x51a4b0, pa_sauve},  {0x453de9, 0x51a4b0, pa_sauve}};
    if (!pa_op) return;
    for (int f = 0; f < 2; f++)
        for (int i = 0; i < 12; i++)
            if (!ci_app(t[i].a, t[i].av, t[i].to, f)) {
                L("pause menu: unexpected code at %x, left as is\n", t[i].a);
                return;
            }
    tr_ecran = mktramp(0x40ee50, 7);
    jmp(0x40ee50, h_ecran, 7);
    tr_pae = mktramp(0x464270, 6);
    jmp(0x464270, h_pae, 6);
    tr_pas_ = mktramp(0x464340, 7);
    jmp(0x464340, h_pas_, 7);
}
static void pa_oubli(void)
{
    pa_t[0] = pa_t[1] = pa_t[2] = pa_pr = 0;
    pa_neuf[0] = pa_neuf[1] = 1;
}
/* added to the interface layer (premultiplied colours). The labels are part of the backdrop: it keeps its proportions like the
 * windows. The left edge of the main page, without any text, fills the
 * sides of all the pages */
static void pa_dessine(void)
{
    static GLint u[3];
    static u32 *im;
    if (!pa_pr) {
        pa_pr = mkprog("void main(){ gl_Position=gl_Vertex; gl_TexCoord[0]=gl_MultiTexCoord0; }",
                       "uniform sampler2D t,b; uniform vec2 k; vec4 lit(sampler2D s,vec2 p){ p-=.5; vec2 i=floor(p), "
                       "f=clamp((p-i-.5)*k+.5,0.,1.); return texture2D(s,(i+f+.5)/vec2(640.,480.)); } void main(){ vec2 "
                       "p=gl_TexCoord[0].xy*vec2(640.,480.); float d=max(12.-p.x,p.x-628.); vec4 c=lit(t,p); if(d>0.) "
                       "c=mix(c,lit(b,vec2(10.+d,p.y)),min(d/12.,1.)); gl_FragColor=c; }");
        u[0] = pglGetUniformLocation(pa_pr, "t");
        u[1] = pglGetUniformLocation(pa_pr, "k");
        u[2] = pglGetUniformLocation(pa_pr, "b");
    }
    if (!im) im = malloc(PA_N * 4);
    pglActiveTexture(GL_TEXTURE0);
    glViewport(0, 0, vw, vh);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    pglUseProgram(pa_pr);
    pglUniform1i(u[0], 0);
    pglUniform1i(u[2], 1);
    for (int k = 0; k < 2; k++) {
        if (!pa_a[k]) continue;
        if (!pa_t[k]) {
            glGenTextures(1, &pa_t[k]);
            pa_neuf[k] = 1;
        }
        glBindTexture(GL_TEXTURE_2D, pa_t[k]);
        if (pa_neuf[k]) {
            pa_neuf[k] = 0;
            for (int i = 0; i < PA_N; i++) {
                u32 n = pa_p[k][0][i], b = pa_p[k][1][i];
                int r = ((n >> 11) * 255 + 15) / 31, g = ((n >> 5 & 63) * 255 + 31) / 63, l = ((n & 31) * 255 + 15) / 31,
                    al = 255 - ((int)((b >> 5) & 63) - (int)((n >> 5) & 63)) * 255 / 63;
                if (n == b || al > 255) al = 255;
                if (n == 0 && b == 0xffff) al = 0;
                im[i] = (u32)al << 24 | l << 16 | g << 8 | r;
            }
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 640, 480, 0, GL_RGBA, GL_UNSIGNED_BYTE, im);
            if (!k && (pa_un || !pa_t[2])) {
                pa_un = 0;
                pglActiveTexture(GL_TEXTURE1);
                if (!pa_t[2]) glGenTextures(1, &pa_t[2]);
                glBindTexture(GL_TEXTURE_2D, pa_t[2]);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 640, 480, 0, GL_RGBA, GL_UNSIGNED_BYTE, im);
                filtre(1);
                pglActiveTexture(GL_TEXTURE0);
            }
        }
        pglActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, pa_t[2]);
        pglActiveTexture(GL_TEXTURE0);
        filtre(1);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        float x, f, u0 = 0;
        pa_cadre(&x, &f);
        float ex = f * vw / W, ey = vh / 480.f;
        if (!k) { /* up to the screen edges */
            u0 = x / (640 * f);
            x = 0;
        }
        x = x * 2 / W - 1;
        /* same filter choice as the rest of the 2D: none, linear, sharp */
        if (!op_f2)
            pglUniform2f(u[1], 1e6f, 1e6f);
        else if (op_f2 == 1)
            pglUniform2f(u[1], 1, 1);
        else
            pglUniform2f(u[1], ex > 1 ? ex : 1, ey > 1 ? ey : 1);
        glBegin(GL_TRIANGLE_STRIP);
        glTexCoord2f(-u0, 0);
        glVertex2f(x, 1);
        glTexCoord2f(1 + u0, 0);
        glVertex2f(-x, 1);
        glTexCoord2f(-u0, 1);
        glVertex2f(x, -1);
        glTexCoord2f(1 + u0, 1);
        glVertex2f(-x, -1);
        glEnd();
    }
    pglUseProgram(0);
    glDisable(GL_BLEND);
}
/* ring of the mission cursor (38x38): the mouse belongs to the menu */
static int pa_sans_repere(u32 *a)
{
    return pa_monde_ && pa_hd() && ok((void *)a[4], 40) && *(u32 *)a[4] == 0xae6b2c && ((u32 *)a[4])[1] == 38 && ((u32 *)a[4])[2] == 38;
}

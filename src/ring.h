/* ================= ground ring under the mouse, at screen rate =================
 * The game draws it in its 25 fps picture, on the map pixel under the mouse. Here its picture is kept apart, with what hides it around: the
 * scenery (mask of the game, read a little further than the ring) and the characters (difference between the scene with and without them)
 */
#define AN_M 32 /* how far the ring can go from its place in the frame, in map pixels */
#define AN_C 42 /* side of a picture: 38 and a margin of 2 */
static struct {
    int pret, nb;               /* nb: models drawn by the game before the ring */
    float x, y, s, ph, ph0;     /* ph: turn of the ring, in pictures, in this frame and the one before */
    int mw, mh, fx, fy, fw, fh; /* mask; window of the scene, in screen pixels */
} an_;
static int an_pris, an_f;
static u32 an_im[16 * AN_C * AN_C];
static u8 an_mk[256 * 256];
static GLuint an_tf, an_pr, an_at;
static GLint an_u[8];
/* number of a picture in its series: the game keeps them one after the other */
static int an_num(u32 s, int max)
{
    int i = 0;
    while (i < max && ok((void *)(s - 40 * (i + 1)), 40) && !memcmp((void *)(s - 40 * (i + 1)), (void *)s, 12)) i++;
    return i;
}
/* the 16 pictures of the ring (a quarter turn), without enlargement: each is drawn by the game on black then on white in the middle of the
 * screen, and the difference gives its transparency */
static int an_atlas(u32 *a, u32 ecx, u32 base)
{
    static u32 cle[5];
    u32 c[5] = {base, *(u32 *)(base + 24), a[5], a[6], a[8]};
    if (an_at && !memcmp(c, cle, sizeof c)) return 1;
    u32 self = *(u32 *)ecx, *out = 0, b[12];
    int X = W / 2, Y = H / 2, x0 = X - AN_C / 2, y0 = Y - AN_C / 2;
    static u16 av[AN_C * AN_C], no[AN_C * AN_C];
    memcpy(b, a, sizeof b);
    ((float *)b)[1] = X;
    ((float *)b)[2] = Y;
    ((float *)b)[3] = 1;
    b[9] = 0;
    for (int n = 0; n < 16; n++)
        for (int t = 0; t < 3; t++) {
            out = 0;
            if (cs(0x42feb0, self, (u32)&out) || !out) return 0;
            u16 *px = (u16 *)out[0];
            int pt = out[1] / 2;
            if ((void *)px != lastsrc || pt < W) {
                cs(0x42fee0, self, (u32)&out);
                return 0;
            }
            for (int j = 0; j < AN_C; j++) {
                u16 *l = px + (y0 + j) * pt + x0;
                if (!t && !n) memcpy(av + j * AN_C, l, AN_C * 2);
                if (t == 1) memcpy(no + j * AN_C, l, AN_C * 2);
                for (int i = 0; t == 2 && i < AN_C; i++) {
                    int N = no[j * AN_C + i], B = l[i], al = 255 - (((B >> 5 & 63) - (N >> 5 & 63)) * 255 + 31) / 63;
                    if (al > 255) al = 255;
                    an_im[(n * AN_C + j) * AN_C + i] =
                        al < 5 ? 0 : (u32)al << 24 | ((N & 31) * 255 / 31) << 16 | ((N >> 5 & 63) * 255 / 63) << 8 | (N >> 11) * 255 / 31;
                }
                if (t == 2)
                    memcpy(l, av + j * AN_C, AN_C * 2);
                else
                    memset(l, t ? 255 : 0, AN_C * 2);
            }
            cs(0x42fee0, self, (u32)&out);
            b[4] = base + 40 * n;
            if (t < 2) appel(tr_colle, ecx, b + 1, 11);
        }
    memcpy(cle, c, sizeof c);
    if (!an_at) glGenTextures(1, &an_at);
    pglActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, an_at);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, AN_C, 16 * AN_C, 0, GL_RGBA, GL_UNSIGNED_BYTE, an_im);
    filtre(0);
    return 1;
}
static int anneau(u32 *a, u32 ecx)
{
    u32 *q = (u32 *)a[4];
    float x = ((float *)a)[1], y = ((float *)a)[2], sc = ((float *)a)[3];
    if (!t_fil || !mv_on || uion != 1 || ui_cur >= 0 || q[1] != 38 || q[2] != 38 || q[4] != 19 || q[5] != 19 || W > 3840) return 0;
    if (fabsf(x - so_x) > 1.5f * sc + 2 || fabsf(y - so_y) > 1.5f * sc + 2 || !(sc > .2f)) return 0;
    int *fe = (int *)ecx, mw = 0, mh = 0;
    if (fe[1] || fe[2] || fe[3] != W || fe[4] != H) return 0;
    u32 *mk = (u32 *)a[9];
    if (mk) {
        u32 vt = *(u32 *)mk, r;
        __asm__ volatile("call *%2" : "=a"(r) : "c"(mk), "r"(*(u32 *)(vt + 0x14)) : "edx", "memory", "cc");
        if ((u8)r) {
            u32 conn = ((u32 *)vt)[3];
            if (conn != 0x951970 && conn != 0x982d20) return 0;
            mw = mh = 38 + 2 * AN_M;
            memset(an_mk, 0, mw * mh);
            for (int j = 0; j < mh; j++) masque_(conn, (u32)mk, j - AN_M, -AN_M, mw, an_mk + j * mw, a[10]);
            for (int i = 0; i < mw * mh; i++) an_mk[i] = an_mk[i] == 2 ? 255 : 0;
        }
    }
    int n = an_num(a[4], 15);
    if (!ok((void *)(a[4] - 40 * n), 640) || an_num(a[4] - 40 * n + 600, 15) != 15 || !an_atlas(a, ecx, a[4] - 40 * n)) return 0;
    /* the game changes the picture every two frames and shows 15 of the 16 */
    static u32 der_s, der_id;
    static int fois;
    if (der_id != ca_id) {
        der_id = ca_id;
        fois = der_s == a[4] ? fois + 1 : 0;
        der_s = a[4];
        float p = (n + (fois ? .5f : 0)) * 16 / 15, d = p - an_.ph;
        if (d < 0) d += 16;
        an_.ph0 = d < 2.5f ? p - d : p;
        an_.ph = p;
    }
    if (mapok && fabsf(mzo - sc) < .01f) { /* the game rounds this place; back on the grid of the ground */
        float gx = -(msx + mox) * mzo, gy = -(msy + moy) * mzo;
        x = gx + floorf((x - gx) / sc + .5f) * sc;
        y = gy + floorf((y - gy) / sc + .5f) * sc;
    }
    an_.x = x;
    an_.y = y;
    an_.s = sc;
    an_.mw = mw;
    an_.mh = mh;
    an_.pret = 1;
    an_.nb = nvu;
    an_pris = 0;
    return 1;
}
/* scene without its characters, around the ring */
static void an_fond(void)
{
    an_f = 0;
    if (!an_.pret || (an_pris && !neuf)) return;
    float k = (float)vw / W, m = (19 + AN_M) * an_.s;
    int x0 = (int)((an_.x - m) * k), y0 = (int)((an_.y - m) * k), x1 = (int)((an_.x + m) * k), y1 = (int)((an_.y + m) * k);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > vw) x1 = vw;
    if (y1 > vh) y1 = vh;
    an_.fx = x0;
    an_.fy = y0;
    an_.fw = x1 - x0;
    an_.fh = y1 - y0;
    if (an_.fw <= 0 || an_.fh <= 0) return;
    pglActiveTexture(GL_TEXTURE0);
    if (!an_tf) glGenTextures(1, &an_tf);
    glBindTexture(GL_TEXTURE_2D, an_tf);
    glCopyTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, x0, vh - y1, an_.fw, an_.fh, 0);
    filtre(0);
    an_f = 1;
}
/* in a room, the scenery is made of models too: it is drawn once without what comes after the ring */
static void scene_(void);
static int an_fait;
static void an_piece(void)
{
    an_fait = 0;
    if (!pi_m || !an_.pret || (an_pris && !neuf) || an_.nb <= 0 || an_.nb > nvu) return;
    int n = nvu;
    nvu = an_.nb;
    an_fait = 1;
    scene_();
    nvu = n;
    pglBindFramebuffer(GL_FRAMEBUFFER, fbo);
    an_fond();
}
static void an_publie(Tr *s)
{
    if (!neuf && an_pris) an_.pret = 0; /* no ring in this frame */
    if (!neuf) an_pris = 1;
    s->an = an_.pret && an_f;
    if (!s->an) return;
    if (!s->at[0]) glGenTextures(3, s->at);
    pglActiveTexture(GL_TEXTURE0);
    s->a_p[1] = an_.ph;
    s->a_p[0] = neuf ? an_.ph : an_.ph0;
    if (an_.mw) {
        glBindTexture(GL_TEXTURE_2D, s->at[1]);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, an_.mw, an_.mh, 0, GL_RED, GL_UNSIGNED_BYTE, an_mk);
        filtre(0);
    }
    /* the window goes with the frame, the other texture is used for the next one */
    GLuint t = s->at[2];
    s->at[2] = an_tf;
    an_tf = t;
    s->a_x = an_.x;
    s->a_y = an_.y;
    s->a_s = an_.s;
    int v[10] = {0, 0, 0, 0, an_.mw, an_.mh, an_.fx, an_.fy, an_.fw, an_.fh};
    memcpy(s->a_v, v, sizeof v);
    if (neuf) an_f = 0;
}
/* display thread: cx, cy = mouse; X, Y, r = place and scale of the scene; t = scene shown */
static void an_dessine(Tr *s, float ph, float cx, float cy, float X, float Y, float r, GLuint t, GLuint fo, int b)
{
    if (!s->an) return;
    if (!an_pr) {
        an_pr = mkprog(
            "#version 130\nvoid main(){gl_Position=ftransform();}",
            "#version 130\nuniform sampler2D a,m,f,s;uniform vec4 A;uniform vec4 I;uniform vec4 E;uniform vec4 M;uniform vec4 Z;uniform "
            "vec4 G;out vec4 c;\n"
            /* point of picture I.x of the ring, for the 2D filter */
            "vec4 TX(sampler2D s,ivec2 i,ivec2 z){i+=2;if(any(lessThan(i,ivec2(0)))||any(greaterThanEqual(i,ivec2(42))))return vec4(0.);"
            "return texelFetch(s,ivec2(i.x,i.y+42*int(I.x)),0);}\n"
            LIB
            "void main(){vec2 P=vec2(gl_FragCoord.x-G.x,G.z-(gl_FragCoord.y-G.y)),g=(P-A.xy)/A.w+19.;"
            "c=clamp(F(a,g,ivec2(38),vec2(1./A.w,0.),vec2(0.,1./A.w)),0.,1.);c.rgb=min(c.rgb,c.aaa);if(c.a<.01)discard;"
            "vec2 e=(P-E.xy)/E.z;if(M.z>0.){vec2 "
            "q=(floor(e/A.z)+.5-M.xy)/I.y+M.z*.5;if(texelFetch(m,ivec2(clamp(floor(q),vec2(0),vec2(M.z-1."
            "))),0).r>.5)discard;}ivec2 w=ivec2(floor(e)-Z.xy);if(all(greaterThanEqual(w,ivec2(0)))&&all(lessThan(w,ivec2(Z.zw)))){vec3 "
            "d=abs(texelFetch(f,ivec2(w.x,int(Z.w)-1-w.y),0).rgb-texelFetch(s,ivec2(int(floor(e.x)),int(G.z)-1-int(floor(e.y))),0).rgb);"
            "if(max(d.r,max(d.g,d.b))>.012)discard;}}");
        static const char *n[7] = {"A", "I", "E", "M", "Z", "G", "fl"};
        for (int i = 0; i < 7; i++) an_u[i] = pglGetUniformLocation(an_pr, n[i]);
        pglUseProgram(an_pr);
        pglUniform1i(pglGetUniformLocation(an_pr, "a"), 0);
        pglUniform1i(pglGetUniformLocation(an_pr, "m"), 1);
        pglUniform1i(pglGetUniformLocation(an_pr, "f"), 2);
        pglUniform1i(pglGetUniformLocation(an_pr, "s"), 3);
    }
    int *v = s->a_v;
    /* same pixels as the map: its grid, shown where the scene is; the ring is centred on the map pixel under the mouse */
    float k = (float)s->w / s->W, pas = s->a_s * k * r, x = X + s->a_x * k * r, y = Y + s->a_y * k * r;
    x += floorf((cx + .5f - x) / pas) * pas;
    y += floorf((cy + .5f - y) / pas) * pas;
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    pglUseProgram(an_pr);
    pglUniform1i(an_u[6], op_f2);
    pglUniform4f(an_u[0], x, y, k, pas);
    pglUniform4f(an_u[1], ph, s->a_s, 0, 0);
    pglUniform4f(an_u[2], X, Y, r, 0);
    pglUniform4f(an_u[3], s->a_x, s->a_y, v[4], v[5]);
    pglUniform4f(an_u[4], v[6], v[7], fo ? v[8] : 0, v[9]);
    pglUniform4f(an_u[5], s->vx, b, s->h, 0);
    GLuint tt[4] = {an_at, s->at[1], fo, t};
    for (int i = 3; i >= 0; i--) {
        pglActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, tt[i]);
    }
    float m = 23 * pas + 2, x0 = x - m, y0 = y - m, x1 = x + m, y1 = y + m;
    glBegin(GL_TRIANGLE_STRIP);
    glVertex2f(x0, y0);
    glVertex2f(x1, y0);
    glVertex2f(x0, y1);
    glVertex2f(x1, y1);
    glEnd();
    glDisable(GL_BLEND);
    pglUseProgram(0);
}

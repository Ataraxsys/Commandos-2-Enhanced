/* ================= ground ring under the mouse, at screen rate =================
 * The game draws it in its 25 fps picture, on the map pixel under the mouse. Here its picture is kept apart, with what hides it around: the
 * scenery (mask of the game, read a little further than the ring) and the characters (difference between the scene with and without them)
 */
#define AN_M 32 /* how far the ring can go from its place in the frame, in map pixels */
#define AN_T 640
static struct {
    int pret, w, h, x0, y0; /* picture: size, corner from the centre of the ring */
    float x, y, s;
    int mw, mh, fx, fy, fw, fh; /* mask; window of the scene, in screen pixels */
} an_;
static int an_pris, an_f;
static u32 an_im[AN_T * AN_T];
static u8 an_mk[256 * 256];
static GLuint an_tf, an_pr;
static GLint an_u[8];
static int anneau(u32 *a, u32 ecx)
{
    u32 *q = (u32 *)a[4];
    float x = ((float *)a)[1], y = ((float *)a)[2], sc = ((float *)a)[3];
    if (!t_fil || !mv_on || uion != 1 || ui_cur >= 0 || q[1] != 38 || q[2] != 38 || q[4] != 19 || q[5] != 19 || W > 3840) return 0;
    if (fabsf(x - so_x) > 1.5f * sc + 2 || fabsf(y - so_y) > 1.5f * sc + 2 || !(sc > .2f)) return 0;
    int *fe = (int *)ecx, w = (int)ceilf(38 * sc) + 4, h = w, mw = 0, mh = 0;
    if (fe[1] || fe[2] || fe[3] != W || fe[4] != H || w > AN_T || w > W || h > H) return 0;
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
    /* its picture alone, drawn in the middle of the screen */
    u32 self = *(u32 *)ecx, *out = 0, b[12];
    if (cs(0x42feb0, self, (u32)&out) || !out) return 0;
    u16 *px = (u16 *)out[0];
    int pt = out[1] / 2, X = W / 2, Y = H / 2, x0 = X - w / 2, y0 = Y - h / 2;
    if ((void *)px != lastsrc || pt < W) {
        cs(0x42fee0, self, (u32)&out);
        return 0;
    }
    /* on black then on white: the difference gives its transparency */
    static u16 av[AN_T * AN_T], no[AN_T * AN_T];
    memcpy(b, a, sizeof b);
    ((float *)b)[1] = X;
    ((float *)b)[2] = Y;
    b[9] = 0;
    for (int t = 0; t < 3; t++) {
        if (t) {
            out = 0;
            if (cs(0x42feb0, self, (u32)&out) || !out) return 1;
            px = (u16 *)out[0];
            pt = out[1] / 2;
        }
        for (int j = 0; j < h; j++) {
            u16 *l = px + (y0 + j) * pt + x0;
            if (!t) memcpy(av + j * w, l, w * 2);
            if (t == 1) memcpy(no + j * w, l, w * 2);
            for (int i = 0; t == 2 && i < w; i++) {
                int N = no[j * w + i], B = l[i], al = 255 - (((B >> 5 & 63) - (N >> 5 & 63)) * 255 + 31) / 63;
                if (al > 255) al = 255;
                an_im[j * w + i] =
                    al < 5 ? 0 : (u32)al << 24 | ((N & 31) * 255 / 31) << 16 | ((N >> 5 & 63) * 255 / 63) << 8 | (N >> 11) * 255 / 31;
            }
            if (t == 2)
                memcpy(l, av + j * w, w * 2);
            else
                memset(l, t ? 255 : 0, w * 2);
        }
        cs(0x42fee0, self, (u32)&out);
        if (t < 2) appel(tr_colle, ecx, b + 1, 11);
    }
    an_.w = w;
    an_.h = h;
    an_.x0 = x0 - X;
    an_.y0 = y0 - Y;
    an_.x = x;
    an_.y = y;
    an_.s = sc;
    an_.mw = mw;
    an_.mh = mh;
    an_.pret = 1;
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
static void an_publie(Tr *s)
{
    if (!neuf && an_pris) an_.pret = 0; /* no ring in this frame */
    if (!neuf) an_pris = 1;
    s->an = an_.pret && an_f;
    if (!s->an) return;
    if (!s->at[0]) glGenTextures(3, s->at);
    pglActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, s->at[0]);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, an_.w, an_.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, an_im);
    filtre(0);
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
    int v[10] = {an_.w, an_.h, an_.x0, an_.y0, an_.mw, an_.mh, an_.fx, an_.fy, an_.fw, an_.fh};
    memcpy(s->a_v, v, sizeof v);
    if (neuf) an_f = 0;
}
/* display thread: cx, cy = mouse; X, Y, r = place and scale of the scene; t = scene shown */
static void an_dessine(Tr *s, float cx, float cy, float X, float Y, float r, GLuint t, int b)
{
    if (!s->an) return;
    if (!an_pr) {
        an_pr = mkprog(
            "#version 130\nvoid main(){gl_Position=ftransform();}",
            "#version 130\nuniform sampler2D a,m,f,s;uniform vec4 A;uniform vec4 I;uniform vec4 E;uniform vec4 M;uniform vec4 F;uniform "
            "vec4 "
            "G;out vec4 c;void main(){vec2 P=vec2(gl_FragCoord.x-G.x,G.z-(gl_FragCoord.y-G.y));ivec2 i=ivec2(floor((P-A.xy)/A.z-I.zw));"
            "if(any(lessThan(i,ivec2(0)))||any(greaterThanEqual(i,ivec2(I.xy))))discard;c=texelFetch(a,i,0);if(c.a<.01)discard;"
            "vec2 e=(P-E.xy)/E.z;if(M.z>0.){vec2 "
            "q=(floor(e/A.z)+.5-M.xy)/A.w+M.z*.5;if(texelFetch(m,ivec2(clamp(floor(q),vec2(0),vec2(M.z-1."
            "))),0).r>.5)discard;}ivec2 w=ivec2(floor(e)-F.xy);if(all(greaterThanEqual(w,ivec2(0)))&&all(lessThan(w,ivec2(F.zw)))){vec3 "
            "d=abs(texelFetch(f,ivec2(w.x,int(F.w)-1-w.y),0).rgb-texelFetch(s,ivec2(int(floor(e.x)),int(G.z)-1-int(floor(e.y))),0).rgb);"
            "if(max(d.r,max(d.g,d.b))>.012)discard;}}");
        static const char *n[7] = {"A", "I", "E", "M", "F", "G", "a"};
        for (int i = 0; i < 6; i++) an_u[i] = pglGetUniformLocation(an_pr, n[i]);
        pglUseProgram(an_pr);
        pglUniform1i(pglGetUniformLocation(an_pr, "a"), 0);
        pglUniform1i(pglGetUniformLocation(an_pr, "m"), 1);
        pglUniform1i(pglGetUniformLocation(an_pr, "f"), 2);
        pglUniform1i(pglGetUniformLocation(an_pr, "s"), 3);
    }
    int *v = s->a_v;
    float k = (float)s->w / s->W, x = cx - s->a_s * k * .5f, y = cy - s->a_s * k * .5f;
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    pglUseProgram(an_pr);
    pglUniform4f(an_u[0], floorf(x + .5f), floorf(y + .5f), k, s->a_s);
    pglUniform4f(an_u[1], v[0], v[1], v[2], v[3]);
    pglUniform4f(an_u[2], X, Y, r, 0);
    pglUniform4f(an_u[3], s->a_x, s->a_y, v[4], v[5]);
    pglUniform4f(an_u[4], v[6], v[7], v[8], v[9]);
    pglUniform4f(an_u[5], s->vx, b, s->h, 0);
    GLuint tt[4] = {s->at[0], s->at[1], s->at[2], t};
    for (int i = 3; i >= 0; i--) {
        pglActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, tt[i]);
    }
    float x0 = x + v[2] * k - 2, y0 = y + v[3] * k - 2, x1 = x0 + v[0] * k + 4, y1 = y0 + v[1] * k + 4;
    glBegin(GL_TRIANGLE_STRIP);
    glVertex2f(x0, y0);
    glVertex2f(x1, y0);
    glVertex2f(x0, y1);
    glVertex2f(x1, y1);
    glEnd();
    glDisable(GL_BLEND);
    pglUseProgram(0);
}

/* ================= binoculars =================
 * What is seen through them is a small view of a building, a quarter of the screen: 160x120 at first, 960x540 in 3840x2160. The game
 * (0x655950) puts a picture of 156x116 on it and distorts what is under the two glasses, always at the same size: only its corner was covered
 * in high resolution. Here both follow the size of the view. The same enlargement in both directions, the glasses stay round; the picture goes
 * past the top and the bottom if need be, never the glasses. By default the game draws the characters with its own pixels and all is distorted
 * here; fine_effects: they have the 3D rendering of the rest of the game, and the graphics card distorts the view once they are drawn
 */
static u32 tr_jum;
static struct {
    u32 im, src;
    int w, h, f;   /* what the tables below were made for */
    u32 *c;        /* picture at the size of the view, premultiplied */
    short (*d)[2]; /* place read through the glasses, from each point, in 1/16 pixel */
    u16 *v;
    int neuf, x, y; /* to be sent to the graphics card; place of the view */
} ju_;
__attribute__((target("sse2,fpmath=sse"), force_align_arg_pointer, noinline)) static void ju_tables(u32 *im, int iw, int ih, float *l, int lw,
                                                                                                  int lh, int w, int h)
{
    int x0 = iw, y0 = ih, x1 = 0, y1 = 0;
    for (int y = 0; y < ih; y++)
        for (int x = 0; x < iw; x++)
            if (!(im[y * iw + x] >> 24)) {
                if (x < x0) x0 = x;
                if (x > x1) x1 = x;
                if (y < y0) y0 = y;
                if (y > y1) y1 = y;
            }
    float k = max((float)w / iw, (float)h / ih);
    if (x1 > x0 && y1 > y0) k = min(k, min((float)w / (x1 - x0 + 7), (float)h / (y1 - y0 + 7)));
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float X = (x + .5f - w * .5f) / k + iw * .5f, Y = (y + .5f - h * .5f) / k + ih * .5f, a = X - .5f, b = Y - .5f;
            int i = (int)floorf(a), j = (int)floorf(b), t = 0;
            a -= i;
            b -= j;
            if (op_f2 != 1) { /* sharp: blended over one point of the screen only */
                float n = op_f2 ? k : 1e6f;
                a = (a - .5f) * n + .5f;
                b = (b - .5f) * n + .5f;
                a = a < 0 ? 0 : a > 1 ? 1 : a;
                b = b < 0 ? 0 : b > 1 ? 1 : b;
            }
            u32 c = 0, p[4];
            for (int q = 0; q < 4; q++) {
                int u = i + (q & 1), v = j + (q >> 1);
                u = u < 0 ? 0 : u >= iw ? iw - 1 : u;
                v = v < 0 ? 0 : v >= ih ? ih - 1 : v;
                p[q] = im[v * iw + u];
            }
            for (t = 0; t < 32; t += 8) {
                float e = (p[0] >> t & 255) * (1 - a) + (p[1] >> t & 255) * a, f = (p[2] >> t & 255) * (1 - a) + (p[3] >> t & 255) * a;
                c |= (u32)(e + (f - e) * b + .5f) << t;
            }
            ju_.c[y * w + x] = c;
            float dx = 0, dy = 0;
            if (l) { /* two lenses side by side, which meet in the middle */
                X -= iw * .5f;
                X += X < 0 ? lw - .5f : -.5f;
                Y += (lh - ih) * .5f - .5f;
                i = (int)floorf(X);
                j = (int)floorf(Y);
                if (i >= 0 && j >= 0 && i + 1 < lw && j + 1 < lh) {
                    float *o = l + (j * lw + i) * 4, *n = o + lw * 4;
                    a = X - i;
                    b = Y - j;
                    if (o[2] > 0 && o[6] > 0 && n[2] > 0 && n[6] > 0) {
                        dx = (o[0] * (1 - a) + o[4] * a) * (1 - b) + (n[0] * (1 - a) + n[4] * a) * b;
                        dy = (o[1] * (1 - a) + o[5] * a) * (1 - b) + (n[1] * (1 - a) + n[5] * a) * b;
                    }
                }
            }
            ju_.d[y * w + x][0] = (short)(dx * k * 16);
            ju_.d[y * w + x][1] = (short)(dy * k * 16);
        }
}
static u32 __attribute__((thiscall)) h_jum(u32 o, u32 cible)
{
    int *fe = (int *)cible, mode = *(int *)(o + 12);
    u32 *q = *(u32 **)(o + 8), *out = 0, self = *(u32 *)cible;
    if (!mode || GetCurrentThreadId() != tid || !ok(q, 40) || !ok(fe, 20)) return cs(tr_jum, o, cible);
    int iw = q[1], ih = q[2], w = fe[3], h = fe[4], tw = w, th = h;
    if (iw < 8 || ih < 8 || iw > 512 || ih > 512 || iw > W || ih > H || (w < iw * 6 / 5 && h < ih * 6 / 5) || w < 64 || h < 64 || w > W ||
        h > H || fe[1] < 0 || fe[2] < 0 || fe[1] + w > W || fe[2] + h > H)
        return cs(tr_jum, o, cible);
    if (ju_hd) { /* in pixels of the screen */
        tw = (w * vw + W / 2) / W;
        th = (h * vh + H / 2) / H;
    }
    if (!ju_.c || ju_.im != (u32)q || ju_.src != q[7] || ju_.w != tw || ju_.h != th || ju_.f != op_f2) {
        u32 *im = malloc(iw * ih * 4), t[16];
        static float *l;
        static int lw, lh;
        if (mode == 1 && !l) l = lu_lit(*(u32 *)0xb58488, 8, &lw, &lh);
        free(ju_.c);
        free(ju_.d);
        free(ju_.v);
        ju_.c = malloc(tw * th * 4);
        ju_.d = malloc(tw * th * 4);
        ju_.v = malloc(tw * th * 2);
        memcpy(t, fe, 20);
        t[1] = t[2] = 0; /* the whole picture: the view may be smaller */
        t[3] = W;
        t[4] = H;
        int bon = im && ju_.c && ju_.d && ju_.v && sprite_rvba((u32)q, (u32)t, 0, 0, im);
        if (bon) ju_tables(im, iw, ih, mode == 1 ? l : 0, lw, lh, tw, th);
        free(im);
        if (!bon) {
            free(ju_.c);
            ju_.c = 0;
            return cs(tr_jum, o, cible);
        }
        ju_.im = (u32)q;
        ju_.src = q[7];
        ju_.w = tw;
        ju_.h = th;
        ju_.neuf = 1;
        ju_.f = op_f2;
        L("binoculars: %dx%d on %dx%d\n", iw, ih, tw, th);
    }
    if (ju_hd) {
        ju_.x = fe[1];
        ju_.y = fe[2];
        ju_vu = 1;
        return 0;
    }
    if (cs(0x42feb0, self, (u32)&out) || !out) return 0;
    int pt = out[1] / 2;
    u16 *px = (u16 *)out[0] + fe[2] * pt + fe[1];
    for (int y = 0; y < h; y++) memcpy(ju_.v + y * w, px + y * pt, w * 2);
    for (int y = 0; y < h; y++) {
        u16 *l = px + y * pt;
        u32 *c = ju_.c + y * w;
        short(*d)[2] = ju_.d + y * w;
        for (int x = 0; x < w; x++) {
            int a = c[x] >> 24, r = c[x] & 255, g = c[x] >> 8 & 255, b = c[x] >> 16 & 255;
            if (a < 255) {
                int X = x * 16 + d[x][0], Y = y * 16 + d[x][1];
                X = X < 0 ? 0 : X > (w - 2) * 16 ? (w - 2) * 16 : X;
                Y = Y < 0 ? 0 : Y > (h - 2) * 16 ? (h - 2) * 16 : Y;
                u16 *p = ju_.v + (Y >> 4) * w + (X >> 4);
                int e = X & 15, f = Y & 15, m[4] = {(16 - e) * (16 - f), e * (16 - f), (16 - e) * f, e * f}, R = 0, G = 0, B = 0;
                for (int k = 0; k < 4; k++) {
                    int n = p[(k & 1) + (k >> 1) * w];
                    R += (n >> 11) * m[k];
                    G += (n >> 5 & 63) * m[k];
                    B += (n & 31) * m[k];
                }
                a = 255 - a;
                l[x] = ((r * 31 / 255 * 256 * 255 + R * a) / 65280) << 11 | ((g * 63 / 255 * 256 * 255 + G * a) / 65280) << 5 |
                       (b * 31 / 255 * 256 * 255 + B * a) / 65280;
            } else
                l[x] = (r >> 3) << 11 | (g >> 2) << 5 | b >> 3;
        }
    }
    cs(0x42fee0, self, (u32)&out);
    return 0;
}
/* fine_effects: the small view is drawn with its characters, it is read again and distorted, then the picture of the binoculars covers it.
 * X, Y, LX, LY: place of its layer */
static GLuint ju_pr, ju_t[3];
static GLint ju_u;
static void ju_oubli(void)
{
    ju_pr = ju_t[0] = 0;
    ju_.neuf = 1;
}
static void ju_dessine(int base, int X, int Y, int LX, int LY)
{
    int w = ju_.w, h = ju_.h, x = X + (ju_.x * LX + W / 2) / W, y = vh - (Y + (ju_.y * LY + H / 2) / H) - h;
    if (!ju_.c) return;
    if (!ju_pr) {
        ju_pr = mkprog(VB, "#version 130\nuniform sampler2D v,a,d;uniform vec4 R;out vec4 c;\n"
                           "void main(){vec2 f=gl_FragCoord.xy-R.xy;ivec2 q=ivec2(int(f.x),int(R.w-f.y));vec4 A=texelFetch(a,q,0);"
                           "vec2 n=texelFetch(d,q,0).rg;vec3 s=vec3(0.);for(int j=0;j<2;j++)for(int i=0;i<2;i++)"
                           "s+=texture(v,clamp(f+(vec2(float(i),float(j))-.5)*.5+vec2(n.x,-n.y),vec2(.5),R.zw-.5)/R.zw).rgb;"
                           "c=vec4(s*.25*(1.-A.a)+A.rgb,1.);}");
        pglUseProgram(ju_pr);
        pglUniform1i(pglGetUniformLocation(ju_pr, "v"), 0);
        pglUniform1i(pglGetUniformLocation(ju_pr, "a"), 1);
        pglUniform1i(pglGetUniformLocation(ju_pr, "d"), 2);
        ju_u = pglGetUniformLocation(ju_pr, "R");
    }
    if (!ju_t[0]) glGenTextures(3, ju_t);
    pglActiveTexture(GL_TEXTURE0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    if (ju_.neuf) {
        float *f = malloc(w * h * 8);
        if (!f) return;
        for (int i = 0; i < w * h; i++) {
            f[2 * i] = ju_.d[i][0] / 16.f;
            f[2 * i + 1] = ju_.d[i][1] / 16.f;
        }
        glBindTexture(GL_TEXTURE_2D, ju_t[2]);
        filtre(0);
        glTexImage2D(GL_TEXTURE_2D, 0, 0x822F, w, h, 0, 0x8227, GL_FLOAT, f); /* GL_RG16F */
        glBindTexture(GL_TEXTURE_2D, ju_t[1]);
        filtre(0);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, ju_.c);
        glBindTexture(GL_TEXTURE_2D, ju_t[0]);
        filtre(1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
        free(f);
        ju_.neuf = 0;
    }
    pglBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
    pglBindFramebuffer(GL_DRAW_FRAMEBUFFER, fb1);
    pglBlitFramebuffer(x, y, x + w, y + h, x, y, x + w, y + h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    pglBindFramebuffer(GL_READ_FRAMEBUFFER, fb1);
    glBindTexture(GL_TEXTURE_2D, ju_t[0]);
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, x, y, w, h);
    pglBindFramebuffer(GL_FRAMEBUFFER, fbo);
    GLint av[3];
    for (int i = 2; i >= 0; i--) {
        pglActiveTexture(GL_TEXTURE0 + i);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, av + i);
        glBindTexture(GL_TEXTURE_2D, ju_t[i]);
    }
    pglUseProgram(ju_pr);
    pglUniform4f(ju_u, x, y, w, h);
    glViewport(0, 0, vw, vh);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_SCISSOR_TEST);
    glScissor(x, y, w, h);
    glDrawArrays(GL_TRIANGLE_STRIP, base, 4);
    glDisable(GL_SCISSOR_TEST);
    for (int i = 2; i >= 0; i--) {
        pglActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, av[i]);
    }
}

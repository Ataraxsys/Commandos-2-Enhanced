/* ================= noise and shock waves at screen rate =================
 * A running character or an explosion sends out waves that distort the ground. The game has 11 pictures of it (ONDAS.GRL, one quarter of
 * the ring: how far each point is pulled outwards) and shows one per frame. Here the distortion is computed on the ground of each view,
 * under the characters, with the ring growing between two pictures */
#define ON_N 24
#define ON_W 150
#define ON_H 96
#define ON_M 16 /* margin of the mask, in map pixels */
typedef struct {
    u32 obj;
    int idx, masque, fin; /* fin: last picture of the previous wave, fading out */
    float x, y, u;        /* place from the corner of the map, turn */
    float x0, y0, u0;     /* the same in the previous frame */
    float s;              /* size: 1 for most characters, less for the quiet ones */
    int mw, mh;           /* half size of the mask, in map pixels */
    int ord;              /* in a room, the scenery is made of models: number of models drawn before the wave. Outside: -1 */
    u8 *mk;
} Onde;
static Onde on_[ON_N], on_p[ON_N];
static int on_n, on_np, on_id = -1, on_pid = -1, on_lu;
static u8 on_im[11 * ON_W * ON_H], *on_mk[ON_N];
static int on_mc[ON_N];
static GLuint on_pr, on_ti, on_tf, on_tm;
static GLint on_u[5];
static int on_tw, on_th;
/* reads the 11 pictures the way 0x938AF0 does; -1 if they are not the expected ones */
static int on_charge(void)
{
    static const u8 plus[11] = {17, 45, 71, 94, 113, 128, 139, 116, 90, 53, 20};
    if (on_lu) return on_lu;
    on_lu = -1;
    u32 g = *(u32 *)0xb5a650, a = 0xb49ff4;
    if (!ok((void *)g, 0x30)) return on_lu;
    u32 c = appel(0x64abd0, g + 0x28, &a, 1);
    if (!c) return on_lu;
    for (int k = 0; k < 11; k++) {
        char nom[16];
        sprintf(nom, "ONDA_%02dD", k);
        a = (u32)nom;
        u32 s = appel(0x4206e0, c, &a, 1);
        if (!s || !ok((void *)s, 40) || ((u32 *)s)[1] != ON_W || ((u32 *)s)[2] != ON_H) return on_lu;
        int m = 0;
        for (int j = 0; j < ON_H; j++) {
            u8 l[512];
            u32 b[4] = {(u32)l, j, 0, ON_W};
            memset(l, 0, sizeof l);
            appel(((u32 *)*(u32 *)s)[4], s, b, 4);
            memcpy(on_im + (k * ON_H + j) * ON_W, l, ON_W);
            for (int i = 0; i < ON_W; i++)
                if (l[i] > m) m = l[i];
        }
        if (m != plus[k]) {
            L("waves: picture %d not recognised (%d), left to the game\n", k, m);
            return on_lu;
        }
    }
    return on_lu = 1;
}
/* called instead of the drawing of a wave: returns 1 if it is drawn here */
int __cdecl on_prend(u32 *a, u32 o, u32 *bp)
{
    int *fe = (int *)a[1];
    float x = ((float *)bp)[-2], y = ((float *)bp)[-1], sc = ((float *)a)[5], t = ((float *)a)[6];
    if (!actif || !rc || GetCurrentThreadId() != tid || !t_fil || !mv_on || uion != 1 || !ca_ok || !(mapok || pi_m) || ui_cur >= 0)
        return 0;
    if (!ok(fe, 20) || fe[1] || fe[2] || fe[3] != W || fe[4] != H || !(t > .05f && t < 8) || !(fabsf(sc - ca_z) < .001f)) return 0;
    if (a[4] > 10 || on_charge() < 0) return 0;
    if (on_id != ca_id) {
        memcpy(on_p, on_, sizeof on_p);
        on_np = on_n;
        on_pid = on_id;
        on_n = 0;
        on_id = ca_id;
    }
    if (on_n >= ON_N) return 0;
    Onde *v = &on_[on_n];
    v->obj = o;
    v->idx = a[4];
    v->u = v->u0 = v->idx;
    v->x = v->x0 = (x - ca_x) / sc;
    v->y = v->y0 = (y - ca_y) / sc;
    v->masque = v->fin = 0;
    v->s = t;
    v->ord = pi_m ? nvu : -1;
    u32 mk = bp[6];
    if (mk && (u8)appel(((u32 *)*(u32 *)mk)[5], mk, 0, 0)) {
        u32 conn = ((u32 *)*(u32 *)mk)[3];
        if (conn != 0x951970 && conn != 0x982d20) return 0;
        int w = *(int *)(o + 0x164) / 2 + ON_M, h = *(int *)(o + 0x168) / 2 + ON_M, l = 2 * w, n = l * 2 * h;
        if (w <= ON_M || h <= ON_M || w > 2048 || h > 2048) return 0;
        if (on_mc[on_n] < n) {
            u8 *b = realloc(on_mk[on_n], n);
            if (!b) return 0;
            on_mk[on_n] = b;
            on_mc[on_n] = n;
        }
        v->mk = on_mk[on_n];
        v->mw = w;
        v->mh = h;
        memset(v->mk, 0, n);
        for (int j = 0; j < 2 * h; j++) masque_(conn, mk, j - ON_M, -ON_M, l, v->mk + j * l, 0);
        for (int i = 0; i < n; i++) v->mk[i] = v->mk[i] == 2 ? 255 : 0;
        v->masque = 1;
    }
    on_n++;
    v->u0 = v->u - 1;
    for (int k = 0; on_pid == ca_id - 1 && k < on_np; k++) {
        Onde *p = &on_p[k];
        if (p->obj != o || p->fin || fabsf(p->x - v->x) > 40 || fabsf(p->y - v->y) > 40) continue;
        v->x0 = p->x;
        v->y0 = p->y;
        if (p->idx < v->idx)
            v->u0 = p->idx;
        else if (p->idx == 10 && on_n < ON_N) { /* starts again: the old one ends */
            Onde *f = &on_[on_n++];
            *f = *v;
            f->fin = 1;
            f->u0 = 10;
            f->u = 11;
        }
        break;
    }
    return 1;
}
static int on_la(void) { return on_id == ca_id && (mapok || pi_m) && actif ? on_n : 0; }
static int on_ici(int k)
{
    for (int i = 0, n = on_la(); i < n; i++)
        if (on_[i].ord == k) return 1;
    return 0;
}
static float on_ex, on_ey; /* rotating room: shift of the camera of the view, in game pixels */
/* in the picture being drawn, once the ground is there (ord: see Onde); a = progress between the two frames */
static void on_dessine(float a, int ord)
{
    int n = on_la();
    if (!n || !on_ici(ord)) return;
    if (!on_pr) {
        on_pr = mkprog(
            "#version 130\nvoid main(){gl_Position=ftransform();}",
            "#version 130\nuniform sampler2D f,i,m;uniform vec4 C;uniform vec4 R;uniform vec4 G;uniform vec4 D;uniform vec4 Q;out vec4 c;"
            /* centre of the point of the 3D rendering */
            "vec2 N(vec2 a){return (floor((a-Q.xy)/Q.z)+.5)*Q.z+Q.xy;}"
            /* half width of the ring in each picture */
            "const float r[13]=float[13](4.,15.,31.,46.,63.,78.,95.,107.,117.,126.,135.,139.,142.);"
            "float T(vec2 q,int k){if(k<0||k>10||q.x>=149.5||q.y>=95.5)return 0.;"
            "return "
            "(Q.w>.5?texelFetch(i,ivec2(int(150.-q.x),k*96+int(96.-q.y)),0):texture(i,vec2((150.-max(q.x,.5))/"
            "150.,(float(k)*96.+96.-max(q.y,.5))/1056.))).r*255.;}"
            /* the way 0x938DF0 does it, in whole map pixels counted from the centre of the wave: point of the drawing -> point of the
             * picture, on either half */
            "int J(int i,int h,int o){int n=((h<<16)+o-1)/o;return i<0||i>=2*n?-1:((i<n?i:2*n-1-i)*o)>>16;}"
            "void main(){vec2 s=N(vec2(gl_FragCoord.x,G.x-gl_FragCoord.y)),p=(s-C.xy)/C.z,q=abs(p);if(q.x>=150.||q.y>=96.)discard;"
            "if(D.z>.5){ivec2 h=ivec2(G.yz),w=ivec2(floor(p*D.w-D.xy))+h;if(texelFetch(m,clamp(w,ivec2(0),2*h-1),0).r>.5)discard;}"
            "float u=clamp(C.w,-1.,11.),k=min(floor(u),10.),t=u-k;int n=int(k);float z=mix(r[n+1],r[n+2],t);"
            "vec2 e;if(Q.w>.5){float g=C.z/Q.z,y=g/D.w;int o=int(65536./D.w),f=int(g*65536.);vec2 b=floor(C.xy/Q.z+.01);"
            "ivec2 "
            "w=((ivec2(150,96)<<16)+o-1)/o,i=ivec2(floor((s/Q.z-b)/"
            "y+.0001))+w,a=ivec2(J(i.x,150,o),J(i.y,96,o));if(a.x<0||a.y<0)discard;q=vec2(149.5,95.5)-vec2(a);"
            "float d=mix(T(q*(r[n+1]/z),n),T(q*(r[n+2]/z),n+1),t);if(d<.5)discard;"
            "a-=ivec2(ceil((q-.5)*d/vec2(1350.,864.)-.0001));"
            "if(i.x>=w.x)a.x=299-a.x;if(i.y>=w.y)a.y=191-a.y;"
            "e=(b-vec2(ivec2(vec2(300.,192.)*g)/2)+vec2((a*f)>>16)+.5)*Q.z;}else{"
            "float d=mix(T(q*(r[n+1]/z),n),T(q*(r[n+2]/z),n+1),t);if(d<1.)discard;"
            "e=N(min(q*(1.+d/vec2(1350.,864.)),vec2(149.9,95.9))*sign(p)*C.z+C.xy);}"
            "ivec2 g=ivec2(int(floor(e.x)),int(G.x)-1-int(floor(e.y)))-ivec2(R.xy);"
            "if(any(lessThan(g,ivec2(0)))||any(greaterThanEqual(g,ivec2(R.zw))))discard;c=texelFetch(f,g,0);}");
        static const char *nom[5] = {"C", "R", "G", "D", "Q"};
        for (int i = 0; i < 5; i++) on_u[i] = pglGetUniformLocation(on_pr, nom[i]);
        pglUseProgram(on_pr);
        pglUniform1i(pglGetUniformLocation(on_pr, "f"), 0);
        pglUniform1i(pglGetUniformLocation(on_pr, "i"), 1);
        pglUniform1i(pglGetUniformLocation(on_pr, "m"), 2);
        glGenTextures(1, &on_ti);
        glGenTextures(1, &on_tf);
        on_tw = 0;
        glGenTextures(1, &on_tm);
        glBindTexture(GL_TEXTURE_2D, on_ti);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, ON_W, 11 * ON_H, 0, GL_RED, GL_UNSIGNED_BYTE, on_im);
        filtre(1);
    }
    float k = (float)vw / W, z = ca_z * k;
    /* by default, exactly what the game draws, whose points follow the wave; fine_effects: the points of the 3D rendering around it */
    float P = on_fin ? pas3(ca_z, 1) : 1, gx = 0, gy = 0;
    if (on_fin && mapok && mzo != 1.f && fabsf(ca_z - mzo) < .01f) {
        gx = phase(-(msx + mox) * mzo, P);
        gy = phase(-(msy + moy) * mzo, P);
    }
    if (on_fin && ord < 0 && op_f2 == 1) P = 1 / k;
    pglUseProgram(on_pr);
    pglUniform4f(on_u[4], gx * k, gy * k, P * k, !on_fin);
    glDisable(GL_BLEND);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, vw, vh, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    for (int i = 0; i < n; i++) {
        Onde *v = &on_[i];
        if (v->ord != ord) continue;
        float mx = v->x0 + (v->x - v->x0) * a, my = v->y0 + (v->y - v->y0) * a, u = v->u0 + (v->u - v->u0) * a;
        float X = (ca_x + on_ex) * k + mx * z, Y = (ca_y + on_ey) * k + my * z, g = z * v->s;
        int x0 = (int)(X - ON_W * g - P * k), y0 = (int)(Y - ON_H * g - P * k), x1 = (int)(X + ON_W * g + P * k) + 1,
            y1 = (int)(Y + ON_H * g + P * k) + 1;
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 > vw) x1 = vw;
        if (y1 > vh) y1 = vh;
        if (x1 <= x0 || y1 <= y0 || u <= -1 || u >= 11) continue;
        if (v->masque) {
            pglActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, on_tm);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 2 * v->mw, 2 * v->mh, 0, GL_RED, GL_UNSIGNED_BYTE, v->mk);
            filtre(0);
        }
        pglActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, on_ti);
        pglActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, on_tf);
        if (on_tw != vw || on_th != vh) {
            on_tw = vw;
            on_th = vh;
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, vw, vh, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
            filtre(0);
        }
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, x0, vh - y1, x1 - x0, y1 - y0);
        pglUniform4f(on_u[0], X, Y, g, u);
        pglUniform4f(on_u[1], x0, vh - y1, x1 - x0, y1 - y0);
        pglUniform4f(on_u[2], vh, v->mw, v->mh, 0);
        pglUniform4f(on_u[3], v->x - mx, v->y - my, v->masque, v->s); /* the mask stays on the scenery */
        glBegin(GL_TRIANGLE_STRIP);
        glVertex2f(x0, y0);
        glVertex2f(x1, y0);
        glVertex2f(x0, y1);
        glVertex2f(x1, y1);
        glEnd();
    }
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    pglUseProgram(0);
}

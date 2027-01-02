/* Commandos 2 Enhanced - https://github.com/Ataraxsys/Commandos-2-Enhanced - MIT licence, see LICENSE */
#include <emmintrin.h>
/* Commandos 2: characters redrawn in high resolution (OpenGL) on top of the game's 2D picture. */
#include <windows.h>
#include <mmsystem.h>
#include <ddraw.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <stdio.h>
#include <math.h>
#ifndef TEST
#define TEST 0 /* 1: a file named PHOTO asks for a screenshot (automatic tests) */
#endif
#ifndef MAXMOD
#define MAXMOD 6000
#endif
typedef unsigned char u8;
typedef unsigned short u16;
typedef DWORD u32;
static FILE *lg;
static void L(const char *f, ...)
{
    if (!lg) return;
    va_list a;
    va_start(a, f);
    vfprintf(lg, f, a);
    va_end(a);
    fflush(lg);
}
static int W = 640, H = 480;
static HWND hw;
static int DW, DH, vx, vy, vw, vh, aw, ah; /* aw,ah: area used on screen; vw,vh: render size */
/* settings of the Graphics options page, kept in <DLL name>.ini */
static int op_natif, op_res = 3, op_rendu = 9900, op_ui = 150, op_cu = 150, op_ft = 2, op_f3 = 2, op_f2 = 2,
                     on_fin; /* filters: model textures, 3D upscaling, 2D */
static const int res_l[7] = {640, 800, 1024, 1280, 1920, 2560, 3840}, res_h[7] = {480, 600, 768, 720, 1080, 1440, 2160};
#define NUI 22
#define UI_MAX 9900 /* 3D rendering, interface and cursor sizes, in percent */

static int ci;
static float ui_max(int w, int h)
{
    float a = w / 640.f, b = h / 480.f;
    return a < b ? a : b;
}
/* these sliders have NUI steps in every resolution, from 1 to the maximum m: evenly spaced for the interface and the cursor (q = 2), each a
 * constant factor above the previous one for the 3D rendering (q = 4), where low values matter most. Multiples of 1/q are kept exact */
static int ui_nb(float m) { return m > 1.01f ? NUI : 2; }
static float ui_brut(float m, int i, int q)
{
    float a = (float)i / (ui_nb(m) - 1);
    return q == 4 ? powf(m, a) : 1 + (m - 1) * a;
}
static float ui_cran(float m, int i, int q)
{
    if (i >= ui_nb(m) - 1) return m;
    if (!i) return 1;
    float f = ui_brut(m, i, q), e = floorf(f * q + .5f) / q;
    /* the step nearest to the round value takes it */
    return e > 1 && e < m - .01f && e - ui_brut(m, i - 1, q) > f - e + .0001f && ui_brut(m, i + 1, q) - e > e - f - .0001f ? e : f;
}
static int ui_ind(float m, int p, int q) /* step nearest to a size in percent */
{
    int b = ui_nb(m) - 1;
    if (p <= 100) return 0;
    if (p >= m * 100 - .5f) return b;
    for (int i = b - 1; i >= 0; i--)
        if (fabsf(ui_cran(m, i, q) * 100 - p) < fabsf(ui_cran(m, b, q) * 100 - p)) b = i;
    return b;
}
static int actif = 1;
static DWORD tid;
static u16 *front;
static int fw, fh;
static void *lastsrc;
static u32 st_mesh, st_perso, st_jeu;
static int npoly_;
static int ok(const void *p, u32 n) { return (u32)p > 0x10000 && !IsBadReadPtr(p, n); }
static void vp(void *s, void *n)
{
    DWORD o;
    VirtualProtect(s, 4, 0x40, &o);
    *(void **)s = n;
    VirtualProtect(s, 4, o, &o);
}
/* ================= OpenGL ================= */
typedef void(APIENTRY *PSUB)(void);
#define GLF(X)                                                                                                                             \
    X(PFNGLUNIFORM3FPROC, glUniform3f)                                                                                                     \
    X(PFNGLUNIFORMMATRIX3FVPROC, glUniformMatrix3fv)                                                                                       \
    X(PFNGLBLENDFUNCSEPARATEPROC, glBlendFuncSeparate)                                                                                     \
    X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D)                                                                               \
    X(PFNGLUNIFORM1FPROC, glUniform1f)                                                                                                     \
    X(PFNGLCREATESHADERPROC, glCreateShader)                                                                                               \
    X(PFNGLSHADERSOURCEPROC, glShaderSource)                                                                                               \
    X(PFNGLCOMPILESHADERPROC, glCompileShader)                                                                                             \
    X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog)                                                                                       \
    X(PFNGLCREATEPROGRAMPROC, glCreateProgram)                                                                                             \
    X(PFNGLATTACHSHADERPROC, glAttachShader)                                                                                               \
    X(PFNGLLINKPROGRAMPROC, glLinkProgram)                                                                                                 \
    X(PFNGLGETPROGRAMIVPROC, glGetProgramiv)                                                                                               \
    X(PFNGLUSEPROGRAMPROC, glUseProgram)                                                                                                   \
    X(PFNGLBINDATTRIBLOCATIONPROC, glBindAttribLocation)                                                                                   \
    X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation)                                                                                   \
    X(PFNGLUNIFORM1IPROC, glUniform1i)                                                                                                     \
    X(PFNGLUNIFORM4FPROC, glUniform4f) X(PFNGLUNIFORM2FPROC, glUniform2f) X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer)           \
        X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) X(PFNGLDISABLEVERTEXATTRIBARRAYPROC, glDisableVertexAttribArray)    \
            X(PFNGLGENBUFFERSPROC, glGenBuffers) X(PFNGLBINDBUFFERPROC, glBindBuffer) X(PFNGLMAPBUFFERRANGEPROC, glMapBufferRange)         \
                X(PFNGLBUFFERSTORAGEPROC, glBufferStorage) X(PFNGLTEXBUFFERPROC, glTexBuffer) X(PFNGLUNIFORM3IPROC, glUniform3i)           \
                    X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers) X(PFNGLBUFFERDATAPROC, glBufferData) X(PFNGLBUFFERSUBDATAPROC, glBufferSubData) X(PFNGLTEXIMAGE3DPROC, glTexImage3D) X(PFNGLTEXSUBIMAGE3DPROC, glTexSubImage3D)                                        \
                        X(PFNGLACTIVETEXTUREPROC, glActiveTexture) X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers)                          \
                            X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) X(PFNGLGENRENDERBUFFERSPROC, glGenRenderbuffers)                \
                                X(PFNGLBINDRENDERBUFFERPROC, glBindRenderbuffer)                                                           \
                                    X(PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC, glRenderbufferStorageMultisample)                           \
                                        X(PFNGLFRAMEBUFFERRENDERBUFFERPROC, glFramebufferRenderbuffer)                                     \
                                            X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus)                                   \
                                                X(PFNGLBLITFRAMEBUFFERPROC, glBlitFramebuffer)
#define X(t, n) static t p##n;
GLF(X)
#undef X
static HGLRC rc;
static void *(APIENTRY *pFence)(GLenum, GLbitfield);
static GLenum(APIENTRY *pAttend)(void *, GLbitfield, unsigned long long);
static void(APIENTRY *pOteFence)(void *);
static HDC dc;
static HWND rcw;
static GLuint prog, pbg, vbo, tbg, tocc, fbo, fb1;
static GLint uT, uM, uO, uS, uMode, uB, uK, uR;
#define IMG (3840 * 2160) /* largest game picture */
#define AT 4096           /* model masks: width, then height; at least three full-screen models in 4K */
#define AH 8192
#define NAV 25000000
static u8 *occ;
/* filtering: 0 none, 1 linear, 2 sharp bilinear, 3 FSR 1 (EASU + RCAS, after AMD's reference, MIT licence), 4 EASU only (the picture will
 * be enlarged again). TX(s,i,z) reads a source pixel; p = position in source pixels; dx,dy = step of one screen pixel */
#define MSC 4
#define TXB "vec4 TX(sampler2D s,ivec2 i,ivec2 z){return texelFetch(s,clamp(i,ivec2(0),z-1),0);}\n"
#define TXR "vec4 TX(sampler2D s,ivec2 i,ivec2 z){return textureLod(s,(vec2(i)+.5)/vec2(z),0.);}\n"
#define TXP "vec4 TX(sampler2D s,ivec2 i,ivec2 z){vec4 t=texelFetch(s,clamp(i,ivec2(0),z-1),0);return vec4(t.rgb*t.a,t.a);}\n"
#define LIB                                                                                                                                \
    "uniform int fl;\n"                                                                                                                    \
    "vec4 bil(sampler2D s,vec2 p,ivec2 z,vec2 k){p-=.5;ivec2 i=ivec2(floor(p));vec2 f=clamp((p-floor(p)-.5)*k+.5,0.,1.);return "           \
    "mix(mix(TX(s,i,z),TX(s,i+ivec2(1,0),z),f.x),mix(TX(s,i+ivec2(0,1),z),TX(s,i+ivec2(1,1),z),f.x),f.y);}\n"                              \
    "float lu(vec4 c){return c.r*.5+c.g+c.b*.5;}\n"                                                                                        \
    "void es(inout vec2 d,inout float l,float w,float a,float b,float c,float e,float f){float x=max(abs(e-c),abs(c-b));float "            \
    "dx=e-b;d.x+=dx*w;x=clamp(abs(dx)/max(x,1e-5),0.,1.);l+=x*x*w;float y=max(abs(f-c),abs(c-a));float "                                   \
    "dy=f-a;d.y+=dy*w;y=clamp(abs(dy)/max(y,1e-5),0.,1.);l+=y*y*w;}\n"                                                                     \
    "void et(inout vec4 C,inout float W,vec2 o,vec2 d,vec2 l,float lob,float clp,vec4 c){vec2 "                                            \
    "v=vec2(dot(o,d),dot(o,vec2(-d.y,d.x)))*l;float q=min(dot(v,v),clp);float b=.4*q-1.,a=lob*q-1.;b*=b;a*=a;float "                       \
    "w=(1.5625*b-.5625)*a;C+=c*w;W+=w;}\n"                                                                                                 \
    "vec4 easu(sampler2D s,vec2 p,ivec2 z){p-=.5;ivec2 i=ivec2(floor(p));vec2 q=p-floor(p);\n"                                             \
    " vec4 "                                                                                                                               \
    "b=TX(s,i+ivec2(0,-1),z),c=TX(s,i+ivec2(1,-1),z),e=TX(s,i+ivec2(-1,0),z),f=TX(s,i,z),g=TX(s,i+ivec2(1,0),z),h=TX(s,i+ivec2(2,0),z),I=" \
    "TX(s,i+ivec2(-1,1),z),j=TX(s,i+ivec2(0,1),z),k=TX(s,i+ivec2(1,1),z),l=TX(s,i+ivec2(2,1),z),n=TX(s,i+ivec2(0,2),z),o=TX(s,i+ivec2(1,"  \
    "2),z);\n"                                                                                                                             \
    " vec2 d=vec2(0);float "                                                                                                               \
    "L=0.;es(d,L,(1.-q.x)*(1.-q.y),lu(b),lu(e),lu(f),lu(g),lu(j));es(d,L,q.x*(1.-q.y),lu(c),lu(f),lu(g),lu(h),lu(k));es(d,L,(1.-q.x)*q.y," \
    "lu(f),lu(I),lu(j),lu(k),lu(n));es(d,L,q.x*q.y,lu(g),lu(j),lu(k),lu(l),lu(o));\n"                                                      \
    " float R=dot(d,d);if(R<1./32768.)d=vec2(1,0);else d/=sqrt(R);L*=.5;L*=L;float st=1./max(abs(d.x),abs(d.y));vec2 "                     \
    "m=vec2(1.+(st-1.)*L,1.-.5*L);float lob=.5-.29*L,clp=1./lob;\n"                                                                        \
    " vec4 C=vec4(0);float "                                                                                                               \
    "W=0.;et(C,W,vec2(0,-1)-q,d,m,lob,clp,b);et(C,W,vec2(1,-1)-q,d,m,lob,clp,c);et(C,W,vec2(-1,1)-q,d,m,lob,clp,I);et(C,W,vec2(0,1)-q,d,"  \
    "m,lob,clp,j);et(C,W,-q,d,m,lob,clp,f);et(C,W,vec2(-1,0)-q,d,m,lob,clp,e);et(C,W,vec2(1,1)-q,d,m,lob,clp,k);et(C,W,vec2(2,1)-q,d,m,"   \
    "lob,clp,l);et(C,W,vec2(2,0)-q,d,m,lob,clp,h);et(C,W,vec2(1,0)-q,d,m,lob,clp,g);et(C,W,vec2(1,2)-q,d,m,lob,clp,o);et(C,W,vec2(0,2)-q," \
    "d,m,lob,clp,n);\n"                                                                                                                    \
    " return clamp(C/W,min(min(f,g),min(j,k)),max(max(f,g),max(j,k)));}\n"                                                                 \
    "vec4 F(sampler2D s,vec2 p,ivec2 z,vec2 dx,vec2 dy){vec2 k=1./max(abs(dx)+abs(dy),vec2(1e-4));if(fl==0)return "                        \
    "TX(s,ivec2(floor(p)),z);if(fl==1||min(k.x,k.y)<=1.01)return bil(s,p,z,vec2(1));if(fl==2)return bil(s,p,z,k);\n"                       \
    " vec4 e=easu(s,p,z);if(fl==4)return e;vec3 b=easu(s,p-dy,z).rgb,d=easu(s,p-dx,z).rgb,f=easu(s,p+dx,z).rgb,h=easu(s,p+dy,z).rgb;vec3 " \
    "mn=min(min(b,d),min(f,h)),mx=max(max(b,d),max(f,h));\n"                                                                               \
    " vec3 a=min(mn,e.rgb)/max(4.*mx,vec3(1e-4)),g=(1.-max(mx,e.rgb))/min(4.*mn-4.,vec3(-1e-4));vec3 l=max(-a,g);float "                   \
    "w=max(-.1875,min(max(l.r,max(l.g,l.b)),0.))*.87;e.rgb=clamp((w*(b+d+f+h)+e.rgb)/(4.*w+1.),0.,1.);return e;}\n"
static const char *VS = "#version 130\nin vec3 p;in vec2 t;uniform vec4 T;uniform vec4 S;uniform vec4 G;uniform mat3 N;uniform vec3 "
                        "Ci;uniform vec3 Co;out vec2 uv;out vec2 sp;out vec2 ec;\nvoid main(){vec3 P=Co+N*(p-Ci);vec2 "
                        "e=T.xy+(P.xy-.5)*T.z;ec=e;sp=P.xy-.5+S.zw;uv=t;gl_Position=vec4((e.x-G.x)/G.z*2.-1.,1.-(e.y-G.y)/G.w*2.,(T.w-P.z/"
                        "65536.*.5)/256.*-2.+1.,1.);}";
static const char *FS = "#version 130\nin vec2 uv;in vec2 sp;in vec2 ec;uniform sampler2D tx;uniform sampler2D oc;uniform vec4 M;uniform "
                        "vec4 O;uniform vec4 B;uniform vec3 K;uniform vec2 R;uniform int mode;uniform int bord;out vec4 c;\n" TXR LIB
                        "void main(){ vec2 zt=vec2(textureSize(tx,0)),dx=dFdx(uv)*zt,dy=dFdy(uv)*zt;float al=1.; if(M.z>0.){ivec2 "
                        "q=ivec2(clamp(floor(sp),vec2(0),M.zw-1.)+M.xy); float k=texelFetch(oc,q,0).r; if(k>.75)discard; "
                        "if(k>.25)al=.5;}\n ivec2 r=ivec2(clamp(floor(ec)-B.xy,vec2(0),O.zw-1.)+O.xy); vec2 rr=floor(ec)-B.xy; bool "
                        "de=bord==1&&(rr.x<0.||rr.y<0.||rr.x>=O.z||rr.y>=O.w); if(!de&&texelFetch(oc,r,0).r>.5)discard;\n if(mode==4){vec4 "
                        "t=texture(tx,uv);if(t.a<.5)discard;c=vec4(t.rgb,1);}else if(mode==3){float "
                        "d=R.y-R.x+sp.y;if(d<0.)discard;c=vec4(max(K-d/31.,vec3(0)),1);}else if(mode==2)c=vec4(K,1);else "
                        "if(mode==1)c=vec4(0,0,0,.52);else c=vec4(fl<2?texture(tx,uv).rgb:F(tx,uv*zt,ivec2(zt),dx,dy).rgb,al);}";
static const char *VB = "#version 130\nin vec3 p;in vec2 t;out vec2 uv;void main(){uv=t;gl_Position=vec4(p.xy,1.,1.);}";
static const char *FB = "#version 130\nin vec2 uv;uniform sampler2D tx;out vec4 c;\n" TXB LIB
                        "void main(){vec2 z=vec2(textureSize(tx,0)),p=uv*z;c=vec4(F(tx,p,ivec2(z),dFdx(p),dFdy(p)).rgb,1);}";
static const char *FM =
    "#version 130\nin vec2 uv;uniform sampler2D tx;uniform sampler2D oc;uniform sampler2D mp;uniform vec4 S;uniform vec4 O;out vec4 "
    "c;\n" TXB LIB "void main(){vec2 e=uv*S.xy,dx=dFdx(e),dy=dFdy(e);ivec2 i=ivec2(clamp(floor(e),vec2(0),S.xy-1.));vec3 "
    "g=texelFetch(tx,i,0).rgb;if(any(notEqual(g,texelFetch(oc,i,0).rgb))||(fl>0&&O.z==1.)){c=vec4(F(tx,e,ivec2(S.xy),dx,dy)."
    "rgb,1);return;}\n"
    "vec2 q=O.xy+e/O.z;c=vec4(F(mp,q,ivec2(S.zw),dx/O.z,dy/O.z).rgb,1);}";
/* underwater ripple: each line of the room is shifted the way 0x433070 does it */
static const char *FO = "#version 130\nin vec2 uv;uniform sampler2D tx;uniform sampler2D oc;uniform vec4 S;uniform vec4 O;uniform vec4 "
                        "B;uniform vec4 T;uniform vec2 G;out vec4 c;\n"
                        "void main(){vec2 e=uv*S.xy+G;bool de=e.x<B.x||e.y<B.y||e.x>=B.x+O.z||e.y>=B.y+O.w;if(de&&B.z<.5)discard; ivec2 "
                        "r=ivec2(floor(e)-B.xy+O.xy);if(!de&&texelFetch(oc,r,0).r>.5)discard;\n"
                        " float a=2.*(e.y-T.y)/T.z+T.w;float d=max(0.,cos(a*.025)*.75+sin(a*.032)*2.25+6.);ivec2 "
                        "q=ivec2(gl_FragCoord.xy)-ivec2(int(floor(d*S.z/S.x+.5)),0);if(B.z>.5){vec4 "
                        "w=texelFetch(tx,max(q,ivec2(0)),0);if(de&&w.a<.5)discard;c=vec4(w.a<.5?vec3(0):w.rgb,1);}else "
                        "if(float(q.x)<(T.x-G.x)*S.z/S.x)c=vec4(0,0,0,1);else c=vec4(texelFetch(tx,max(q,ivec2(0)),0).rgb,1);}";
/* water: the game's mesh in 4K, same unfiltered textures, same 565 blending with the ground as 0x97A080 / 0x97A470 */
static const char *VW = "#version 130\nin vec3 p;in vec2 t;uniform vec4 T;uniform vec4 S;out vec2 uv;out vec2 mp;out vec2 ec;void "
                        "main(){mp=p.xy;uv=t;ec=T.xy+p.xy*T.z;gl_Position=vec4(ec.x/S.x*2.-1.,1.-ec.y/S.y*2.,0.,1.);}";
static const char *FW =
    "#version 130\nin vec2 uv;in vec2 mp;in vec2 ec;uniform sampler2D tx;uniform sampler2D oc;uniform sampler2D sol;uniform sampler2D "
    "ms;uniform sampler2D fr;uniform vec4 S;uniform vec4 T;uniform vec4 O;uniform vec3 P;out vec4 c;\n" TXR LIB
    "void main(){ivec2 i=ivec2(clamp(floor(ec),vec2(0),S.xy-1.));if(any(notEqual(texelFetch(fr,i,0).rgb,texelFetch(oc,i,0).rgb)))discard;\n"
    " ivec2 z=textureSize(ms,0);ivec2 "
    "q=ivec2(floor(T.z<.999?(floor(ec)+1.-T.xy)/T.z-.001:mp));if(q.x<0||q.y<0||q.x>=z.x||q.y>=z.y)discard;int "
    "k=int(texelFetch(ms,q,0).r*255.+.5);if(k==0)discard;\n"
    " vec2 u=uv-.5*(dFdx(uv)/dFdx(mp.x)+dFdy(uv)/dFdy(mp.y));if(P.z>0.){vec2 "
    "d=P.xy+(floor((ec-P.xy)/P.z)+.5)*P.z-ec;u+=dFdx(uv)/dFdx(ec.x)*d.x+dFdy(uv)/dFdy(ec.y)*d.y;}vec2 zt=vec2(textureSize(tx,0));vec3 "
    "w=fl<2?texture(tx,u).rgb:F(tx,u*zt,ivec2(zt),dFdx(uv)*zt,dFdy(uv)*zt).rgb;if(k==1){c=vec4(w,1);return;}\n"
    " vec3 n=vec3(31.,63.,31.);vec3 "
    "g=texelFetch(sol,ivec2(floor(O.xy+ec/O.z)),0).rgb;c=vec4((floor(floor(w*n+.5)*.5)+floor(floor(g*n+.5)*.5))/n,1);}";
static GLuint pui, tui, ptet, ttet;
static GLint iuS;
static GLuint peau, tmasq;
static GLint aT, aS, aO;
#define MEAU 60000
static struct V_ *eauv_;
static int neauv, neaul, eauok;
static struct {
    u32 T, Q;
    int first, n;
} eaul[8];
static float eaux, eauy, eaus;
static u32 eaum[6];
static GLuint ponde, tonde, fonde, pl_pr;
static GLint pl_uS;
static GLint uN, uCi, uCo, uBo;
static GLint wS, wO, wB, wT, wG, uG, aP, cS, cD, cV, cZ, cM, cO, cB;
static float c_p, c_x, c_y;
static int c_w, c_h;
static GLuint c_f, c_f1;
static GLuint pmap, tvue, tmap;
static GLint uMS, uMO;
static GLuint mkprog(const char *v, const char *f)
{
    GLuint P = pglCreateProgram();
    for (int i = 0; i < 2; i++) {
        GLuint s = pglCreateShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
        const char *q = i ? f : v;
        pglShaderSource(s, 1, &q, 0);
        pglCompileShader(s);
        char b[800] = "";
        GLsizei n = 0;
        pglGetShaderInfoLog(s, 800, &n, b);
        if (n) L("shader %d: %s\n", i, b);
        pglAttachShader(P, s);
    }
    pglBindAttribLocation(P, 0, "p");
    pglBindAttribLocation(P, 1, "t");
    static const char *at[6] = {"a0", "a1", "a2", "a3", "a4", "a5"};
    for (int i = 0; i < 6; i++) pglBindAttribLocation(P, 2 + i, at[i]);
    pglLinkProgram(P);
    GLint k;
    pglGetProgramiv(P, GL_LINK_STATUS, &k);
    if (!k) L("shader link failed\n");
    return P;
}
/* textures: key (material, palette) + content check */
typedef struct {
    u32 m, pal, sum;
    GLuint id;
    int w, h;
} Tx;
static Tx tx[4096];
static int ntx;
static u32 tmp32[256 * 256];
/* the same textures as layers of a single one: all characters can then be drawn together. Found by the number of the ordinary texture */
#define NNT 256
#define TCO 0x8C1A
static struct {
    u16 c, w, h; /* layer + 1 */
} nt_[65536];
static GLuint nt_t;
static int nt_n;
static void nt_oubli(int gl)
{
    memset(nt_, 0, sizeof nt_);
    nt_n = 0;
    if (gl) nt_t = 0;
}
static void nt_pose(GLuint id, int w, int h, void *px)
{
    if (id >= 65536 || !pglTexImage3D || !pglTexSubImage3D || (!nt_[id].c && nt_n >= NNT)) return;
    if (!nt_t) {
        glGenTextures(1, &nt_t);
        glBindTexture(TCO, nt_t);
        pglTexImage3D(TCO, 0, GL_RGBA8, 256, 256, NNT, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
        glTexParameteri(TCO, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(TCO, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
    if (!nt_[id].c) nt_[id].c = ++nt_n;
    nt_[id].w = w;
    nt_[id].h = h;
    glBindTexture(TCO, nt_t);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    pglTexSubImage3D(TCO, 0, 0, 0, nt_[id].c - 1, w, h, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
}
static Tx *texture(u32 *m, u32 pal)
{
    if (!ok(m, 0x4c)) return 0;
    int w = m[12], h = m[13];
    if (w < 1 || h < 1 || w > 256 || h > 256) return 0;
    u8 *T = (u8 *)m[10];
    u32 *p = (u32 *)m[11];
    if (!ok(p, 24)) return 0;
    u16 *Q = (u16 *)(p[3] + p[0] * pal * 2);
    u32 np = p[0] > 256 ? 256 : p[0];
    if (!ok(T, (h - 1) * 256 + w) || !np || !ok(Q, np * 2)) return 0;
    u32 s = w * 31 + h;
    for (u32 i = 0; i < np; i++) s = s * 33 + Q[i];
    for (int y = 0; y < h; y += 3)
        for (int x = (y & 7); x < w; x += 7) s = s * 33 + T[y * 256 + x];
    Tx *e = 0;
    for (int i = 0; i < ntx; i++)
        if (tx[i].m == (u32)m && tx[i].pal == pal) {
            e = &tx[i];
            break;
        }
    if (e && e->sum == s) return e;
    if (!e) {
        if (ntx == 4096) {
            for (int i = 0; i < ntx; i++) glDeleteTextures(1, &tx[i].id);
            ntx = 0;
            nt_oubli(0);
            L("textures cleared\n");
        }
        e = &tx[ntx++];
        e->m = (u32)m;
        e->pal = pal;
        glGenTextures(1, &e->id);
    }
    e->sum = s;
    e->w = w;
    e->h = h;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            u32 c = Q[T[y * 256 + x] % np];
            u32 r = (c >> 11) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c & 31) * 255 / 31;
            tmp32[y * w + x] = 0xff000000 | b << 16 | g << 8 | r;
        }
    pglActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, e->id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, tmp32);
    nt_pose(e->id, w, h, tmp32);
    {
        int f = op_ft == 1 ? GL_LINEAR : GL_NEAREST;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, f);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f);
    }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return e;
}
/* ================= cached models, one per character sprite ================= */
typedef struct V_ {
    float x, y, z, u, v;
} V;
typedef struct {
    GLuint tex;
    int first, n, dec;
} Lot; /* dec: 0 character, 1 scenery with depth, 2 background scenery */
typedef struct Mod {
    struct Mod *next;
    u32 spr, w, h, ox, oy, data, vu;
    u8 *cp, *jb;
    int nc;
    V *v;
    int nv;
    Lot *l;
    int nl, piece;
    float R[9], ox_, oy_, cz, kz, ray, dox, doy;
    int cal;      /* sx, sy known */
    float sx, sy; /* the mesh is already shifted by what rounding took away when it was captured */
    u32 pid;
} Mod;
static float pi_x, pi_y, pi_R[9];
static Mod *pi_m;
static Mod *tab[4096];
static int nmod;
static Mod *morts, *cm_[];
static int neuf, cm_n, jo_n;
static int mapok;
static int nvu, navt, ax, ay, ah;
static void enterre(void)
{
    while (morts) {
        Mod *m = morts;
        morts = m->next;
        free(m->v);
        free(m->cp);
        free(m->l);
        free(m);
    }
}
/* inset: small camera the game draws over the view (character hit off screen), with its own ground and water. Shown as is, without touching
 * the main view */
static int vig[8][4], nvig;
static int ui_cur;
static void vignette(u32 ecx)
{
    if (ui_cur == 7) return; /* already in its layer */
    int *c = (int *)ecx;
    if (!ok(c, 20) || c[3] <= 0 || c[4] <= 0) return;
    int q[4] = {c[1], c[2], c[1] + c[3], c[2] + c[4]};
    if (q[0] < 0) q[0] = 0;
    if (q[1] < 0) q[1] = 0;
    if (q[2] > W) q[2] = W;
    if (q[3] > H) q[3] = H;
    if (q[2] <= q[0] || q[3] <= q[1]) return;
    for (int i = 0; i < nvig; i++)
        if (!memcmp(vig[i], q, 16)) return;
    if (nvig < 8) memcpy(vig[nvig++], q, 16);
    static int n;
    if (n++ < 6) L("inset %d,%d %dx%d\n", c[1], c[2], c[3], c[4]);
}
/* eauok reset: otherwise a view without water keeps the one of the previous frame */
static float ca_x, ca_y, ca_z;
static u32 ca_g;
static int ca_ok, ca_id; /* camera of the current frame */
static int lo_n; /* scopes of enemy snipers in this frame */
static void nouvelle(void)
{
    if (neuf) {
        neuf = lo_n = 0;
        ca_ok = 0;
        pi_m = 0;
        ca_id++;
        mapok = 0;
        eauok = 0;
        nvig = 0;
        nvu = navt = 0;
        ax = ay = ah = 0;
        for (int i = 0; i < cm_n; i++) cm_[i]->jb = 0;
        cm_n = jo_n = 0;
        enterre();
    }
}
static V cv[60000];
static int ncv;
static Lot cl[4000];
static int ncl;
static int prof;
static int rate;
static int seul; /* seul: face drawn outside a scene (portrait) */
static void lot(GLuint t)
{
    if (ncl && cl[ncl - 1].tex == t) return;
    if (ncl < 4000) {
        cl[ncl].tex = t;
        cl[ncl].first = ncv;
        cl[ncl].n = 0;
        cl[ncl].dec = 0;
        ncl++;
    }
}
static void __cdecl mesh(u32 *a, u32 ecx)
{
    if (!rc || GetCurrentThreadId() != tid) return;
    if (!prof) {
        if (a[0] != 0x6c3758 && a[0] != 0x6cf69a) return;
        ncv = ncl = 0;
        rate = 0;
        seul = 1;
    }
    u32 *me = (u32 *)ecx;
    if (!ok(me, 16) || !ok((void *)me[1], 0x40)) {
        rate = 1;
        return;
    }
    u32 *g = (u32 *)me[1];
    st_mesh++;
    for (int pass = 0; pass < 2; pass++) {
        int lod = (int)a[pass ? 6 : 7];
        if (lod < 0) continue;
        u32 *vs = (u32 *)a[pass ? 3 : 4];
        u32 cnt = ((u32 *)g[5])[lod];
        u32 *po = (u32 *)((u32 *)g[8])[lod];
        u32 *re = pass ? *(u32 **)(a[2] + 0x98) : 0;
        u8 *VV = (u8 *)vs[4];
        u32 mb = *(u32 *)(me[2] + 0x20);
        if (cnt > 20000 || !ok(po, cnt * 12)) {
            rate = 1;
            continue;
        }
        u32 lastm = 0;
        Tx *t = 0;
        if (!pass) lot(0);
        for (u32 i = 0; i < cnt; i++) {
            u32 *q = po + 3 * i;
            u32 k = ((u8 *)(q + 2))[0];
            if (k < 3 || k > 16) continue;
            if (pass) {
                u32 n = ((u16 *)(q + 2))[1];
                if (re) n = re[n];
                u32 m = mb + n * 0x4c;
                if (m != lastm) {
                    t = texture((u32 *)m, a[1]);
                    lastm = m;
                }
                if (!t) {
                    rate = 1;
                    continue;
                }
                lot(t->id);
            }
            V p[16];
            int cache = 0;
            short *ix = (short *)q[0];
            float *uv = (float *)q[1];
            for (u32 j = 0; j < k; j++) {
                u32 *s = (u32 *)(VV + ix[j] * 12);
                if (s[2] == 0xc7800000) {
                    cache = 1;
                    break;
                }
                p[j].x = ((float *)s)[0];
                p[j].y = ((float *)s)[1];
                p[j].z = pass ? (float)(s[2] & 0xffff) : 65535.f * 1.9f;
                p[j].u = p[j].v = 0;
                if (pass) {
                    p[j].u = uv[2 * j] / 65536.f / t->w;
                    p[j].v = uv[2 * j + 1] / 65536.f / t->h;
                }
            }
            if (cache || ncv + 3 * (int)k > 60000 || !ncl) continue;
            for (u32 j = 1; j + 1 < k; j++) {
                cv[ncv++] = p[0];
                cv[ncv++] = p[j];
                cv[ncv++] = p[j + 1];
                cl[ncl - 1].n += 3;
            }
        }
    }
}
/* ---- interiors: room drawn by 0x9275E0, polygon by polygon with 0x96FC70 ---- */
typedef struct {
    GLuint tex;
    int n, z;
    u32 dst;
    V p[16];
} Pol;
static Pol pol[12000];
static int npol, enpiece;
/* strip: textures stored in strips of 8 lines, column by column, 256 wide page */
#define TX(x, y) T[bande ? (((y) & 7) | (x) << 3 | ((y) >> 3) << 11) : (y) * 256 + (x)]
static GLuint texp(u8 *T, int w, int h, u16 *Q, int bande)
{
    if (w < 1 || h < 1 || w > 256 || h > 256 || !ok(T, ((h - 1) / 8 + 1) * 2048) || !ok(Q, 512)) return 0;
    u32 s = w * 31 + h;
    for (int i = 0; i < 256; i++) s = s * 33 + Q[i];
    for (int y = 0; y < h; y += 3)
        for (int x = (y & 7); x < w; x += 7) s = s * 33 + TX(x, y);
    Tx *e = 0;
    for (int i = 0; i < ntx; i++)
        if (tx[i].m == (u32)T && tx[i].pal == (u32)Q) {
            e = &tx[i];
            break;
        }
    if (e && e->sum == s) return e->id;
    if (!e) {
        if (ntx == 4096) {
            for (int i = 0; i < ntx; i++) glDeleteTextures(1, &tx[i].id);
            ntx = 0;
            nt_oubli(0);
            L("textures cleared\n");
        }
        e = &tx[ntx++];
        e->m = (u32)T;
        e->pal = (u32)Q;
        glGenTextures(1, &e->id);
    }
    e->sum = s;
    e->w = w;
    e->h = h;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            u32 c = Q[TX(x, y)];
            u32 r = (c >> 11) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c & 31) * 255 / 31;
            tmp32[y * w + x] = 0xff000000 | b << 16 | g << 8 | r;
        }
    pglActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, e->id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, tmp32);
    {
        int f = op_ft == 1 ? GL_LINEAR : GL_NEAREST;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, f);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f);
    }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    return e->id;
}
void __cdecl c_pol(u32 *a, u32 ecx)
{
    (void)ecx;
    if (!enpiece || npol >= 12000) return;
    int n = a[1];
    if (n < 3 || n > 16) return;
    int w = a[7], h = a[8];
    GLuint t = texp((u8 *)a[6], w, h, (u16 *)a[9], a[10] & 1);
    static int nj;
    if (nj < 6) {
        nj++;
        L("pol n %d %dx%d drapeaux %x %x %x z %x xyz %g %g %g uv %g %g\n", n, w, h, a[10], a[11], a[12], a[13], ((float *)a[2])[0],
          ((float *)a[2])[1], ((float *)a[2])[2], ((float *)a[3])[0], ((float *)a[3])[1]);
    }
    if (!t) return;
    Pol *q = &pol[npol++];
    q->tex = t;
    q->n = n;
    q->z = a[13] != 0;
    q->dst = a[4];
    float *v = (float *)a[2], *u = (float *)a[3];
    for (int i = 0; i < n; i++) {
        q->p[i].x = v[3 * i];
        q->p[i].y = v[3 * i + 1];
        q->p[i].z = v[3 * i + 2];
        q->p[i].u = u[2 * i] / 65536.f / w;
        q->p[i].v = u[2 * i + 1] / 65536.f / h;
    }
}
/* plain colour, to erase the low resolution picture under the room */
static GLuint uni(u32 c)
{
    static GLuint t;
    static u32 cc = ~0u;
    if (!t) glGenTextures(1, &t);
    if (cc != c) {
        cc = c;
        u32 p = 0xff000000 | ((c & 31) * 255 / 31) << 16 | (((c >> 5) & 63) * 255 / 63) << 8 | ((c >> 11) & 31) * 255 / 31;
        pglActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, t);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, &p);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
    return t;
}
static Mod **place_(u32 s) { return &tab[(s >> 2) * 2654435761u >> 20]; }
static void oubli(u32 s)
{
    for (Mod **p = place_(s); *p; p = &(*p)->next)
        if ((*p)->spr == s) {
            Mod *m = *p;
            *p = m->next;
            m->next = morts;
            morts = m;
            nmod--;
            return;
        }
}
static void range(u32 s)
{
    u32 *q = (u32 *)s;
    if (!ok(q, 40)) return;
    oubli(s);
    if (rate || !ncv || !q[1]) return;
    if (nmod > MAXMOD) {
        u32 t = GetTickCount();
        for (u32 d = 20000; nmod > MAXMOD / 2; d /= 2) {
            for (int i = 0; i < 4096; i++)
                for (Mod *m = tab[i], *x; m; m = x) {
                    x = m->next;
                    if (t - m->vu >= d) oubli(m->spr);
                }
            if (!d) break;
        }
        L("cleanup: %d models kept\n", nmod);
    }
    Mod *m = calloc(1, sizeof *m);
    m->vu = GetTickCount();
    m->spr = s;
    m->w = q[1];
    m->h = q[2];
    m->ox = q[4];
    m->oy = q[5];
    m->data = q[7];
    m->nv = ncv;
    m->v = malloc(ncv * sizeof(V));
    memcpy(m->v, cv, ncv * sizeof(V));
    m->nl = ncl;
    m->l = malloc(ncl * sizeof(Lot));
    memcpy(m->l, cl, ncl * sizeof(Lot));
    Mod **p = place_(s);
    m->next = *p;
    *p = m;
    nmod++;
}
static Mod *cherche(u32 s)
{
    for (Mod *m = *place_(s); m; m = m->next)
        if (m->spr == s) {
            u32 *q = (u32 *)s;
            if (m->w != q[1] || m->h != q[2] || m->ox != q[4] || m->oy != q[5]) return 0;
            m->vu = GetTickCount();
            return m;
        }
    return 0;
}
/* ================= hooks ================= */
static struct {
    u32 ret, obj, view;
} pile[32];
static int np_;
static void __cdecl objpre(u32 *a, u32 ecx)
{
    if (GetCurrentThreadId() != tid || np_ >= 32) return;
    pile[np_].ret = a[0];
    pile[np_].obj = ecx;
    pile[np_].view = a[2];
    np_++;
    extern void objret(void);
    a[0] = (u32)objret;
    if (!prof) {
        ncv = ncl = 0;
        rate = 0;
    }
    prof++;
}
u32 __cdecl objpost(void)
{
    np_--;
    prof--;
    u32 s = ((u32 *)pile[np_].obj)[0x59 + pile[np_].view];
    if (!prof && s && ncv)
        range(s + 4);
    else if (!prof && s && actif && ok((void *)s, 0x40) && ((u32 *)s)[2] && !cherche(s + 4))
        *(u8 *)(s + 0x34) = 0;
    if (!prof) ncv = ncl = 0;
    return pile[np_].ret;
}
__asm__(".globl _objret\n_objret:\n pushl $0\n pushal\n pushfl\n call _objpost\n movl %eax,36(%esp)\n popfl\n popal\n ret\n");
typedef struct {
    Mod *m;
    float x, y, s;
    int bx, by, bw, bh;
    u16 *av;
    int mx, my, mw, mh, ox_, oy_, por, on, demi;
    float ph;
    int ly;
    int cx, cy, cw, ch;
    int con, so, sy_, hc, tc;
    float kr, kg, kb;
    u32 cle;
    int ex, rep;
    float xr, yr, P[3], mdx, mdy;
    float sx, sy;
    int cou; /* parts removed by the game: to be hidden once the frame is complete */
    int me, fixe; /* margin of the mask; mask held by the scenery */
    float gx, gy; /* shift from the position in the game's frame */
} Vu;
static Vu vu[250];
static int rep_suit(Vu *v);
static int pfrais; /* portraits drawn again since the last frame */
static void retire(int por)
{
    int n = 0;
    for (int i = 0; i < nvu; i++)
        if (vu[i].por != por) vu[n++] = vu[i];
    nvu = n;
}
static u16 avt[NAV];
static u32 trlock, trunlock;
static u32 cs(u32 f, u32 self, u32 a)
{
    u32 r;
    __asm__ volatile("pushl %2\n call *%3" : "=a"(r), "+c"(self) : "g"(a), "r"(f) : "edx", "memory", "cc");
    return r;
}
static int alloue(int w, int h, int *x, int *y)
{
    if (ax + w > AT) {
        ax = 0;
        ay += ah;
        ah = 0;
    }
    if (ay + h > AH || w > AT) return 0;
    *x = ax;
    *y = ay;
    ax += w;
    if (h > ah) ah = h;
    return 1;
}
static u32 __cdecl masque_(u32 f, u32 self, int y, int x, int n, u8 *b, u32 lv)
{
    u32 r;
    __asm__ volatile("pushl %6\n pushl %5\n pushl %4\n pushl %3\n pushl %2\n call *%7"
                     : "=a"(r), "+c"(self)
                     : "m"(y), "m"(x), "m"(n), "m"(b), "m"(lv), "m"(f)
                     : "edx", "memory", "cc");
    return r;
}
static u32 masque(u32 f, u32 self, int y, int n, u8 *b, u32 lv) { return masque_(f, self, y, 0, n, b, lv); }
#define MEM 8 /* margin of the masks, in map pixels: a character moves that much at most between two frames */
/* map: visible part requested from the game at its original size, then filtered by the graphics card */
#define MW 3860
#define MH 2180
static u16 *mapsrc, *mapvue;
static int msw, msh;
static float mox, moy, mzo;
static float mni;
static u32 cible[8];
static int msx, msy;
static u32 appel(u32 f, u32 self, u32 *arg, int n)
{
    u32 r, d = n * 4;
    __asm__ volatile("pushl %%ebx\n movl %%esp,%%ebx\n subl %%edx,%%esp\n movl %%esp,%%edi\n shrl $2,%%edx\n xchgl %%ecx,%%edx\n cld\n rep "
                     "movsl\n movl %%edx,%%ecx\n call *%%eax\n movl %%ebx,%%esp\n popl %%ebx"
                     : "=a"(r), "+d"(d), "+c"(self), "+S"(arg)
                     : "a"(f)
                     : "edi", "memory", "cc");
    return r;
}
static int plein(u32 ecx)
{
    int *cl = (int *)ecx;
    if (!ok(cl, 20) || cl[1] || cl[2] || cl[3] != W || cl[4] != H) return 0;
    u32 *out = 0;
    if (cs(0x42feb0, cl[0], (u32)&out) || !out) return 0;
    u32 px = out[0], pt = out[1];
    cs(0x42fee0, cl[0], (u32)&out);
    return (void *)px == lastsrc && pt >= (u32)W * 2;
}
/* work shared over 8 cores at most: fn(strip) for strip 0..n-1 */
static void (*pa_f)(int);
static volatile LONG pa_i, pa_n;
static int pa_on;
static HANDLE pa_go[7], pa_ok[7];
static int pa_c;
static void pa_tire(void)
{
    LONG i;
    while ((i = InterlockedIncrement(&pa_i) - 1) < pa_n) pa_f(i);
}
static DWORD WINAPI pa_fil(void *k)
{
    for (;;) {
        WaitForSingleObject(pa_go[(int)k], INFINITE);
        pa_tire();
        SetEvent(pa_ok[(int)k]);
    }
    return 0;
}
static void par(void (*f)(int), int n)
{
    if (!pa_on) {
        pa_on = 1;
        SYSTEM_INFO i;
        GetSystemInfo(&i);
        pa_c = (int)i.dwNumberOfProcessors - 2;
        if (pa_c > 7) pa_c = 7;
        if (pa_c < 0) pa_c = 0;
        for (int k = 0; k < pa_c; k++) {
            pa_go[k] = CreateEventA(0, 0, 0, 0);
            pa_ok[k] = CreateEventA(0, 0, 0, 0);
            CloseHandle(CreateThread(0, 65536, pa_fil, (void *)k, 0, 0));
        }
    }
    pa_f = f;
    pa_i = 0;
    pa_n = n;
    for (int k = 0; k < pa_c; k++) SetEvent(pa_go[k]);
    pa_tire();
    if (pa_c) WaitForMultipleObjects(pa_c, pa_ok, 1, INFINITE);
}
static u8 *pc_d, *pc_s;
static int pc_pd, pc_ps, pc_l, pc_h;
static void pc_f(int b)
{
    for (int y = pc_h * b / 16; y < pc_h * (b + 1) / 16; y++) memcpy(pc_d + y * pc_pd, pc_s + y * pc_ps, pc_l);
}
/* picture upload: under Proton the 32-bit driver copies it with the ordinary memcpy, very slow towards video memory (~30 ms per 4K frame).
 * We fill a video buffer ourselves, with direct writes, on several cores */
static u8 *en_d, *en_s;
static int en_n;
__attribute__((target("sse2"), force_align_arg_pointer, noinline)) static void en_f(int b)
{
    int p = (en_n / 16 + 63) & ~63, i = p * b, f = i + p;
    if (f > en_n) f = en_n;
    if (i >= f) return;
    __m128i *d = (__m128i *)(en_d + i), *s = (__m128i *)(en_s + i);
    int n = (f - i) >> 6;
    for (; n; n--, d += 4, s += 4) {
        __m128i x = _mm_loadu_si128(s), y = _mm_loadu_si128(s + 1), z = _mm_loadu_si128(s + 2), w = _mm_loadu_si128(s + 3);
        _mm_stream_si128(d, x);
        _mm_stream_si128(d + 1, y);
        _mm_stream_si128(d + 2, z);
        _mm_stream_si128(d + 3, w);
    }
    _mm_sfence();
    int q = (f - i) & 63;
    if (q) memcpy(d, s, q);
}
/* buffers mapped permanently (ordinary memory shared with the card): otherwise the 32-bit driver copies their content each time they are
 * mapped. glFinish at the end of each frame: they are free for the next one */
static struct {
    GLuint b;
    u8 *p;
    int n;
} en_t[8];
static int en_k, en_non, en_fmt[8];
static void en_debut(void) { en_k = 0; }
static GLuint en_pr[2], en_tb[8];
static void en_oubli(void)
{
    memset(en_t, 0, sizeof en_t);
    memset(en_tb, 0, sizeof en_tb);
    memset(en_fmt, 0, sizeof en_fmt);
    en_pr[0] = 0;
    en_non = 0;
}
static u8 *en_place(int n)
{
    if (en_non || en_k >= 8 || !pglBufferStorage || !pglMapBufferRange) return 0;
    int k = en_k++;
    if (en_t[k].n < n) {
        if (en_t[k].b) {
            glFinish();
            pglDeleteBuffers(1, &en_t[k].b);
        }
        int t = (n + (1 << 20)) & ~((1 << 20) - 1);
        pglGenBuffers(1, &en_t[k].b);
        pglBindBuffer(0x88EC, en_t[k].b);
        pglBufferStorage(0x88EC, t, 0, 0x1 | 0x2 | 0x40 | 0x80 | 0x200);
        en_t[k].p = pglMapBufferRange(0x88EC, 0, t, 0x1 | 0x2 | 0x40 | 0x80);
        en_t[k].n = t;
        en_fmt[k] = 0;
        if (!en_t[k].p) {
            L("upload: persistent buffer refused %x\n", glGetError());
            pglBindBuffer(0x88EC, 0);
            en_non = 1;
            return 0;
        }
    }
    pglBindBuffer(0x88EC, en_t[k].b);
    return en_t[k].p;
}
/* Proton's 32-bit driver copies textures with the CPU (~37 ms per 4K frame), even from a buffer: so the card itself reads the buffer and
 * fills the texture, with the same values */
static GLuint en_fb;
static GLint en_u[2], en_v[2];
static int en_init(void)
{
    static const char *v =
        "#version 140\nvoid main(){ vec2 p=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.); gl_Position=vec4(p,0.,1.); }";
    static const char *f[2] = {
        "#version 140\nuniform samplerBuffer t; uniform ivec3 o; out vec4 c; void main(){ ivec2 p=ivec2(gl_FragCoord.xy)-o.xy; "
        "c=texelFetch(t,p.y*o.z+p.x); }",
        "#version 140\nuniform usamplerBuffer t; uniform ivec3 o; out vec4 c; void main(){ ivec2 p=ivec2(gl_FragCoord.xy)-o.xy; uint "
        "v=texelFetch(t,p.y*o.z+p.x).r; c=vec4(float(v>>11u)/31.,float((v>>5u)&63u)/63.,float(v&31u)/31.,1.); }"};
    for (int i = 0; i < 2; i++) {
        GLuint p = pglCreateProgram(), a = pglCreateShader(GL_VERTEX_SHADER), b = pglCreateShader(GL_FRAGMENT_SHADER);
        GLint ok_ = 0;
        pglShaderSource(a, 1, &v, 0);
        pglCompileShader(a);
        pglShaderSource(b, 1, &f[i], 0);
        pglCompileShader(b);
        pglAttachShader(p, a);
        pglAttachShader(p, b);
        pglLinkProgram(p);
        pglGetProgramiv(p, GL_LINK_STATUS, &ok_);
        if (!ok_) {
            L("upload: shader refused\n");
            return 0;
        }
        en_pr[i] = p;
        en_u[i] = pglGetUniformLocation(p, "o");
        en_v[i] = pglGetUniformLocation(p, "t");
    }
    pglGenFramebuffers(1, &en_fb);
    return 1;
}
static void envoi(int x, int y, int w, int h, GLenum fmt, GLenum ty, int oct, void *src)
{
    int n = w * h * oct;
    if (!en_pr[0] && !en_non && (!pglTexBuffer || !en_init())) en_non = 1;
    u8 *d = n >= 1 << 18 ? en_place(n) : 0;
    if (!d || (u32)d & 15) {
        if (d) pglBindBuffer(0x88EC, 0);
        glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, w, h, fmt, ty, src);
        return;
    }
    int k = en_k - 1, q = oct == 2;
    en_d = d;
    en_s = src;
    en_n = n;
    if (n > 1 << 20)
        par(en_f, 16);
    else
        for (int b = 0; b < 16; b++) en_f(b);
    pglBindBuffer(0x88EC, 0);
    GLint t, at, pr, df, rf, vp[4];
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &t);
    glGetIntegerv(0x84E0, &at);
    glGetIntegerv(0x8B8D, &pr);
    glGetIntegerv(0x8CA6, &df);
    glGetIntegerv(0x8CAA, &rf);
    glGetIntegerv(GL_VIEWPORT, vp);
    static const GLenum et[5] = {GL_BLEND, GL_SCISSOR_TEST, GL_DEPTH_TEST, GL_CULL_FACE, GL_STENCIL_TEST};
    int on = 0;
    for (int i = 0; i < 5; i++)
        if (glIsEnabled(et[i])) {
            on |= 1 << i;
            glDisable(et[i]);
        }
    pglBindFramebuffer(GL_FRAMEBUFFER, en_fb);
    pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glViewport(x, y, w, h);
    if (!en_tb[k]) glGenTextures(1, &en_tb[k]);
    glBindTexture(0x8C2A, en_tb[k]);
    int ft = oct == 2 ? 0x8234 : oct == 1 ? 0x8229 : 0x8058;
    if (en_fmt[k] != ft) {
        pglTexBuffer(0x8C2A, ft, en_t[k].b);
        en_fmt[k] = ft;
    }
    pglUseProgram(en_pr[q]);
    pglUniform3i(en_u[q], x, y, w);
    pglUniform1i(en_v[q], at - GL_TEXTURE0); /* current texture unit */
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindTexture(0x8C2A, 0);
    glBindTexture(GL_TEXTURE_2D, t);
    pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
    pglBindFramebuffer(GL_DRAW_FRAMEBUFFER, df);
    pglBindFramebuffer(GL_READ_FRAMEBUFFER, rf);
    glViewport(vp[0], vp[1], vp[2], vp[3]);
    pglUseProgram(pr);
    for (int i = 0; i < 5; i++)
        if (on >> i & 1) glEnable(et[i]);
}
static void pcopie(void *d, int pd, void *s, int ps, int l, int h)
{
    pc_d = d;
    pc_s = s;
    pc_pd = pd;
    pc_ps = ps;
    pc_l = l;
    pc_h = h;
    if (l * h > 4 << 20)
        par(pc_f, 16);
    else
        for (int b = 0; b < 16; b++) pc_f(b);
}
static void garde(u32 ecx)
{
    u32 *out = 0, t = *(u32 *)ecx;
    if (cs(0x42feb0, t, (u32)&out) || !out) {
        mapok = 0;
        return;
    }
    if (out[1] < (u32)W * 2) {
        cs(0x42fee0, t, (u32)&out);
        mapok = 0;
        return;
    }
    pcopie(mapvue, W * 2, (u8 *)out[0], out[1], W * 2, H);
    cs(0x42fee0, t, (u32)&out);
}
/* after a camera jump the game sometimes returns ground with holes at scale 1: these pixels are taken from its picture */
static int bo_x[MW], bo_a, bo_b;
static float bo_s;
static void bo_f(int t)
{
    for (int y = msh * t / 16; y < msh * (t + 1) / 16; y++) {
        int Y = (int)floorf((y + .5f - moy) * bo_s);
        if (Y < 0 || Y >= H) continue;
        u16 *l = mapsrc + y * msw, *v = mapvue + Y * W;
        for (int x = bo_a; x < bo_b; x++)
            if (!l[x]) l[x] = v[bo_x[x]];
    }
}
static void bo_v(int t)
{
    int a = msh * t / 16, b = msh * (t + 1) / 16;
    memset(mapsrc + a * msw, 0, (b - a) * msw * 2);
}
static void bouche(float sc)
{
    bo_s = sc;
    bo_a = msw;
    bo_b = 0;
    for (int x = 0; x < msw; x++) {
        int X = (int)floorf((x + .5f - mox) * sc);
        bo_x[x] = X;
        if (X >= 0 && X < W) {
            if (x < bo_a) bo_a = x;
            bo_b = x + 1;
        }
    }
    par(bo_f, 16);
}
/* the game reads map tiles (64x64) in another thread and draws missing ones in black: wait for the visible ones */
static int dalles(u32 g)
{
    if (!*(u8 *)g || !((u8 *)g)[1]) return 0;
    u32 *o = (u32 *)g;
    if (!o[0x7c / 4] || !o[0x78 / 4] || !o[0x90 / 4]) return 0;
    u16 **ici = (u16 **)o[0x7c / 4], **carte = *(u16 ***)(o[0x78 / 4] + 0x14);
    u8 *et = (u8 *)o[0x90 / 4];
    int *v = (int *)(g + 0x48), n = 0;
    for (int y = v[1]; y <= v[3]; y++)
        for (int x = v[0]; x <= v[2]; x++) {
            if (carte[y][x] == 0xffff) continue;
            u16 k = ici[y][x];
            if (k == 0xffff)
                n += 1000;
            else if ((((volatile u8 *)et)[k * 4 + 2] & 31) != 2)
                n++;
        }
    return n;
}
static void dalles_attend(u32 g)
{
    int n = dalles(g);
    if (!n) return;
    LARGE_INTEGER a, b, f;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&a);
    int r = n;
    double t = 0;
    while (r % 1000 && t < 30) {
        Sleep(r > 40 ? 1 : 0);
        r = dalles(g);
        QueryPerformanceCounter(&b);
        t = (b.QuadPart - a.QuadPart) * 1000. / f.QuadPart;
    }
}
/* the game's own zoomed ground is slow and nothing of it stays on screen, apart from what shows through half-transparent sprites: its
 * picture is enlarged here from the ground at scale 1, nearest pixel, on several cores. The ground at scale 1 is only asked again when
 * the camera moves, and from time to time */
static int sol_neuf = 1; /* ground at scale 1 changed: to be uploaded */
static struct {
    u32 g, d;
    int x, y, w, h, z;
    float o;
} sol_c;
static int sol_age, sol_lent;
static int ag_x[4096], ag_p;
static u16 *ag_o;
static void ag_f(int b)
{
    int av = -1, Y0 = H * b / 16, Y1 = H * (b + 1) / 16;
    for (int Y = Y0; Y < Y1; Y++) {
        int y = (int)floorf((Y + .5f) / mzo + moy);
        if (y < 0) y = 0;
        if (y >= msh) y = msh - 1;
        u16 *l = mapsrc + y * msw, *v = mapvue + Y * W;
        if (y == av)
            memcpy(v, v - W, W * 2);
        else
            for (int x = 0; x < W; x++) v[x] = l[ag_x[x]];
        av = y;
        memcpy(ag_o + Y * ag_p, v, W * 2);
    }
}
static int agrandit(u32 ecx)
{
    u32 *out = 0, t = *(u32 *)ecx;
    if (W > 4096 || cs(0x42feb0, t, (u32)&out) || !out) return 0;
    if (out[1] < (u32)W * 2) {
        cs(0x42fee0, t, (u32)&out);
        return 0;
    }
    ag_o = (u16 *)out[0];
    ag_p = out[1] / 2;
    for (int X = 0; X < W; X++) {
        int x = (int)floorf((X + .5f) / mzo + mox);
        ag_x[X] = x < 0 ? 0 : x >= msw ? msw - 1 : x;
    }
    par(ag_f, 16);
    cs(0x42fee0, t, (u32)&out);
    return 1;
}
u32 tr_sol;
/* ground: 0x953EA0(target,x,y,flag) */
u32 __cdecl c_sol(u32 *a, u32 g)
{
    float *o = (float *)g;
    nouvelle();
    if (GetCurrentThreadId() == tid) dalles_attend(g);
    if (mapok && !plein(a[1])) vignette(a[1]);
    if (!ca_ok && plein(a[1])) {
        ca_ok = 1;
        ca_g = g;
        ca_x = ((float *)a)[2];
        ca_y = ((float *)a)[3];
        ca_z = o[10]; /* real zoom; o[11] = map scale, which changes version on the way */
    }
    if (!mapsrc || mapok || !plein(a[1])) return 0;
    float x = ((float *)a)[2], y = ((float *)a)[3], sc = o[11];
    if (sc <= 1.f || sc > (ci ? 64 : 8)) return 0; /* zoom in only: original pixels, no filter */
    mzo = sc;
    msx = (int)floorf(-x / sc) - 3;
    msy = (int)floorf(-y / sc) - 3;
    msw = (int)ceilf(W / sc) + 7;
    msh = (int)ceilf(H / sc) + 7;
    mox = -x / sc - msx;
    moy = -y / sc - msy;
    if (msw > MW || msh > MH) return 0;
    mni = o[8];
    int trous = dalles(g), z = (int)(sc * 65536), saut = sol_c.g != g || abs(sol_c.x - msx) > 300 || abs(sol_c.y - msy) > 300;
    if (saut || trous || sol_age++ >= 8 || sol_c.z != z || sol_c.d != a[4] || sol_c.x != msx || sol_c.y != msy || sol_c.w != msw || sol_c.h != msh ||
        sol_c.o != mni) {
        static u32 faux[32];
        faux[1] = (u32)mapsrc;
        faux[2] = msw * 2;
        faux[3] = msw;
        faux[4] = msh;
        faux[15] = faux[16] = 1;
        cible[0] = (u32)faux;
        cible[1] = cible[2] = 0;
        cible[3] = msw;
        cible[4] = msh;
        par(bo_v, 16);
        u32 b[5] = {(u32)cible, 0, 0, a[4], 0};
        ((float *)b)[1] = -msx;
        ((float *)b)[2] = -msy;
        float s1 = o[8], s2 = o[9];
        o[8] = o[9] = 1;
        appel(0x953c50, g, b, 5);
        o[8] = s1;
        o[9] = s2;
        sol_c.g = g;
        sol_c.d = a[4];
        sol_c.x = msx;
        sol_c.y = msy;
        sol_c.w = msw;
        sol_c.h = msh;
        sol_c.z = z;
        sol_c.o = mni;
        sol_age = 0;
        sol_neuf = 1;
        /* after a jump: ground with holes at scale 1? Then the game's zoomed picture fills them */
        if (trous) sol_lent = 1;
        if (saut) {
            int n = 0;
            for (int i = 0; i < msw * msh; i += 13) n += !mapsrc[i];
            if (n > msw * msh / 13 / 200) sol_lent = 6;
        }
    }
    mapok = 1;
    if (!sol_lent && agrandit(a[1])) return 0x101;
    if (sol_lent) sol_lent--;
    sol_age = 99;
    u32 r = appel(tr_sol, g, a + 1, 4);
    garde(a[1]);
    if (mapok) {
        bouche(sc);
        sol_neuf = 1;
    }
    return r | 0x100;
}
__asm__(".globl _h_sol\n_h_sol:\n pushal\n leal 32(%esp),%eax\n pushl %ecx\n pushl %eax\n call _c_sol\n addl $8,%esp\n testl $0x100,%eax\n "
        "jz 1f\n popal\n movb $1,%al\n ret $0x10\n1: popal\n jmp *_tr_sol\n");
extern void h_sol(void);
/* water, drawn right after the ground */
/* bank mask: lines in pairs (type,length), type 0 nothing, 1 opaque, 2 blend; uploaded once per map */
static u8 *eaub;
static int eaubw, eaubh;
static int masqeau(u32 *q)
{
    int w = q[1], h = q[2];
    if (w < 1 || h < 1 || w > 8192 || h > 8192 || !ok((void *)q[7], h * 4)) return 0;
    u32 *l = (u32 *)q[7];
    u32 sum = 0;
    for (int y = 0; y < h; y += 97) {
        u32 *p = (u32 *)(l[y] + q[8]);
        if (!ok(p, 4)) return 0;
        sum = sum * 33 + *p + l[y];
    }
    u32 k[6] = {(u32)q, q[7], q[8], w, h, sum};
    if (tmasq && !memcmp(k, eaum, 24)) return 1;
    u8 *b = calloc(w, h);
    if (!b) return 0;
    for (int y = 0; y < h; y++) {
        u8 *p = (u8 *)(l[y] + q[8]);
        int x = 0;
        if (!ok(p, 2)) break;
        for (int g = 0; x < w && g < w; g++, p += 2) {
            int n = p[1];
            if (x + n > w) n = w - x;
            if (p[0]) memset(b + y * w + x, p[0], n);
            x += n;
        }
    }
    if (!tmasq) glGenTextures(1, &tmasq);
    pglActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, tmasq);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, b);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    pglActiveTexture(GL_TEXTURE0);
    free(eaub);
    eaub = b;
    eaubw = w;
    eaubh = h;
    memcpy(eaum, k, 24);
    L("water: mask %dx%d\n", w, h);
    return 1;
}
/* visible triangles, after the game's own drawing (it has just computed their texture coordinates) */
static int nappes(u32 *a)
{
    u32 *q = (u32 *)a[4];
    float x = ((float *)a)[1], y = ((float *)a)[2], s = ((float *)a)[3];
    if (!(s > 0 && s <= (ci ? 63 : 16)) || !q[1] || !q[9] || q[9] > 8 || !ok((void *)q[10], q[9] * 0x6c) || !masqeau(q)) return 0;
    if (!eauv_) eauv_ = malloc(MEAU * sizeof(V));
    static u32 marque[65536], gen;
    neauv = neaul = 0;
    eaux = x - (int)q[4] * s;
    eauy = y - (int)q[5] * s;
    eaus = s;
    float x0 = -eaux / s - 1, x1 = (W - eaux) / s + 1;
    int y0 = (int)floorf(-eauy / s) - 1, y1 = (int)ceilf((H - eauy) / s) + 1;
    for (u32 i = 0; i < q[9]; i++) {
        u32 *z = (u32 *)(q[10] + i * 0x6c);
        if (!z[16] || !z[17] || !z[20]) continue;
        gen++;
        int d = neauv, a0 = y0 - (int)z[22], a1 = y1 - (int)z[22];
        if (a0 < 0) a0 = 0;
        if (a1 > (int)z[21]) a1 = z[21];
        for (int l = a0; l < a1; l++) {
            u32 *g = (u32 *)(z[20] + l * 8);
            u16 *p = (u16 *)g[0];
            for (u32 k = 0; k < g[1]; k++, p += 3) {
                if ((short)p[2] < x0 || (short)p[1] > x1 || marque[p[0]] == gen) continue;
                marque[p[0]] = gen;
                float **t = (float **)(z[17] + p[0] * 0x4c);
                if (neauv + 3 > MEAU) return 0;
                double u = floor(t[0][2] / 256.) * 256., v = floor(t[0][3] / 256.) * 256.;
                for (int j = 0; j < 3; j++) {
                    V *o = &((V *)eauv_)[neauv++];
                    o->x = t[j][0];
                    o->y = t[j][1];
                    o->z = 0;
                    o->u = (t[j][2] - u) / 256.;
                    o->v = (t[j][3] - v) / 256.;
                }
            }
        }
        if (neauv > d) {
            eaul[neaul].T = z[6];
            eaul[neaul].Q = z[7];
            eaul[neaul].first = d;
            eaul[neaul].n = neauv - d;
            neaul++;
        }
    }
    return 1;
}
/* above 1080p, the game's water fill takes a third of the time: it is skipped (it returns as for a line outside the area) and done again on
 * several cores, nearest pixel. It is only a background: the visible water is drawn by the graphics card */
int eau_coupe;
u32 tr_ea1, tr_ea2;
static u16 ea_t[8][65536];
static u16 *ea_o;
static int ea_p, ea_x[4096];
__attribute__((target("sse2,fpmath=sse"), force_align_arg_pointer, noinline)) static void ea_f(int b)
{
    int ya = H * b / 16, yb = H * (b + 1) / 16;
    float is = 1 / eaus;
    for (int i = 0; i < neaul; i++) {
        u16 *T = ea_t[i];
        V *v = (V *)eauv_ + eaul[i].first;
        for (int n = eaul[i].n; n >= 3; n -= 3, v += 3) {
            float X[3], Y[3];
            for (int k = 0; k < 3; k++) {
                X[k] = eaux + v[k].x * eaus;
                Y[k] = eauy + v[k].y * eaus;
            }
            float h = Y[0], l = Y[0];
            for (int k = 1; k < 3; k++) {
                if (Y[k] < h) h = Y[k];
                if (Y[k] > l) l = Y[k];
            }
            if (l <= ya || h >= yb) continue;
            int y0 = (int)(h + .5f), y1 = (int)(l + .5f);
            if (h < ya) y0 = ya;
            if (y1 > yb) y1 = yb;
            float x1 = v[1].x - v[0].x, yy1 = v[1].y - v[0].y, x2 = v[2].x - v[0].x, yy2 = v[2].y - v[0].y, D = x1 * yy2 - x2 * yy1;
            if (D == 0) continue;
            float u1 = v[1].u - v[0].u, u2 = v[2].u - v[0].u, w1 = v[1].v - v[0].v, w2 = v[2].v - v[0].v;
            float ux = (u1 * yy2 - u2 * yy1) / D * 256, uy = (u2 * x1 - u1 * x2) / D * 256, vx_ = (w1 * yy2 - w2 * yy1) / D * 256,
                  vy_ = (w2 * x1 - w1 * x2) / D * 256;
            int du = (int)(ux * is * 65536), dv = (int)(vx_ * is * 65536);
            for (int y = y0; y < y1; y++) {
                float c = y + .5f, g = 1e9f, d = -1e9f;
                for (int k = 0; k < 3; k++) {
                    int j = k == 2 ? 0 : k + 1;
                    float a = Y[k], e = Y[j];
                    if ((a <= c) == (e <= c)) continue;
                    float x = X[k] + (X[j] - X[k]) * (c - a) / (e - a);
                    if (x < g) g = x;
                    if (x > d) d = x;
                }
                if (d <= g || d <= 0 || g >= W) continue;
                int xa = g < .5f ? 0 : (int)(g + .5f), xb = d + .5f > W ? W : (int)(d + .5f);
                if (xb <= xa) continue;
                float my = (c - eauy) * is;
                int m = (int)my;
                if (m < 0 || m >= eaubh) continue;
                u8 *M = eaub + m * eaubw;
                float mx = (xa + .5f - eaux) * is - .5f - v[0].x;
                my -= .5f + v[0].y;
                u32 U = (u32)(int)((v[0].u * 256 + ux * mx + uy * my) * 65536),
                    Z = (u32)(int)((v[0].v * 256 + vx_ * mx + vy_ * my) * 65536);
                u16 *o = ea_o + y * ea_p;
                for (int x = xa; x < xb; x++, U += du, Z += dv) {
                    int k = ea_x[x];
                    if (k < 0) continue;
                    k = M[k];
                    if (!k) continue;
                    u16 t = T[(Z >> 16 & 255) << 8 | (U >> 16 & 255)];
                    o[x] = k == 1 ? t : (t >> 1 & 0x7bef) + (o[x] >> 1 & 0x7bef);
                }
            }
        }
    }
}
static int eau_vite(u32 ecx)
{
    u32 *out = 0, t = *(u32 *)ecx;
    if (!eaub || !(eaus > 0) || W > 4096) return 0;
    for (int i = 0; i < neaul; i++) {
        u8 *T = (u8 *)eaul[i].T;
        u16 *Q = (u16 *)eaul[i].Q;
        if (!ok(T, 65536) || !ok(Q, 512)) return 0;
        int bande = 0;
        for (int y = 0; y < 256; y++)
            for (int x = 0; x < 256; x++) ea_t[i][y << 8 | x] = Q[TX(x, y)];
    }
    for (int x = 0; x < W; x++) {
        int m = (int)floorf((x + .5f - eaux) / eaus);
        ea_x[x] = m < 0 || m >= eaubw ? -1 : m;
    }
    if (cs(0x42feb0, t, (u32)&out) || !out) return 0;
    ea_o = (u16 *)out[0];
    ea_p = out[1] / 2;
    par(ea_f, 16);
    cs(0x42fee0, t, (u32)&out);
    return 1;
}
__asm__(".globl _h_ea1\n_h_ea1:\n cmpl $0,_eau_coupe\n jne 1f\n jmp *_tr_ea1\n1: ret $0x1c\n.globl _h_ea2\n_h_ea2:\n cmpl $0,_eau_coupe\n "
        "jne 1f\n jmp *_tr_ea2\n1: ret $0x1c\n");
extern void h_ea1(void), h_ea2(void);
static u32 map_(u32 *a, u32 ecx)
{
    extern u32 tr_colle, tr_plat;
    if (mapok && !plein(ecx)) {
        vignette(ecx);
        return 0;
    }
    eauok = 0;
    if ((a[7] & 0xf) == 1 && a[11] == 0x3f800000 && mapsrc && W <= MW && H <= MH && plein(ecx)) {
        if (!mapok) { /* no zoom in: the ground is already in the picture */
            u32 *out = 0, t = *(u32 *)ecx;
            if (!cs(0x42feb0, t, (u32)&out) && out) {
                pcopie(mapsrc, W * 2, (u8 *)out[0], out[1], W * 2, H);
                cs(0x42fee0, t, (u32)&out);
                mapok = 1;
                sol_neuf = 1;
                sol_c.g = 0;
                mzo = 1;
                msw = W;
                msh = H;
                mox = moy = 0;
            }
        }
        if (mapok) {
            int vite = 0;
            if (W > 1920) {
                eau_coupe = 1;
                appel(tr_colle, ecx, a + 1, 11);
                eau_coupe = 0;
                vite = nappes(a) && eau_vite(ecx);
            }
            if (!vite) appel(tr_colle, ecx, a + 1, 11);
            garde(ecx);
            if (mapok && (vite || nappes(a))) {
                eauok = 1;
                return 1;
            }
            if (mzo == 1.f)
                mapok = 0;
            else
                goto suite;
            return 1;
        }
    }
    if (!mapok) return 0;
    if ((a[7] & 0xf) != 1 || a[11] != 0x3f800000) {
        mapok = 0;
        return 0;
    }
    appel(tr_colle, ecx, a + 1, 11);
    garde(ecx);
suite:
    sol_neuf = 1;
    sol_c.g = 0;
    if (mni != 1.f) {
        u32 c[11];
        memcpy(c, a + 1, 44);
        ((float *)c)[0] = -msx;
        ((float *)c)[1] = -msy;
        ((float *)c)[2] = mni;
        appel(tr_colle, (u32)cible, c, 11);
    } else if (mzo != 1.f) {
        u32 c[10] = {(u32)-msx, (u32)-msy};
        memcpy(c + 2, a + 4, 32);
        appel(tr_plat, (u32)cible, c, 10);
    }
    return 1;
}
static float arr(float v) { return v > 0 ? floorf(v + .00001f) : floorf(v); }
/* returns 1 if the character is handled here (the game does not draw it) */
/* what the game's sprite covers, one byte per pixel: 1 half (edge), 2 full, 3 half and black, 0 nothing. Its lines are in
 * empty/half/full/half segments. Returns the number of pixels covered, -1 if it cannot be read; *deux: two half pixels side by side on two
 * lines in a row */
static int couvre(u32 s, Mod *m, u8 *b, int *deux)
{
    u32 *q = (u32 *)s, *li = (u32 *)q[8], lo = ~0u, hi = 0;
    int w = m->w, h = m->h, vus = 0, av = -2;
    *deux = 0;
    if (*q != 0xaea174 || w < 2 || h < 2 || w > 1024 || h > 1024 || !ok(li, h * 4)) return -1;
    for (int y = 0; y < h; y++) {
        if (li[y] < lo) lo = li[y];
        if (li[y] > hi) hi = li[y];
    }
    int un = hi - lo < (u32)w * h * 4 + 4096 && ok((void *)(lo + q[9]), hi - lo + 2); /* one check for all lines */
    memset(b, 0, w * h);
    for (int y = 0; y < h; y++) {
        u8 *p = (u8 *)(li[y] + q[9]), *o = b + y * w;
        int x = 0, t = 0, g = 0, sui = 0, fin = -1, pa = 0;
        if (!un && !ok(p, 2)) return -1;
        while (x < w && g++ < 4 * w) {
            int l = *p++;
            if (t && l) {
                int n = x + l > w ? w - x : l;
                if (t == 2)
                    memset(o + x, 2, n);
                else {
                    u16 *c = (u16 *)p;
                    for (int i = 0; i < n; i++)
                        if (c[i]) {
                            o[x + i] = 1;
                            sui = fin == x + i - 1 ? sui + 1 : 1;
                            fin = x + i;
                            if (sui > 1) pa = 1;
                        } else
                            o[x + i] = 3;
                }
                p += 2 * l;
                vus += l;
            }
            x += l;
            t = (t + 1) & 3;
        }
        if (pa) {
            if (av == y - 1) *deux = 1;
            av = y;
        }
    }
    return vus;
}
/* submerged parts: normal edges are 1 half pixel, submerged parts form areas. Returns 0 nothing, 1 submerged (in *r) */
static int immerge(u8 *b, Mod *m, u8 **r)
{
    static u8 d[1024 * 1024];
    int w = m->w, h = m->h, n = 0;
    memset(d, 0, w * h);
    for (int y = 0; y + 1 < h; y++)
        for (int x = 0; x + 1 < w; x++) {
            u8 *o = b + y * w + x;
            if (o[0] == 1 && o[1] == 1 && o[w] == 1 && o[w + 1] == 1) {
                n++;
                for (int j = -1; j < 3; j++)
                    for (int i = -1; i < 3; i++) {
                        int X = x + i, Y = y + j;
                        if (X >= 0 && Y >= 0 && X < w && Y < h && b[Y * w + X] == 1) d[Y * w + X] = 1;
                    }
            }
        }
    if (n < 4) return 0;
    for (int i = 0; i < w * h; i++)
        if (b[i] == 3) d[i] = 1; /* black dots: no effect on the shadow, which is drawn separately */
    *r = d;
    return 1;
}
static int ui_cur = -1;
static int ju_on, ju_hd, ju_vu; /* binoculars on the small view; fine_effects: distorted by ju_dessine after the 3D rendering; there */
static void ju_dessine(int base, int X, int Y, int LX, int LY), ju_oubli(void);
/* parts removed by the game from the sprite (soldier at a window: his legs are not there): the model covers them, the sprite is empty
 * there. Only areas containing a full 2x2 square count; an edge or thin detail that differs is not a cut. Computed once per sprite, all the
 * new ones of a frame together on several cores; m->nc = number of removed pixels, m->jb = what the sprite covers */
#define NJO (8 << 20)
static u8 jo_t[NJO];
static Mod *cm_[256];
__attribute__((target("sse2,fpmath=sse"), force_align_arg_pointer, noinline)) static void coupe_f(int k_)
{
    Mod *m = cm_[k_];
    if (!m || !m->jb) return;
    u8 *b = m->jb;
    int w = m->w, h = m->h, taille = w * h, n = 0, *pl = 0, plein = 0;
    m->jb = 0;
    m->nc = -1;
    if (w < 4 || h < 4) return;
    for (int i = 0; i < taille; i++) plein += b[i] = b[i] != 0; /* 1 in the sprite, 2 in the model */
    float ox = (int)m->ox - .5f, oy = (int)m->oy - .5f; /* character origin -> sprite corner, same as the renderer */
    for (int k = 0; k < m->nl; k++) {
        if (!m->l[k].tex) continue;
        V *v = m->v + m->l[k].first;
        for (int i = 0; i + 2 < m->l[k].n; i += 3, v += 3) {
            float ax_ = v[0].x + ox, ay_ = v[0].y + oy, bx = v[1].x - v[0].x, by = v[1].y - v[0].y, cx = v[2].x - v[0].x,
                  cy = v[2].y - v[0].y, d = bx * cy - by * cx;
            if (!(d > 1e-6f || d < -1e-6f) || !(d < 1e8f && d > -1e8f)) continue;
            float xl = 0, xh = 0, yl = 0, yh = 0;
            if (bx < xl) xl = bx;
            if (cx < xl) xl = cx;
            if (bx > xh) xh = bx;
            if (cx > xh) xh = cx;
            if (by < yl) yl = by;
            if (cy < yl) yl = cy;
            if (by > yh) yh = by;
            if (cy > yh) yh = cy;
            xl += ax_;
            xh += ax_;
            yl += ay_;
            yh += ay_;
            if (!(xh >= 0 && yh >= 0 && xl < w && yl < h)) continue;
            int y0 = yl < 0 ? 0 : (int)yl, y1 = yh > h - 1 ? h - 1 : (int)yh, x0 = xl < 0 ? 0 : (int)xl, x1 = xh > w - 1 ? w - 1 : (int)xh;
            d = 1 / d;
            float ex = -by * d, ey = bx * d, fx = cy * d, fy = -cx * d;
            for (int y = y0; y <= y1; y++) {
                float X = x0 + .5f - ax_, Y = y + .5f - ay_, e = X * ex + Y * ey, f = X * fx + Y * fy;
                u8 *o = b + y * w;
                for (int x = x0; x <= x1; x++, e += ex, f += fx)
                    if (e >= 0 && f >= 0 && e + f <= 1) o[x] |= 2;
            }
        }
    }
    for (int y = 0; y + 1 < h; y++) {
        u8 *o = b + y * w;
        for (int x = 0; x + 1 < w; x++, o++)
            if ((o[0] & 3) == 2 && (o[1] & 3) == 2 && (o[w] & 3) == 2 && (o[w + 1] & 3) == 2) {
                if (!pl && !(pl = malloc(taille * 4))) return;
                for (int j = 0; j < 4; j++) {
                    int i = y * w + x + (j & 1) + (j >> 1) * w;
                    if (!(b[i] & 4)) {
                        b[i] |= 4;
                        pl[n++] = i;
                    }
                }
            }
    }
    u8 *cp = 0;
    /* large or detailed models always have a few such squares (19 on a lorry, 35 on a lantern bearer): not a cut, a soldier at a window lacks
     * more than a hundred pixels */
    if (n < 6 + plein / 40 || !(cp = calloc(1, taille))) {
        free(pl);
        return;
    }
    for (int k = 0; k < n; k++) {
        int x = pl[k] % w, y = pl[k] / w;
        for (int j = -1; j < 2; j++)
            for (int i = -1; i < 2; i++) {
                int X = x + i, Y = y + j;
                if (X < 0 || Y < 0 || X >= w || Y >= h) continue;
                int z = Y * w + X;
                if ((b[z] & 7) == 2) {
                    b[z] |= 4;
                    pl[n++] = z;
                }
            }
    }
    for (int k = 0; k < n; k++) {
        int x = pl[k] % w, y = pl[k] / w;
        for (int j = -2; j < 3; j++)
            for (int i = -2; i < 3; i++) {
                int X = x + i, Y = y + j;
                if (X >= 0 && Y >= 0 && X < w && Y < h && !(b[Y * w + X] & 1)) cp[Y * w + X] = 1;
            }
    }
    free(pl);
    m->cp = cp;
    m->nc = n;
}
static void coupe_tout(void)
{
    if (cm_n) par(coupe_f, cm_n);
    cm_n = jo_n = 0;
}
/* sprite of a model: what it covers, kept until coupe_tout when its removed parts are not known yet */
static u8 *couvert(u32 s, Mod *m, int *vus, int *deux)
{
    static u8 b[1024 * 1024];
    int n = m->w * m->h, garder = !m->nc && !m->jb && cm_n < 256 && m->w <= 1024 && m->h <= 1024 && jo_n + n <= NJO;
    u8 *o = garder ? jo_t + jo_n : b;
    *vus = couvre(s, m, o, deux);
    if (garder) {
        if (*vus < 0)
            m->nc = -1;
        else {
            m->jb = o;
            jo_n += n;
            cm_[cm_n++] = m;
        }
    }
    return o;
}
static u8 *coupe(u32 s, Mod *m)
{
    int vus, deux;
    if (!m->nc && !m->jb) couvert(s, m, &vus, &deux);
    if (m->jb) coupe_tout();
    return m->nc > 0 ? m->cp : 0;
}
extern u32 tr_colle;
static int onde_;
static float phase_;
/* ---- hover outline: 0x9469F0(view,source sprite,shadow,..) builds it from the original sprite, 0x4324B0 adds it to the picture (returns
 * to 0x9465D0). We remember which sprite it comes from and redraw it around the model at render size. */
static struct {
    u32 spr, src;
    int st, t, base;
} sil[256];
static int nsil;
u32 tr_sil;
u32 __cdecl c_sil(u32 *a, u32 ecx)
{
    u32 r = appel(tr_sil, ecx, a + 1, 4);
    if (!rc || GetCurrentThreadId() != tid || a[1] > 7) return r;
    u32 spr = *(u32 *)(ecx + 0x198 + a[1] * 4);
    if (!spr) return r;
    int i;
    for (i = 0; i < nsil; i++)
        if (sil[i].spr == spr) break;
    if (i == nsil) {
        if (nsil < 256)
            nsil++;
        else
            i = spr / 8 % 256;
    }
    sil[i].spr = spr;
    sil[i].st = *(int *)(ecx + 0x150);
    sil[i].t = *(int *)(ecx + 0x158);
    sil[i].base = *(u16 *)(ecx + 0x164);
    sil[i].src = a[0] == 0x98089b ? 0 : a[2]; /* 0x98089B: area polygon, left to the game */
    return r;
}
__asm__(".globl _h_sil\n_h_sil:\n pushl %ebx\n pushl %esi\n pushl %edi\n pushl %ebp\n leal 16(%esp),%eax\n pushl %ecx\n pushl %eax\n call "
        "_c_sil\n addl $8,%esp\n popl %ebp\n popl %edi\n popl %esi\n popl %ebx\n ret $0x10\n");
extern void h_sil(void);
/* colour: first full pixel of the outline sprite */
static int couleur(u32 spr)
{
    u32 *q = (u32 *)spr, *l = (u32 *)q[8];
    if (!ok(l, q[2] * 4)) return -1;
    for (u32 j = 0; j < q[2]; j++) {
        u8 *p = (u8 *)(q[9] + l[j]);
        int x = 0, t = 0;
        while (x < (int)q[1]) {
            if (!ok(p, 2)) return -1;
            int n = *p++;
            if (n && t == 2) return *(u16 *)p;
            if (n && t) p += 2 * n;
            x += n;
            t = (t + 1) & 3;
            if (!n && t == 0 && x == 0 && !p[0] && !p[1]) break;
        }
    }
    return -1;
}
static u32 contour(u32 *a, u32 ecx)
{
    u32 s = a[4];
    float x = ((float *)a)[1], y = ((float *)a)[2], sc = ((float *)a)[3];
    int i;
    if (ui_cur >= 0 || a[7] != 5) return 0;
    for (i = 0; i < nsil; i++)
        if (sil[i].spr == s) break;
    if (i == nsil || (sil[i].st & ~1)) return 0; /* style 1: sweep from bottom to top, one darker line per step */
    u32 src = sil[i].src;
    if (!src || !ok((void *)src, 40)) return 0;
    Mod *m = cherche(src);
    if (!m || m->piece) return 0;
    u32 *q = (u32 *)s;
    if (q[1] != m->w + 4 || q[2] != m->h + 2 || q[4] != m->ox + 2 || q[5] != m->oy + 1) return 0;
    if (!(sc > 0 && sc <= 16) || !(fabsf(x) < 30000) || !(fabsf(y) < 30000)) return 0;
    int c = sil[i].st ? sil[i].base : couleur(s);
    if (c < 0) return 0;
    nouvelle();
    if (nvu >= 250) return 0;
    if (sc == 1.f) {
        x = arr(x);
        y = arr(y);
    }
    int *fe = (int *)ecx, fx0 = fe[1], fy0 = fe[2], fx1 = fe[1] + fe[3], fy1 = fe[2] + fe[4];
    if (fx0 < 0) fx0 = 0;
    if (fy0 < 0) fy0 = 0;
    if (fx1 > W) fx1 = W;
    if (fy1 > H) fy1 = H;
    x += fe[1];
    y += fe[2];
    u32 *out = 0;
    u32 self = *(u32 *)ecx;
    if (cs(0x42feb0, self, (u32)&out) || !out) return 0;
    u16 *px = (u16 *)out[0];
    int pt = out[1] / 2, pris = 0;
    if ((void *)px == lastsrc && pt >= W) {
        Vu *v = &vu[nvu];
        memset(v, 0, sizeof *v);
        v->m = m;
        v->x = v->xr = x;
        v->y = v->yr = y;
        v->s = sc;
        v->ly = ui_cur;
        v->con = 1 + sil[i].st;
        if (ui_cur < 0) {
            int k = rep_suit(v);
            if (k >= 0) {
                v->x = vu[k].x;
                v->y = vu[k].y;
                v->ex = 1;
                v->mdx = vu[k].mdx;
                v->mdy = vu[k].mdy;
                v->sx = vu[k].sx;
                v->sy = vu[k].sy;
                v->cle = vu[k].cle;
                memcpy(v->P, vu[k].P, 12);
            }
        }
        v->hc = q[2] - 1;
        v->tc = sil[i].t;
        v->so = q[4];
        v->sy_ = q[5];
        float al = ((float *)a)[11];
        if (!(al >= 0 && al <= 1)) al = 1;
        v->kr = (c >> 11) / 31.f * al;
        v->kg = ((c >> 5) & 63) / 63.f * al;
        v->kb = (c & 31) / 31.f * al;
        int x0 = (int)floorf(x - (int)q[4] * sc) - 2, y0 = (int)floorf(y - (int)q[5] * sc) - 2,
            x1 = (int)ceilf(x + ((int)q[1] - (int)q[4]) * sc) + 2, y1 = (int)ceilf(y + ((int)q[2] - (int)q[5]) * sc) + 2;
        if (x0 < fx0) x0 = fx0;
        if (y0 < fy0) y0 = fy0;
        if (x1 > fx1) x1 = fx1;
        if (y1 > fy1) y1 = fy1;
        int w = x1 - x0, h = y1 - y0;
        v->cx = fx0;
        v->cy = fy0;
        v->cw = fx1 - fx0;
        v->ch = fy1 - fy0;
        if (w <= 0 || h <= 0)
            pris = 1;
        else if (navt + w * h <= NAV && alloue(w, h, &v->ox_, &v->oy_)) {
            int bon = 1;
            v->bx = x0;
            v->by = y0;
            v->bw = w;
            v->bh = h;
            v->av = avt + navt;
            u32 *mk = (u32 *)a[9];
            if (mk) {
                u32 vt = *(u32 *)mk, r;
                __asm__ volatile("call *%2" : "=a"(r) : "c"(mk), "r"(*(u32 *)(vt + 0x14)) : "edx", "memory", "cc");
                if ((u8)r) {
                    u32 conn = ((u32 *)vt)[3];
                    int mw = q[1], mh = q[2];
                    if ((conn != 0x951970 && conn != 0x982d20) || mw > 1024 || mh > 1024 || !alloue(mw, mh, &v->mx, &v->my))
                        bon = 0;
                    else {
                        static u8 l[8192];
                        v->mw = mw;
                        v->mh = mh;
                        for (int j = 0; j < mh; j++) {
                            memset(l, 0, mw);
                            masque(conn, (u32)mk, j, mw, l, a[10]);
                            u8 *o = occ + (v->my + j) * AT + v->mx;
                            for (int k = 0; k < mw; k++) o[k] = l[k] == 2 ? 255 : 0;
                        }
                    }
                }
            }
            v->fixe = v->mw > 0;
            u8 *cp_ = bon ? coupe(src, m) : 0;
            if (cp_) v->fixe = 0;
            if (cp_) {
                int mw = q[1], mh = q[2];
                if (!v->mw && mw <= 1024 && mh <= 1024 && alloue(mw, mh, &v->mx, &v->my)) {
                    v->mw = mw;
                    v->mh = mh;
                    for (int j = 0; j < mh; j++) memset(occ + (v->my + j) * AT + v->mx, 0, mw);
                }
                if (v->mw)
                    for (u32 j = 0; j < m->h; j++) {
                        u8 *o = occ + (v->my + j + 1) * AT + v->mx + 2;
                        for (u32 k = 0; k < m->w; k++)
                            if (cp_[j * m->w + k]) o[k] = 255;
                    }
            } /* outline sprite: 2 pixels of margin on the left, 1 on top */
            if (bon) {
                for (int j = 0; j < h; j++) memcpy(v->av + j * w, px + (y0 + j) * pt + x0, w * 2);
                navt += w * h;
                nvu++;
                pris = 1;
            }
        }
    }
    cs(0x42fee0, self, (u32)&out);
    static int nj;
    if (nj < 4) {
        nj++;
        L("outline %x source %x zoom %g colour %x mode %x %x alpha %g taken %d\n", s, src, sc, c, a[7], a[8], ((float *)a)[11], pris);
    }
    return pris;
}
static void filtre(int l);
/* interiors: the game rounds object positions to the pixel, but not the room; take back their exact position in the room */
static void exact_(Vu *v, u32 e)
{
    if (!pi_m || v->m == pi_m || !e || fabsf(v->s - ca_z) > .001f || !ok((void *)e, 0x20)) return;
    float *q = (float *)(e + ((*(u32 *)e >> 5) & 1 ? 8 : 0x14));
    float X = ca_x + ca_z * (pi_m->dox + pi_R[0] * q[0] + pi_R[1] * q[1] + pi_R[2] * q[2]),
          Y = ca_y + ca_z * (pi_m->doy + pi_R[3] * q[0] + pi_R[4] * q[1] + pi_R[5] * q[2]);
    if (!(fabsf(X - v->x) <= .8f * v->s && fabsf(Y - v->y) <= .8f * v->s)) return;
    v->mdx = (X - v->x) / v->s;
    v->mdy = (Y - v->y) / v->s;
    v->x = X;
    v->y = Y;
    v->ex = 1;
    memcpy(v->P, q, 12);
}
/* outdoors: positions are rounded to the map pixel. The map is seen at 40 degrees from one of four sides: which one, and the origin, are
 * deduced from the rounded positions themselves */
static struct {
    u32 g;
    int mort, sur, faute; /* sides excluded; good positions since the side is known; bad ones in a row */
    float b[4][4];        /* for each side: smallest and largest difference in x, in y */
} pv_[8];
static void dehors(Vu *v, u32 e)
{
    static int suiv;
    if (!ca_ok || fabsf(v->s - ca_z) > .001f || !ok((void *)e, 0x20)) return;
    float *q = (float *)(e + ((*(u32 *)e >> 5) & 1 ? 8 : 0x14));
    if (!(fabsf(q[0]) < 1e5f && fabsf(q[1]) < 1e5f && fabsf(q[2]) < 1e5f)) return;
    int k;
    for (k = 0; k < 8 && pv_[k].g != ca_g; k++);
    if (k == 8) {
        k = suiv++ % 8;
        pv_[k].g = ca_g;
        pv_[k].mort = 15;
    }
    if (pv_[k].mort == 15) { /* new map, or origin moved */
        pv_[k].mort = pv_[k].sur = pv_[k].faute = 0;
        for (int i = 0; i < 4; i++) {
            pv_[k].b[i][0] = pv_[k].b[i][2] = 1e9f;
            pv_[k].b[i][1] = pv_[k].b[i][3] = -1e9f;
        }
    }
    float X = (v->x - ca_x) / ca_z, Y = (v->y - ca_y) / ca_z, ch = q[2] * .7660444f;
    if (fabsf(X - floorf(X + .5f)) > .05f || fabsf(Y - floorf(Y + .5f)) > .05f) return;
    float P[4][2] = {{q[0], -q[1]}, {q[1], q[0]}, {-q[0], q[1]}, {-q[1], -q[0]}};
    int bon = -1, n = 0;
    for (int i = 0; i < 4; i++) {
        if (pv_[k].mort >> i & 1) continue;
        P[i][1] = P[i][1] * .6427876f - ch;
        float *b = pv_[k].b[i], dx = X - P[i][0], dy = Y - P[i][1], x0 = min(b[0], dx), x1 = max(b[1], dx), y0 = min(b[2], dy),
              y1 = max(b[3], dy);
        if (x1 - x0 > 1.05f || y1 - y0 > 1.05f) {
            if (pv_[k].sur > 50 && ++pv_[k].faute < 200) return; /* one odd object does not call the side into question */
            pv_[k].mort |= 1 << i;
            if (TEST) L("outdoor view %x: side %d excluded by %g %g\n", ca_g, i, x1 - x0, y1 - y0);
            continue;
        }
        b[0] = x0;
        b[1] = x1;
        b[2] = y0;
        b[3] = y1;
        bon = i;
        n++;
    }
    if (n != 1) return;
    pv_[k].sur++;
    pv_[k].faute = 0;
    float *b = pv_[k].b[bon];
    X = P[bon][0] + (b[0] + b[1]) / 2 - X;
    Y = P[bon][1] + (b[2] + b[3]) / 2 - Y;
    v->mdx = X;
    v->mdy = Y;
    v->x += X * ca_z;
    v->y += Y * ca_z;
    v->ex = 1;
    memcpy(v->P, q, 12);
}
/* ground marker (selected character, cursor) in a room, or outdoors: the game draws it in its 2D picture; it is kept apart so that it
 * follows its character between two frames */
#define NREP 8
static struct {
    GLuint t;
    Mod m;
    int w, h;        /* its picture, in map pixels */
    float ox, oy, e; /* its origin in this picture; map pixel, in game pixels */
} rep_[NREP];
static int mv_on;
static HANDLE t_fil;
static int an_num(u32 s, int max);
static int nrep, rep_id = -1;
static int so_x, so_y; /* mouse of the frame, in game pixels */
static int anneau(u32 *a, u32 ecx);
static int lo_cercle(u32 *a, u32 ecx);
static int repere(u32 *a, u32 ecx)
{
    if (TEST && ui_cur < 0 && ok((void *)a[4], 40) && GetFileAttributesA("SPR") != ~0u) {
        u32 *q = (u32 *)a[4];
        if (((u32 *)a[4])[1] < 50) L("vt3 %x\n", a[9] ? ((u32 *)*(u32 *)a[9])[3] : 0);
        L("spr %x %ux%u o %u %u pos %.2f %.2f z %.3f mouse %d %d mode %x mask %x cls %x n %d\n", a[4], q[1], q[2], q[4], q[5],
          ((float *)a)[1], ((float *)a)[2], ((float *)a)[3], so_x, so_y, a[7], a[9], q[0], nvu);
    }
    if (!ca_ok || ui_cur >= 0 || nvu >= 249 || !ok((void *)a[4], 40)) return 0;
    if (lo_cercle(a, ecx) || anneau(a, ecx)) return 1;
    /* outdoors: only the ring of the selected character, the other pictures are part of the scenery */
    if (!pi_m && (*(u32 *)a[4] != 0xae6b2c || ((u32 *)a[4])[1] != 36 || ((u32 *)a[4])[2] != 26)) return 0;
    if (rep_id != ca_id) {
        rep_id = ca_id;
        nrep = 0;
    }
    if (nrep >= NREP) return 0;
    u32 s = a[4];
    if (!ok((void *)s, 40)) return 0;
    u32 *q = (u32 *)s;
    int *fe = (int *)ecx;
    if (fe[1] || fe[2] || fe[3] != W || fe[4] != H) return 0;
    float x = ((float *)a)[1], y = ((float *)a)[2], sc = ((float *)a)[3];
    if (!(fabsf(sc - ca_z) < .001f) || !(fabsf(x) < 30000) || !(fabsf(y) < 30000) || q[1] > 256 || q[2] > 256) return 0;
    int x0 = (int)floorf(x - (int)q[4] * sc) - 2, y0 = (int)floorf(y - (int)q[5] * sc) - 2, x1 = x0 + (int)ceilf(q[1] * sc) + 5,
        y1 = y0 + (int)ceilf(q[2] * sc) + 5;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > W) x1 = W;
    if (y1 > H) y1 = H;
    int w = x1 - x0, h = y1 - y0;
    if (w <= 0 || h <= 0 || w > 512 || h > 512 || navt + w * h > NAV) return 0;
    u32 self = *(u32 *)ecx, *out = 0;
    if (cs(0x42feb0, self, (u32)&out) || !out) return 0;
    u16 *px = (u16 *)out[0];
    int pt = out[1] / 2;
    if ((void *)px != lastsrc || pt < W) {
        cs(0x42fee0, self, (u32)&out);
        return 0;
    }
    Vu *v = &vu[nvu];
    memset(v, 0, sizeof *v);
    if (!alloue(w, h, &v->ox_, &v->oy_)) {
        cs(0x42fee0, self, (u32)&out);
        return 0;
    }
    u16 *av = avt + navt;
    for (int j = 0; j < h; j++) memcpy(av + j * w, px + (y0 + j) * pt + x0, w * 2);
    cs(0x42fee0, self, (u32)&out);
    appel(tr_colle, ecx, a + 1, 11);
    out = 0;
    if (cs(0x42feb0, self, (u32)&out) || !out) return 1;
    px = (u16 *)out[0];
    pt = out[1] / 2;
    static u32 im[512 * 512];
    int n = 0;
    for (int j = 0; j < h; j++) {
        u16 *l = px + (y0 + j) * pt + x0;
        for (int i = 0; i < w; i++) {
            u32 c = l[i];
            if (c == av[j * w + i])
                im[j * w + i] = 0;
            else {
                n++;
                im[j * w + i] = 0xff000000 | ((c & 31) * 255 / 31) << 16 | (((c >> 5) & 63) * 255 / 63) << 8 | (c >> 11) * 255 / 31;
            }
        }
        memcpy(l, av + j * w, w * 2);
    }
    cs(0x42fee0, self, (u32)&out);
    if (!n) return 1;
    int k = nrep++;
    Mod *m = &rep_[k].m;
    /* back to the pixels of the map: the middle of each one, two empty pixels around, last line first */
    int gr = sc >= 1, tw = (gr ? (int)q[1] : w) + 4, th = (gr ? (int)q[2] : h) + 4;
    static u32 pe[516 * 516];
    for (int j = 0; j < th; j++)
        for (int i = 0; i < tw; i++) {
            int X = i - 2, Y = j - 2;
            if (gr) {
                X = (int)floorf(x + (X - (int)q[4] + .5f) * sc) - x0;
                Y = (int)floorf(y + (Y - (int)q[5] + .5f) * sc) - y0;
            }
            pe[(th - 1 - j) * tw + i] = X < 0 || Y < 0 || X >= w || Y >= h ? 0 : im[Y * w + X];
        }
    rep_[k].w = tw;
    rep_[k].h = th;
    rep_[k].e = gr ? sc : 1;
    rep_[k].ox = 2 + (gr ? (int)q[4] : x - x0);
    rep_[k].oy = 2 + (gr ? (int)q[5] : y - y0);
    if (!rep_[k].t) glGenTextures(1, &rep_[k].t);
    pglActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, rep_[k].t);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, tw, th, 0, GL_RGBA, GL_UNSIGNED_BYTE, pe);
    filtre(0);
    memset(m, 0, sizeof *m);
    m->w = w;
    m->h = h;
    v->m = m;
    v->x = v->xr = x;
    v->y = v->yr = y;
    v->s = sc;
    v->ly = ui_cur;
    v->rep = 1;
    v->cw = W;
    v->ch = H;
    v->bx = x0;
    v->by = y0;
    v->bw = w;
    v->bh = h;
    v->av = av;
    navt += w * h;
    nvu++;
    return 1;
}
/* once the frame is complete: the marker takes the exact place of its character */
static int rep_suit(Vu *v)
{
    for (int k = 0; k < nvu; k++)
        if (vu[k].ex && !vu[k].rep && !vu[k].con && fabsf(vu[k].xr - v->xr) < .05f && fabsf(vu[k].yr - v->yr) < .05f) return k;
    return -1;
}
/* once the frame is complete: parts of the sprites removed by the game */
static void coupes(void)
{
    coupe_tout();
    for (int i = 0; i < nvu; i++) {
        Vu *v = &vu[i];
        Mod *m = v->m;
        if (!v->cou) continue;
        v->cou = 0;
        if (m->nc <= 0) continue;
        v->fixe = 0;
        if (!v->mw && alloue(m->w, m->h, &v->mx, &v->my)) {
            v->mw = m->w;
            v->mh = m->h;
            for (u32 j = 0; j < m->h; j++) memset(occ + (v->my + j) * AT + v->mx, 0, m->w);
        }
        if (v->mw)
            for (u32 j = 0; j < m->h; j++) {
                u8 *o = occ + (v->my + j + v->me) * AT + v->mx + v->me, *c = m->cp + j * m->w;
                for (u32 i = 0; i < m->w; i++)
                    if (c[i]) o[i] = 255;
            }
    }
}
static int pa_sans_repere(u32 *a);
static u32 __cdecl colle(u32 *a, u32 ecx)
{
    if (a[0] == 0x94195c && pa_sans_repere(a)) return 1;
    if (a[0] == 0x94195c && actif && rc && GetCurrentThreadId() == tid && !neuf && repere(a, ecx)) return 1;
    if (a[0] == 0x9465d0) return actif && rc && GetCurrentThreadId() == tid ? contour(a, ecx) : 0;
    if (!actif && GetCurrentThreadId() == tid) nouvelle();
    if (!actif || !rc || GetCurrentThreadId() != tid || nvu >= 250) return 0;
    u32 s = a[4];
    float x = ((float *)a)[1], y = ((float *)a)[2], sc = ((float *)a)[3];
    if (ju_on && !ju_hd && ui_cur == 7) return 0; /* seen through the binoculars: the game draws it, then they distort the whole view */
    if (!s || !ok((void *)s, 40)) return 0;
    if (*(u32 *)s == 0xafcbf4) {
        nouvelle();
        return map_(a, ecx);
    }
    Mod *m = cherche(s);
    if (!m) return 0;
    int por = *(u32 *)s == 0xaea174 && a[0] == 0x6cee29;
    if (m->piece) {
        nouvelle();
        if (!onde_) appel(tr_colle, ecx, a + 1, 11);
    }
    /* interface redrawn without the scene: only the portraits are replaced */
    if (por && neuf) {
        int sc_ = mapok;
        for (int i = 0; i < nvu; i++) sc_ |= !vu[i].por;
        if (!sc_)
            nouvelle();
        else if (!pfrais)
            retire(1);
    } else
        nouvelle();
    if (por) pfrais = 1;
    if (((a[7] & 0xf) != 1 && !(m->piece && a[7] == 4)) || (a[7] & ~0xfu) || a[11] != 0x3f800000 || !(sc > 0 && sc <= (ci ? 63 : 16)) ||
        !(fabsf(x) < 30000) || !(fabsf(y) < 30000)) {
        st_jeu++;
        return m->piece;
    }
    if (sc == 1.f) {
        x = arr(x);
        y = arr(y);
    }
    /* drawing window: the cutscene strip, for instance; positions relative to its corner, nothing sticks out */ int *fe = (int *)ecx,
                                                                                                                     fx0 = fe[1],
                                                                                                                     fy0 = fe[2],
                                                                                                                     fx1 = fe[1] + fe[3],
                                                                                                                     fy1 = fe[2] + fe[4];
    if (fx0 < 0) fx0 = 0;
    if (fy0 < 0) fy0 = 0;
    if (fx1 > W) fx1 = W;
    if (fy1 > H) fy1 = H;
    x += fe[1];
    y += fe[2];
    u32 *out = 0;
    u32 self = *(u32 *)ecx;
    if (cs(0x42feb0, self, (u32)&out) || !out) return m->piece;
    u16 *px = (u16 *)out[0];
    int pt = out[1] / 2;
    int pris = 0;
    Vu *v = &vu[nvu];
    v->por = por;
    v->ly = ui_cur;
    v->on = onde_;
    v->ph = phase_;
    v->con = 0;
    if ((void *)px == lastsrc && pt >= W) {
        v->m = m;
        v->x = x;
        v->y = y;
        v->s = sc;
        int x0 = (int)floorf(x - (int)m->ox * sc) - 1, y0 = (int)floorf(y - (int)m->oy * sc) - 1,
            x1 = (int)ceilf(x + ((int)m->w - (int)m->ox) * sc) + 1, y1 = (int)ceilf(y + ((int)m->h - (int)m->oy) * sc) + 1;
        if (m->piece) { /* nothing beyond the picture: the game does not redraw the interface there */
            x0 = (int)floorf(x - (int)m->ox * sc + .5f);
            y0 = (int)floorf(y - (int)m->oy * sc + .5f);
            x1 = (int)floorf(x + ((int)m->w - (int)m->ox) * sc + .5f);
            y1 = (int)floorf(y + ((int)m->h - (int)m->oy) * sc + .5f);
        }
        if (x0 < fx0) x0 = fx0;
        if (y0 < fy0) y0 = fy0;
        if (x1 > fx1) x1 = fx1;
        if (y1 > fy1) y1 = fy1;
        int w = x1 - x0, h = y1 - y0;
        v->cx = fx0;
        v->cy = fy0;
        v->cw = fx1 - fx0;
        v->ch = fy1 - fy0;
        if (w <= 0 || h <= 0)
            pris = 1;
        else if (navt + w * h <= NAV) {
            v->bx = x0;
            v->by = y0;
            v->bw = w;
            v->bh = h;
            v->av = avt + navt;
            v->mw = 0;
            int demi = 0;
            v->demi = v->me = v->fixe = 0;
            v->gx = v->gy = 0;
            int bon = alloue(w, h, &v->ox_, &v->oy_);
            u32 *mk = (u32 *)a[9];
            if (bon && mk) {
                u32 vt = *(u32 *)mk;
                u32 r;
                __asm__ volatile("call *%2" : "=a"(r) : "c"(mk), "r"(*(u32 *)(vt + 0x14)) : "edx", "memory", "cc");
                if ((u8)r) {
                    int conn = 0;
                    if (((u32 *)vt)[3] == 0x951970 || ((u32 *)vt)[3] == 0x982d20) conn = ((u32 *)vt)[3];
                    if (!m->piece && !por) v->me = MEM;
                    int e = v->me, mw = m->w + 2 * e, mh = m->h + 2 * e;
                    if (!conn || m->w > 1024 || m->h > 1024 || !alloue(mw, mh, &v->mx, &v->my))
                        bon = 0;
                    else {
                        static u8 l[8192];
                        v->mw = mw;
                        v->mh = mh;
                        v->fixe = 1;
                        for (int j = 0; j < mh; j++) {
                            memset(l, 0, mw);
                            masque_(conn, (u32)mk, j - e, -e, mw, l, a[10]);
                            u8 *o = occ + (v->my + j) * AT + v->mx;
                            for (int i = 0; i < mw; i++) {
                                o[i] = l[i] == 2 ? 255 : l[i] == 1 ? 128 : 0;
                                demi |= l[i] == 1;
                            }
                        }
                    }
                }
            }
            u8 *im_ = 0;
            int et = 0, vus = 0, deux = 0;
            if (!m->piece && !por) {
                u8 *b = couvert(s, m, &vus, &deux);
                et = !vus ? -1 : vus > 0 && deux ? immerge(b, m, &im_) : 0;
            }
            if (bon && et < 0) {
                cs(0x42fee0, self, (u32)&out);
                return 1;
            }
            if (bon && et > 0) {
                v->fixe = 0;
                if (!v->mw) {
                    if (alloue(m->w, m->h, &v->mx, &v->my)) {
                        v->mw = m->w;
                        v->mh = m->h;
                        for (u32 j = 0; j < m->h; j++) memset(occ + (v->my + j) * AT + v->mx, 0, m->w);
                    }
                }
                if (v->mw)
                    for (u32 j = 0; j < m->h; j++) {
                        u8 *o = occ + (v->my + j + v->me) * AT + v->mx + v->me;
                        for (u32 i = 0; i < m->w; i++)
                            if (im_[j * m->w + i] && o[i] != 255) {
                                o[i] = 128;
                                demi = 1;
                            }
                    }
            }
            v->cou = !m->piece && !por;
            if (bon) {
                v->demi = demi;
                v->cle = a[0] == 0x93daa7 ? a[pi_m ? 65 : 14] : 0;
                v->ex = v->rep = 0;
                v->mdx = v->mdy = 0;
                v->xr = x;
                v->yr = y;
                v->sx = v->sy = 0;
                if (v->cle && ui_cur < 0 && !por) pi_m ? exact_(v, v->cle) : dehors(v, v->cle);
                if (v->ex && !(TEST && GetFileAttributesA("DOUBLE") != ~0u)) {
                    if (!m->cal) {
                        m->cal = 1;
                        m->sx = v->mdx;
                        m->sy = v->mdy;
                    }
                    v->sx = m->sx;
                    v->sy = m->sy;
                }
#if TEST
                if (v->cle && ui_cur < 0 && !por && GetFileAttributesA("TRACE") != ~0u) {
                    float mx_ = 0, my_ = 0, hy = 1e9f, *q_ = (float *)(v->cle + ((*(u32 *)v->cle >> 5) & 1 ? 8 : 0x14));
                    for (int j = 0; j < m->nv; j++) mx_ += m->v[j].x, my_ += m->v[j].y, hy = min(hy, m->v[j].y);
                    L("tr %d %x piece %d ex %d raw %.3f %.3f mod %.3f %.3f monde %.3f %.3f %.3f mil %.3f %.3f tete %.3f nv %d ox %d %d\n",
                      ca_id, v->cle, pi_m != 0, v->ex, (x - ca_x) / sc, (y - ca_y) / sc, v->mdx, v->mdy, q_[0], q_[1], q_[2],
                      mx_ / (m->nv + 1e-9f), my_ / (m->nv + 1e-9f), hy, m->nv, (int)m->ox, (int)m->oy);
                    L("fin %d %x %.4f %.4f %.4f %.4f\n", ca_id, v->cle, (v->x - ca_x) / sc + mx_ / (m->nv + 1e-9f),
                      (v->y - ca_y) / sc + my_ / (m->nv + 1e-9f), (v->x - ca_x) / sc - v->sx + mx_ / (m->nv + 1e-9f),
                      (v->y - ca_y) / sc - v->sy + my_ / (m->nv + 1e-9f));
                    if (pi_m && lg) {
                        fprintf(lg, "som %d %x %d R", ca_id, v->cle, m->nv);
                        for (int j = 0; j < 6; j++) fprintf(lg, " %.5f", pi_R[j]);
                        fprintf(lg, " V");
                        for (int j = 0; j < 16; j++)
                            fprintf(lg, " %.3f %.3f", m->v[j * m->nv / 16].x - (int)m->ox, m->v[j * m->nv / 16].y - (int)m->oy);
                        fprintf(lg, "\n");
                    }
                }
#endif
                if (m->piece && !ca_ok && !pi_m && ui_cur < 0 && fe[1] == 0 && fe[2] == 0 && fe[3] == W && fe[4] == H) {
                    pi_m = m;
                    memcpy(pi_R, m->R, sizeof pi_R);
                    ca_ok = 1;
                    ca_g = m->pid;
                    ca_z = sc;
                    ca_x = pi_x = x + (m->ox_ - (int)m->ox) * sc;
                    ca_y = pi_y = y + (m->oy_ - (int)m->oy) * sc;
                }
                for (int j = 0; j < h; j++) memcpy(v->av + j * w, px + (y0 + j) * pt + x0, w * 2);
                navt += w * h;
                nvu++;
                st_perso++;
                pris = 1;
            }
        }
    }
    cs(0x42fee0, self, (u32)&out);
    if (!pris) st_jeu++;
    return pris || m->piece;
}
u32 tr_mesh, tr_obj, tr_colle, tr_fin, tr_plat, tr_piece, tr_pol;
/* room: 0x9275E0(camera,output,frame,..,zoom,..), 8 arguments */
u32 __cdecl c_piece(u32 *a, u32 ecx)
{
    if (!rc || GetCurrentThreadId() != tid || enpiece) return 0;
    enpiece = 1;
    npol = 0;
    u32 res = appel(tr_piece, ecx, a + 1, 8);
    enpiece = 0;
    u32 o = a[2];
    if (!ok((void *)o, 0x64)) return res;
    for (int k2 = 0; k2 < 2; k2++) {
        u32 im = *(u32 *)(o + 0x58 + 4 * k2);
        if (!ok((void *)im, 40)) continue;
        u32 *q = (u32 *)im;
        /* offset between screen and picture coordinates, as stored by the game */ float zo = *(float *)(ecx + 4), *cam = (float *)a[1];
        float dx = ((float *)o)[11] - zo * cam[9], dy = ((float *)o)[12] - zo * cam[10];
        dx = floorf(dx + .5f);
        dy = floorf(dy + .5f);
        u32 dst = 0;
        int st = q[1];
        for (int i = 0; i < npol && !dst; i++) {
            int e = (int)(pol[i].dst - q[9]);
            if ((e & 1) || st <= 0) continue;
            e /= 2;
            int y = (int)floorf((e - dx) / st + .5f), x = e - st * y;
            if (fabsf(x - dx) <= 2 && fabsf(y - dy) <= 2) {
                dst = pol[i].dst;
                dx = x;
                dy = y;
            }
        }
        ncv = ncl = 0;
        rate = 0;
        int hors = 0;
        float zmin = 1e30f, zmax = -1e30f, ox = zo * cam[9] + dx, oy = zo * cam[10] + dy, ray = 1, pf = ((float *)o)[7],
              pz = ((float *)o)[8]; /* game depth: (z-pz)*pf */
        if (!(pf > 0)) pf = 1;
        for (int i = 0; i < npol; i++)
            if (pol[i].z && pol[i].dst == dst)
                for (int j = 0; j < pol[i].n; j++) {
                    float z = pol[i].p[j].z;
                    if (z < zmin) zmin = z;
                    if (z > zmax) zmax = z;
                    float X = pol[i].p[j].x + dx - ox, Y = pol[i].p[j].y + dy - oy, Z = z / pf + pz, d = X * X + Y * Y + Z * Z;
                    if (d > ray) ray = d;
                }
        if (dst) {
            V f[4] = {{0, 0, 0, .5, .5}, {q[1], 0, 0, .5, .5}, {0, q[2], 0, .5, .5}, {q[1], q[2], 0, .5, .5}};
            cl[0].tex = uni(a[8] & 0xffff);
            cl[0].first = 0;
            cl[0].n = 6;
            cl[0].dec = 3;
            ncl = 1;
            cv[0] = f[0];
            cv[1] = f[1];
            cv[2] = f[2];
            cv[3] = f[1];
            cv[4] = f[3];
            cv[5] = f[2];
            ncv = 6;
        }
        for (int i = 0; i < npol; i++) {
            Pol *k = &pol[i];
            if (k->dst != dst) {
                hors++;
                continue;
            }
            int d = k->z ? 1 : 2;
            if (!ncl || cl[ncl - 1].tex != k->tex || cl[ncl - 1].dec != d) {
                if (ncl >= 4000) break;
                cl[ncl].tex = k->tex;
                cl[ncl].first = ncv;
                cl[ncl].n = 0;
                cl[ncl].dec = d;
                ncl++;
            }
            if (ncv + 3 * k->n > 60000) break;
            for (int j = 0; j < k->n; j++) {
                k->p[j].x += dx;
                k->p[j].y += dy;
                k->p[j].z = zmax > zmin ? (k->p[j].z - zmin) / (zmax - zmin) * 65000.f : 0;
            }
            for (int j = 1; j + 1 < k->n; j++) {
                cv[ncv++] = k->p[0];
                cv[ncv++] = k->p[j];
                cv[ncv++] = k->p[j + 1];
                cl[ncl - 1].n += 3;
            }
        }
        if (ncv > 6) range(im);
        Mod *m = cherche(im);
        if (m) {
            m->piece = 1;
            m->pid = ecx; /* origin used by the game to place objects; it rounds down, hence the half pixel */
            m->dox = ((float *)o)[11] - ox - .5f;
            m->doy = ((float *)o)[12] - oy - .5f;
            m->ox_ = ox;
            m->oy_ = oy;
            {
                float k = zmax > zmin ? 65000.f / (zmax - zmin) : 0;
                m->kz = k * pf;
                m->cz = (-pz * pf - zmin) * k;
            }
            m->ray = sqrtf(ray);
            for (int i = 0; i < 3; i++) {
                m->R[i] = cam[i];
                m->R[3 + i] = cam[6 + i];
                m->R[6 + i] = i < 2 ? -cam[3 + i] : cam[5];
            }
        }
        static int nj;
        if (nj++ < 12)
            L("room picture %x %ux%u polygons %d (outside %d) batches %d z %g..%g offset %g %g\n", im, q[1], q[2], npol, hors, ncl, zmin,
              zmax, dx, dy);
        for (int i = 0; i < ncl; i++) cl[i].dec = 0;
        ncv = ncl = 0;
    }
    return res;
}
__asm__(".globl _h_piece\n_h_piece:\n pushal\n leal 32(%esp),%eax\n pushl %ecx\n pushl %eax\n call _c_piece2\n addl $8,%esp\n testl "
        "%eax,%eax\n jz 1f\n popal\n movl _respiece,%eax\n ret $0x20\n1: popal\n jmp *_tr_piece\n");
u32 respiece;
u32 __cdecl c_piece2(u32 *a, u32 ecx)
{
    if (!rc || GetCurrentThreadId() != tid || enpiece) return 0;
    respiece = c_piece(a, ecx);
    return 1;
}
extern void h_piece(void), h_pol(void);
#if TEST
static u32 tr_essai;
static u32 __attribute__((thiscall)) h_essai(u32 m, u32 *it, u32 *av, float e)
{
    int p = it[3], c = it[2], ap = av ? (int)av[3] : -9;
    u32 r = ((u32 __attribute__((thiscall)) (*)(u32, u32 *, u32 *, float))tr_essai)(m, it, av, e);
    if (GetFileAttributesA("VISAGE") != ~0u)
        L("vis %x from %x e %g type %d expr %d pos %d>%d trans %d>%d avant %d/%d spr %x m9 %d\n", (u32)it, (u32)__builtin_return_address(0),
          e, it[0], it[1], p, it[3], c, it[2], av ? (int)av[0] : -9, ap, r, *(u8 *)(m + 9));
    return r;
}
#endif
/* end of a face drawing: 0x91B5B0(sprite,4,0) fills the sprite -> store the model with it */
u32 __cdecl c_fin(u32 *a, u32 ecx)
{
    if (TEST && (a[0] == 0x6c3793 || a[0] == 0x6cf6d5) && GetFileAttributesA("VISAGE") != ~0u) {
        u32 o = a[-6], an = *(u32 *)(o + (a[0] == 0x6c3793 ? 0xc : 0x1c)), d = *(u32 *)(an + 8);
        L("visage %s %x: pos %g fl %x prev %g N %d af %x next %x %x blend %x %d/%d ; set %d nom %.12s\n", a[0] == 0x6c3793 ? "BAS" : "haut",
          o, *(float *)(an + 0xc), *(u32 *)(an + 0x10), *(float *)(an + 0x50), *(int *)(d + 0x28), *(u32 *)(d + 0x2c), *(u32 *)(d + 0x20),
          *(u32 *)(d + 0x24), *(u32 *)(an + 0x34), *(int *)(an + 0x3c), *(int *)(an + 0x38),
          (int)((d - *(u32 *)(*(u32 *)(an + 4) + 4)) / 60), (char *)d);
    }
    if (prof || !seul || GetCurrentThreadId() != tid || (a[0] != 0x6c3793 && a[0] != 0x6cf6d5)) return 0;
    appel(tr_fin, ecx, a + 1, 3);
    seul = 0;
    if (ncv && ok((void *)a[1], 40)) range(a[1]);
    ncv = ncl = 0;
    return 1;
}
__asm__(".globl _h_fin\n_h_fin:\n pushal\n leal 32(%esp),%eax\n pushl %ecx\n pushl %eax\n call _c_fin\n addl $8,%esp\n testl %eax,%eax\n "
        "popal\n jnz 1f\n jmp *_tr_fin\n1: ret $0xc\n");
/* portraits drawing: 0x4325C0(x,y,sprite,...) integers, same argument order as 0x4324B0 */
int c_objet(u32 *a, u32 ecx);
u32 __cdecl c_plat(u32 *a, u32 ecx)
{
    if (a[0] == 0x4c54c1) return c_objet(a, ecx);
    u32 s = a[3];
    int *cl = (int *)ecx;
    if (!actif || !rc || !s || !ok((void *)s, 40) || *(u32 *)s != 0xaea174 || !ok(cl, 20) || cl[1] || cl[2] || cl[3] != W || cl[4] != H)
        return 0;
    u32 b[12];
    b[0] = a[0];
    ((float *)b)[1] = (int)a[1];
    ((float *)b)[2] = (int)a[2];
    ((float *)b)[3] = 1;
    b[4] = s;
    memcpy(b + 5, a + 4, 28);
    return colle(b, ecx);
}
__asm__(".globl _h_plat\n_h_plat:\n pushal\n leal 32(%esp),%eax\n pushl %ecx\n pushl %eax\n call _c_plat\n addl $8,%esp\n testl "
        "%eax,%eax\n popal\n jnz 1f\n jmp *_tr_plat\n1: ret $0x28\n");
extern void h_fin(void), h_plat(void), h_onde(void);
/* 0x433070(x,y,scale,phase,colour,sprite,p,p,mode,..): draws the room with the ripple */
u32 tr_onde;
u32 __cdecl c_onde(u32 *a, u32 ecx)
{
    if (!actif || !rc || GetCurrentThreadId() != tid || onde_) return 0;
    u32 s = a[6];
    if (!s || !ok((void *)s, 40)) return 0;
    Mod *m = cherche(s);
    if (!m || !m->piece) return 0;
    appel(tr_onde, ecx, a + 1, 13);
    u32 b[12];
    memcpy(b, a, 16);
    memcpy(b + 4, a + 6, 32);
    onde_ = 1;
    phase_ = ((float *)a)[4];
    colle(b, ecx);
    onde_ = 0;
    return 1;
}
__asm__(".globl _h_onde\n_h_onde:\n pushal\n leal 32(%esp),%eax\n pushl %ecx\n pushl %eax\n call _c_onde\n addl $8,%esp\n testl "
        "%eax,%eax\n popal\n jnz 1f\n jmp *_tr_onde\n1: ret $0x34\n");
extern void h_mesh(void), h_obj(void), h_colle(void);
#define AS(n)                                                                                                                              \
    __asm__(".globl _h_" #n "\n_h_" #n ":\n pushal\n pushfl\n leal 36(%esp),%eax\n pushl %ecx\n pushl %eax\n call _c_" #n                  \
            "\n addl $8,%esp\n popfl\n popal\n jmp *_tr_" #n "\n");
AS(mesh) AS(obj) AS(pol) void __cdecl c_mesh(u32 *a, u32 c) { mesh(a, c); }
void __cdecl c_obj(u32 *a, u32 c) { objpre(a, c); }
u32 __cdecl c_colle(u32 *a, u32 c) { return colle(a, c); }
__asm__(".globl _h_colle\n_h_colle:\n pushal\n leal 32(%esp),%eax\n pushl %ecx\n pushl %eax\n call _c_colle\n addl $8,%esp\n testl "
        "%eax,%eax\n popal\n jnz 1f\n jmp *_tr_colle\n1: ret $0x2c\n");

/* ================= in-mission interface: 960x540 base ================= Each element (except the scenery) is drawn by the game on the
 * background it will have once enlarged, collected in the layer of its corner, then the scenery is put back. */
#define NCA                                                                                                                                \
    9 /* 8 tooltips and held item (follow the mouse, interface size), 7 small camera (under the portraits, as in the game), 0 top left 1   \
         top right 2 bottom left 3 bottom right 4 centre 5 cursor (its own size) 6 notebook (above the interface, under the cursor) */
#define MARGE 24
typedef struct {
    int k, x, y, w, h;
} Zone;
static const int ui_or[NCA] = {7, 0, 1, 2, 3, 4, 6, 8, 5}; /* stacking order */
static u16 *ui_sc, *ui_fd, *ui_p[NCA];
static u8 *ui_m[NCA];
static int ui_b[NCA][4];
static int uion, ui_vu;
static LONGLONG ui_ms;
static float ui_s = 1, cu_s = 1, ui_A[NCA][2], ui_B[NCA][2];
static u32 ui_t;
static Zone ui_z[80];
static int ui_nz;
static float so_gx, so_gy;
static int so_ui, so_pris;
static int ui_act(void) { return W > 640; }
static float ui_fac(int o)
{
    float m = ui_max(W, H);
    return ui_cran(m, ui_ind(m, o, 2), 2);
}
static float ci_g(void);
static float ui_e(int k)
{
    return k == 7 ? 1 : k == 6 && ci ? ci_g() : k == 5 ? cu_s : ui_s;
} /* small camera: already a quarter of the screen, only its position follows the interface */
static u16 *ui_pq[NCA];
static u8 *ui_mq[NCA];
static int ui_bq[NCA][4], cu_x, cu_y, cu_qx, cu_qy; /* layers of the previous frame */
static u32 *ui_lk;
static u16 *ui_verrou(int *pas)
{
    u32 *out = 0;
    if (!ui_t || cs(0x42feb0, ui_t, (u32)&out) || !out) return 0;
    if ((void *)out[0] != lastsrc || out[1] < (u32)W * 2) { /* new, smaller sprite at the address of the old one */
        cs(0x42fee0, ui_t, (u32)&out);
        return 0;
    }
    ui_lk = out;
    *pas = out[1] / 2;
    return (u16 *)out[0];
}
static void ui_libere(void) { cs(0x42fee0, ui_t, (u32)&ui_lk); }
static void ui_vide(int k)
{
    u16 *p = ui_p[k];
    ui_p[k] = ui_pq[k];
    ui_pq[k] = p;
    u8 *m = ui_m[k];
    ui_m[k] = ui_mq[k];
    ui_mq[k] = m;
    int *b = ui_b[k], *c = ui_bq[k];
    for (int i = 0; i < 4; i++) {
        int t = b[i];
        b[i] = c[i];
        c[i] = t;
    }
    if (k == 5) {
        cu_qx = cu_x;
        cu_qy = cu_y;
    }
    if (b[2] > b[0])
        for (int y = b[1]; y < b[3]; y++) memset(ui_m[k] + y * W + b[0], 0, b[2] - b[0]);
    b[0] = W;
    b[1] = H;
    b[2] = b[3] = 0;
}
static void ui_eteint(void)
{
    if (uion)
        for (int k = 0; k < NCA; k++) ui_vide(k);
    uion = 0;
    ui_nz = 0;
}
static int ui_borne(int *q)
{
    if (q[0] < 0) q[0] = 0;
    if (q[1] < 0) q[1] = 0;
    if (q[2] > W) q[2] = W;
    if (q[3] > H) q[3] = H;
    return q[2] > q[0] && q[3] > q[1];
}
/* layer background: what will be seen on screen around the element once enlarged (scenery, and other layers under the cursor), plus what
 * the layer already holds */
static int ui_pose(int k, int *q)
{
    int pas;
    u16 *o = ui_verrou(&pas);
    if (!o) return 0;
    static int cx[4096], cy[4096], lx[4096], ly_[4096];
    int n = q[2] - q[0];
    for (int x = q[0]; x < q[2]; x++) cx[x] = (int)floorf(ui_B[k][0] + (x + .5f - ui_A[k][0]) * ui_s);
    for (int y = q[1]; y < q[3]; y++) cy[y] = (int)floorf(ui_B[k][1] + (y + .5f - ui_A[k][1]) * ui_s);
    for (int y = q[1]; y < q[3]; y++) {
        u16 *d = ui_fd + y * W;
        int g = cy[y];
        if (g < 0 || g >= H) {
            memset(d + q[0], 0, n * 2);
            continue;
        }
        u16 *c = ui_sc + g * W;
        for (int x = q[0]; x < q[2]; x++) {
            int h = cx[x];
            d[x] = (unsigned)h < (unsigned)W ? c[h] : 0;
        }
    }
    for (int m = 0; m < NCA && ui_or[m] != k; m++) {
        int j = ui_or[m];
        if (k < 5 && j != 7) continue;
        int *b = ui_b[j];
        if (b[2] <= b[0]) continue;
        for (int x = q[0]; x < q[2]; x++)
            lx[x] = (int)floorf(ui_A[j][0] + (ui_B[k][0] + (x + .5f - ui_A[k][0]) * ui_s - ui_B[j][0]) / ui_e(j));
        for (int y = q[1]; y < q[3]; y++)
            ly_[y] = (int)floorf(ui_A[j][1] + (ui_B[k][1] + (y + .5f - ui_A[k][1]) * ui_s - ui_B[j][1]) / ui_e(j));
        for (int y = q[1]; y < q[3]; y++) {
            int g = ly_[y];
            if (g < b[1] || g >= b[3]) continue;
            for (int x = q[0]; x < q[2]; x++) {
                int h = lx[x];
                if (h >= b[0] && h < b[2] && ui_m[j][g * W + h]) ui_fd[y * W + x] = ui_p[j][g * W + h];
            }
        }
    }
    for (int y = q[1]; y < q[3]; y++) {
        int i = y * W;
        if (y >= ui_b[k][1] && y < ui_b[k][3])
            for (int x = q[0]; x < q[2]; x++)
                if (ui_m[k][i + x]) ui_fd[i + x] = ui_p[k][i + x];
        memcpy(o + y * pas + q[0], ui_fd + i + q[0], n * 2);
    }
    ui_libere();
    return 1;
}
/* an interface pixel with the same colour as the scenery does not show in the difference: it is recognised from the previous frame
 * (otherwise a hole appears when the scenery slides between two frames) */
static void ui_recolte(int k, int *q)
{
    int pas;
    u16 *o = ui_verrou(&pas);
    if (!o) return;
    int *b = ui_b[k], *c = ui_bq[k], dx = 0, dy = 0;
    if (k == 5) {
        cu_x = so_x;
        cu_y = so_y;
        dx = cu_x - cu_qx;
        dy = cu_y - cu_qy;
    }
    for (int y = q[1]; y < q[3]; y++) {
        u16 *l = o + y * pas, *f = ui_fd + y * W;
        int Y = y - dy, v = c[2] > c[0] && Y >= c[1] && Y < c[3];
        if (v || memcmp(l + q[0], f + q[0], (q[2] - q[0]) * 2))
            for (int x = q[0]; x < q[2]; x++) {
                int i = y * W + x;
                if (l[x] == f[x]) {
                    int X = x - dx;
                    if (!v || ui_m[k][i] || X < c[0] || X >= c[2] || ui_mq[k][Y * W + X] != 1 || ui_pq[k][Y * W + X] != l[x]) continue;
                }
                ui_p[k][i] = l[x];
                ui_m[k][i] = 1;
                if (x < b[0]) b[0] = x;
                if (y < b[1]) b[1] = y;
                if (x >= b[2]) b[2] = x + 1;
                if (y >= b[3]) b[3] = y + 1;
            }
        memcpy(l + q[0], ui_sc + y * W + q[0], (q[2] - q[0]) * 2);
    }
    ui_libere();
}
/* small camera: the whole rectangle goes in the layer, then the scenery is put back */
static void ui_prend(int k, int *q)
{
    int pas;
    u16 *o = ui_verrou(&pas);
    if (!o) return;
    for (int y = q[1]; y < q[3]; y++) {
        int n = q[2] - q[0];
        memcpy(ui_p[k] + y * W + q[0], o + y * pas + q[0], n * 2);
        memset(ui_m[k] + y * W + q[0], 1, n);
        memcpy(o + y * pas + q[0], ui_sc + y * W + q[0], n * 2);
    }
    ui_libere();
    memcpy(ui_b[k], q, 16);
}
static int ui_scene(void)
{
    int pas;
    u16 *o = ui_verrou(&pas);
    if (!o) return 0;
    pcopie(ui_sc, W * 2, o, pas * 2, W * 2, H);
    ui_libere();
    return 1;
}
static int ui_ancre(u32 e)
{
    int *q = (int *)(e + 0x34);
    int cx = q[0] + q[2] / 2, cy = q[1] + q[3] / 2;
    if (*(u32 *)e == 0xaf8a48) return cy < H / 2 ? 0 : 2;
    if (q[2] >= 200 && abs(cx - W / 2) < W / 10) return 4;
    return (cx >= W / 2) + (cy >= H / 2 && q[1] >= H / 4) * 2;
}
static void ui_curseur_ancre(void)
{
    ui_A[5][0] = so_x + .5f;
    ui_A[5][1] = so_y + .5f;
    if (so_ui) {
        ui_B[5][0] = so_gx;
        ui_B[5][1] = so_gy;
    } else {
        ui_B[5][0] = so_x + .5f;
        ui_B[5][1] = so_y + .5f;
    }
    memcpy(ui_A[8], ui_A[5], sizeof ui_A[8]);
    memcpy(ui_B[8], ui_B[5], sizeof ui_B[8]);
}
/* tooltip: its distance to the cursor follows the cursor size, without leaving the screen */
static float bu_dy;
static void ui_bulle(void)
{
    int *b = ui_b[8];
    bu_dy = 0;
    if (b[2] <= b[0]) return;
    float y = ui_B[8][1], e = cu_s - ui_s;
    if (b[1] > so_y) {
        bu_dy = (b[1] - so_y) * e;
        float m = H - (y + (b[3] - so_y) * ui_s);
        if (bu_dy > 0 && bu_dy > m) bu_dy = m > 0 ? m : 0;
    } else if (b[3] < so_y) {
        bu_dy = (b[3] - so_y) * e;
        float m = -(y + (b[1] - so_y) * ui_s);
        if (bu_dy < 0 && bu_dy < m) bu_dy = m < 0 ? m : 0;
    }
    bu_dy = floorf(bu_dy + .5f);
    ui_B[8][1] += bu_dy;
}
static void ui_zone5(int *q)
{
    q[0] = so_x - 330;
    q[1] = so_y - 170;
    q[2] = so_x + 330;
    q[3] = so_y + 170;
    ui_borne(q);
}
/* cursor, held item and tooltip: drawn on black then on white, the difference gives the real transparency (edges, shadow). Blended with the
 * scenery they would keep the colours of the previous place when the other thread moves them. ui_m=2: colour and opacity in cu_rg */
static u32 *cu_r[2];
static int cu_trait(int k5, u32 f, u32 ecx, u32 *args, int na, int *q)
{
    static u16 fo[3][660 * 340];
    int pas, n = q[2] - q[0], h = q[3] - q[1];
    u16 *o;
    if (n * h > 660 * 340 || !(o = ui_verrou(&pas))) return 0;
    u32 **pr = &cu_r[k5 == 8];
    if (!*pr) *pr = calloc(IMG, 4);
    u32 *cu_rg = *pr;
    for (int y = 0; y < h; y++) memcpy(fo[0] + y * n, o + (q[1] + y) * pas + q[0], n * 2);
    ui_libere();
    for (int t = 0; t < 2; t++) {
        if (!(o = ui_verrou(&pas))) return 0;
        for (int y = 0; y < h; y++) memset(o + (q[1] + y) * pas + q[0], t ? 255 : 0, n * 2);
        ui_libere();
        appel(f, ecx, args, na);
        if (!(o = ui_verrou(&pas))) return 0;
        for (int y = 0; y < h; y++) {
            u16 *l = o + (q[1] + y) * pas + q[0];
            memcpy(fo[1 + t] + y * n, l, n * 2);
            memcpy(l, fo[0] + y * n, n * 2);
        }
        ui_libere();
    }
    int *b = ui_b[k5];
    for (int y = 0; y < h; y++)
        for (int x = 0; x < n; x++) {
            u32 N = fo[1][y * n + x], B = fo[2][y * n + x];
            if (N == 0 && B == 0xffff) continue;
            int X = q[0] + x, Y = q[1] + y, i = Y * W + X;
            int al = 255 - (((int)((B >> 5) & 63) - (int)((N >> 5) & 63)) * 255 + 31) / 63;
            if (N == B || al > 255) al = 255;
            if (al < 5) continue;
            int c[3] = {((N >> 11) * 255 + 15) / 31, (((N >> 5) & 63) * 255 + 31) / 63, ((N & 31) * 255 + 15) / 31};
            if (al < 255) {
                int a0 = 0, v[3] = {0, 0, 0};
                if (ui_m[k5][i] == 2) {
                    u32 g = cu_rg[i];
                    a0 = g >> 24;
                    for (int k = 0; k < 3; k++) v[k] = (g >> (8 * k) & 255) * a0 / 255;
                } else if (ui_m[k5][i]) {
                    u32 g = ui_p[k5][i];
                    a0 = 255;
                    v[0] = ((g >> 11) * 255 + 15) / 31;
                    v[1] = (((g >> 5) & 63) * 255 + 31) / 63;
                    v[2] = ((g & 31) * 255 + 15) / 31;
                }
                for (int k = 0; k < 3; k++) c[k] += v[k] * (255 - al) / 255;
                al += a0 * (255 - al) / 255;
                for (int k = 0; k < 3; k++) {
                    c[k] = (c[k] * 255 + al / 2) / al;
                    if (c[k] > 255) c[k] = 255;
                }
            }
            cu_rg[i] = (u32)al << 24 | c[2] << 16 | c[1] << 8 | c[0];
            ui_m[k5][i] = 2;
            if (X < b[0]) b[0] = X;
            if (Y < b[1]) b[1] = Y;
            if (X >= b[2]) b[2] = X + 1;
            if (Y >= b[3]) b[3] = Y + 1;
        }
    return 1;
}
u32 tr_ui, tr_cur;
static void lu_cercle(u32 cible);
u32 __cdecl c_ui(u32 *a, u32 ecx)
{
    if (a[0] != 0x51c85d) return 0;
    if (!ui_sc || !actif || !rc || GetCurrentThreadId() != tid || !ui_act() || W > 3840 || H > 2160 || !plein(a[1])) {
        if (GetCurrentThreadId() == tid) ui_eteint();
        return 0;
    }
    u32 rac = *(u32 *)(ecx + 4);
    if (!ok((void *)rac, 0x68) || *(u32 *)rac != 0xae905c || !ok((void *)*(u32 *)(rac + 0x50), 12)) {
        ui_eteint();
        return 0;
    }
    if (uion != 1)
        for (int k = 0; k < NCA; k++) {
            memset(ui_m[k], 0, W * H);
            memset(ui_mq[k], 0, W * H);
            ui_b[k][2] = ui_bq[k][2] = 0;
        }
    ui_t = *(u32 *)a[1];
    ui_s = ui_fac(op_ui);
    cu_s = ui_fac(op_cu);
    for (int k = 0; k < NCA; k++) ui_vide(k);
    for (int k = 0; k < 4; k++) {
        ui_A[k][0] = ui_B[k][0] = (k & 1) ? W : 0;
        ui_A[k][1] = ui_B[k][1] = (k & 2) ? H : 0;
    }
    ui_A[4][0] = ui_B[4][0] = W / 2;
    ui_A[4][1] = ui_B[4][1] = H / 2;
    for (int k = 6; k < 8; k++) ui_A[k][0] = ui_B[k][0] = ui_A[k][1] = ui_B[k][1] = 0;
    uion = 1;
    ui_vu = 1;
    static Zone nz[80];
    int n = 0, pris = 0, nd = 0, dec[8][4];
    ju_on = ju_hd = ju_vu = 0;
    LARGE_INTEGER t0;
    ++*(int *)(rac + 0x5c);
    u32 fin = rac + 0x4c;
    for (u32 p = *(u32 *)(rac + 0x50); p != fin && ok((void *)p, 12); p = *(u32 *)(p + 4)) {
        u32 e = *(u32 *)(p + 8);
        u32 f = *(u32 *)(*(u32 *)e + 8);
        if (*(u32 *)e == 0xaeb90c) { /* scenery view; one that covers another is the small camera */
            int *r = (int *)(e + 0x34), q[4] = {r[0], r[1], r[0] + r[2], r[1] + r[3]}, sur = 0;
            for (int i = 0; i < nd; i++)
                sur |= q[0] < dec[i][2] - 4 && q[2] > dec[i][0] + 4 && q[1] < dec[i][3] - 4 && q[3] > dec[i][1] + 4;
            if (!sur || !ui_borne(q) || (!pris && (QueryPerformanceCounter(&t0), !ui_scene()))) {
                if (nd < 8) memcpy(dec[nd++], q, 16);
                appel(f, e, a + 1, 1);
                continue;
            }
            pris = 1;
            ui_A[7][0] = q[0];
            ui_A[7][1] = q[1];
            ui_B[7][0] = floorf(q[0] * ui_s + .5f);
            ui_B[7][1] = floorf(q[1] * ui_s + .5f);
            u32 *j = *(u32 **)(e + 0xc8);
            ju_on = ok(j, 16) && j[3];
            ju_hd = ju_on && on_fin;
            ui_cur = 7;
            appel(f, e, a + 1, 1);
            ui_cur = -1;
            ui_prend(7, q);
            if (n < 80) {
                Zone z = {7, q[0], q[1], q[2] - q[0], q[3] - q[1]};
                nz[n++] = z;
            }
            continue;
        }
        if (!pris) {
            QueryPerformanceCounter(&t0);
            if (!ui_scene()) {
                appel(f, e, a + 1, 1);
                continue;
            }
            pris = 1;
        }
        int *r = (int *)(e + 0x34), k = ui_ancre(e), q[4] = {r[0] - MARGE, r[1] - MARGE, r[0] + r[2] + MARGE, r[1] + r[3] + MARGE};
        if (r[2] <= 0 || r[3] <= 0 || !ui_borne(q) || !ui_pose(k, q)) {
            appel(f, e, a + 1, 1);
            continue;
        }
        ui_cur = k;
        appel(f, e, a + 1, 1);
        ui_cur = -1;
        ui_recolte(k, q);
        if (n < 80) {
            Zone z = {k, r[0], r[1], r[2], r[3]};
            nz[n++] = z;
        }
    }
    {
        LARGE_INTEGER t1;
        QueryPerformanceCounter(&t1);
        ui_ms += t1.QuadPart - t0.QuadPart;
    }
    --*(int *)(rac + 0x5c);
    memcpy(ui_z, nz, n * sizeof(Zone));
    ui_nz = n;
    /* tooltip, drawn by the same function after the elements */
    int q[4];
    ui_curseur_ancre();
    ui_zone5(q);
    *(u32 *)(ecx + 4) = 0;
    if (!*(u32 *)(ecx + 0x18) || q[2] <= q[0] || q[3] <= q[1] || !cu_trait(8, tr_ui, ecx, a + 1, 1, q)) appel(tr_ui, ecx, a + 1, 1);
    ui_bulle();
    lu_cercle(a[1]);
    *(u32 *)(ecx + 4) = rac;
    return 1;
}
__asm__(".globl _h_ui\n_h_ui:\n pushal\n leal 32(%esp),%eax\n pushl %ecx\n pushl %eax\n call _c_ui\n addl $8,%esp\n testl %eax,%eax\n "
        "popal\n jnz 1f\n jmp *_tr_ui\n1: ret $4\n");
extern void h_ui(void);
/* menus and 640x480: the interface stays in the picture, only the cursor is taken out (uion=2) */
static int cu_vu;
static int cur_menu(u32 *a, u32 ecx)
{
    if (!ui_sc || !actif || !rc || GetCurrentThreadId() != tid || W > 640 || !ok((void *)a[1], 20)) return 0;
    ui_t = *(u32 *)a[1];
    int q[4] = {so_x - 110, so_y - 110, so_x + 110, so_y + 110};
    if (!ui_borne(q)) return 0;
    if (uion != 2) {
        for (int k = 0; k < NCA; k++) {
            memset(ui_m[k], 0, W * H);
            memset(ui_mq[k], 0, W * H);
            ui_b[k][0] = ui_bq[k][0] = W;
            ui_b[k][1] = ui_bq[k][1] = H;
            ui_b[k][2] = ui_b[k][3] = ui_bq[k][2] = ui_bq[k][3] = 0;
        }
        uion = 2;
        ui_nz = 0;
    }
    ui_s = cu_s = 1;
    ca_ok = 0;
    so_ui = 0;
    ui_curseur_ancre();
    ui_vide(5);
    if (!cu_trait(5, tr_cur, ecx, a + 1, 1, q)) return 0;
    cu_vu = 1;
    return 1;
}
u32 __cdecl c_cur(u32 *a, u32 ecx)
{
    if (W <= 640) return cur_menu(a, ecx);
    if (uion != 1 || !actif || GetCurrentThreadId() != tid || !ui_act()) return 0;
    int q[4] = {so_x - 110, so_y - 110, so_x + 110, so_y + 110};
    if (!ui_borne(q)) return 0;
    if (!ui_vu) {
        ui_vide(5);
        ui_vide(8);
    }
    return cu_trait(5, tr_cur, ecx, a + 1, 1, q);
}
__asm__(".globl _h_cur\n_h_cur:\n pushal\n leal 32(%esp),%eax\n pushl %ecx\n pushl %eax\n call _c_cur\n addl $8,%esp\n testl %eax,%eax\n "
        "popal\n jnz 1f\n jmp *_tr_cur\n1: ret $4\n");
extern void h_cur(void);
/* notebook (objectives, help, map): 0x52AB20(target), sprite at +8, position at +0xc; the game draws it right after the interface, top left
 */
u32 tr_carnet;
u32 __cdecl c_carnet(u32 *a, u32 ecx)
{
    u32 *im;
    if (!uion || !ui_vu || !actif || GetCurrentThreadId() != tid || !ui_act() || !ok((void *)ecx, 0x70) || !(im = *(u32 **)(ecx + 8)) ||
        !ok(im, 40) || !plein(a[1]))
        return 0;
    int x = *(int *)(ecx + 0xc), y = *(int *)(ecx + 0x10), w = im[1], h = im[2],
        q[4] = {x - MARGE, y - MARGE, x + w + MARGE, y + h + MARGE};
    if (w <= 0 || h <= 0 || !ui_borne(q) || !ui_scene() || !ui_pose(6, q)) return 0;
    ui_cur = 6;
    appel(tr_carnet, ecx, a + 1, 1);
    ui_cur = -1;
    ui_recolte(6, q);
    if (ui_nz < 80) {
        Zone z = {6, x, y, w, h};
        ui_z[ui_nz++] = z;
    }
    return 1;
}
__asm__(".globl _h_carnet\n_h_carnet:\n pushal\n leal 32(%esp),%eax\n pushl %ecx\n pushl %eax\n call _c_carnet\n addl $8,%esp\n testl "
        "%eax,%eax\n popal\n jnz 1f\n jmp *_tr_carnet\n1: ret $4\n");
extern void h_carnet(void);
/* multiplayer messages (waiting for the other players, pause, quick save) and chat, drawn after the interface: 0x474710(output); each
 * centred message is a frame and its text, 0x474A50(output,key), frame at +0x7c */
u32 tr_msg, tr_mess;
static u32 mktramp(u32 a, int n);
static void jmp(u32 a, void *to, int n);
u32 __cdecl c_mess(u32 *a, u32 ecx)
{
    if (!uion || W <= 640 || ui_cur >= 0 || !actif || GetCurrentThreadId() != tid || !ui_act() || !ok((void *)ecx, 0x80) || !plein(a[1]))
        return 0;
    u32 *im = *(u32 **)(ecx + 0x7c);
    int w = 400, h = 100;
    if (im && ok(im, 40)) w = im[1], h = im[2];
    int q[4] = {W / 2 - w / 2 - MARGE, H / 2 - h / 2 - MARGE, W / 2 + w / 2 + MARGE, H / 2 + h / 2 + MARGE};
    if (w <= 0 || h <= 0 || !ui_borne(q) || !ui_scene() || !ui_pose(4, q)) return 0;
    ui_cur = 4;
    appel(tr_mess, ecx, a + 1, 2);
    ui_cur = -1;
    ui_recolte(4, q);
    return 1;
}
u32 __cdecl c_msg(u32 *a, u32 ecx)
{
    u8 *o = (u8 *)ecx;
    if (TEST && ok(o, 0x82c)) {
        static int k;
        int w = GetFileAttributesA("ATTENTE") != ~0u;
        if (w || k) o[0x56] = w;
        k = w;
    }
    if (!uion || W <= 640 || !actif || GetCurrentThreadId() != tid || !ui_act() || !ok(o, 0x82c) || !plein(a[1])) return 0;
    if (!o[0x59] && !o[0x5a] && !o[0x810]) return 0;
    static const int fc[3] = {0x59, 0x5a, 0x810}, fm[5] = {0x54, 0x55, 0x56, 0x58, 0x68};
    u8 c[3], m[5];
    for (int i = 0; i < 3; i++) c[i] = o[fc[i]], o[fc[i]] = 0;
    appel(tr_msg, ecx, a + 1, 1);
    for (int i = 0; i < 3; i++) o[fc[i]] = c[i];
    for (int i = 0; i < 5; i++) m[i] = o[fm[i]], o[fm[i]] = 0;
    int q[4] = {0, 200, 760, 520}, k = ui_borne(q) && ui_scene() && ui_pose(0, q); /* chat, placed for 640x480 */
    if (k) ui_cur = 0;
    appel(tr_msg, ecx, a + 1, 1);
    if (k) {
        ui_cur = -1;
        ui_recolte(0, q);
    }
    for (int i = 0; i < 5; i++) o[fm[i]] = m[i];
    return 1;
}
__asm__(".globl _h_mess\n_h_mess:\n pushal\n leal 32(%esp),%eax\n pushl %ecx\n pushl %eax\n call _c_mess\n addl $8,%esp\n testl "
        "%eax,%eax\n popal\n jnz 1f\n jmp *_tr_mess\n1: ret $8\n"
        ".globl _h_msg\n_h_msg:\n pushal\n leal 32(%esp),%eax\n pushl %ecx\n pushl %eax\n call _c_msg\n addl $8,%esp\n testl "
        "%eax,%eax\n popal\n jnz 1f\n jmp *_tr_msg\n1: ret $4\n");
extern void h_mess(void), h_msg(void);
static void msg_pose(void)
{
    static const u8 v[6] = {0x83, 0xec, 0x10, 0x53, 0x56, 0x8b}, w[6] = {0x83, 0xec, 0x14, 0x53, 0x8b, 0xd9};
    if (memcmp((void *)0x474710, v, 6) || memcmp((void *)0x474a50, w, 6)) {
        L("messages: unexpected code, left as is\n");
        return;
    }
    tr_msg = mktramp(0x474710, 5);
    jmp(0x474710, h_msg, 5);
    tr_mess = mktramp(0x474a50, 6);
    jmp(0x474a50, h_mess, 6);
}
/* item held in the inventory: drawn after the interface, next to the cursor, so with the tooltips: it follows the mouse */
int c_objet(u32 *a, u32 ecx)
{
    if (!uion || !ui_vu || !actif || GetCurrentThreadId() != tid || !ui_act()) return 0;
    int q[4] = {so_x - 140, so_y - 140, so_x + 140, so_y + 140};
    ui_B[8][1] -= bu_dy;
    bu_dy = 0; /* the item stays against the cursor */
    return ui_borne(q) && cu_trait(8, tr_plat, ecx, a + 1, 10, q);
}
/* mouse: position on screen (game coordinates) -> position to give to the game */
static int pa_hd(void);
static void pa_cadre(float *x, float *f);
static void souris(float gx, float gy, int *x, int *y)
{
    int px = (int)floorf(gx), py = (int)floorf(gy), t = 0;
    if (pa_hd()) {
        float x0, f;
        pa_cadre(&x0, &f);
        px = (int)floorf((gx - x0) / f);
        py = (int)floorf(gy / f);
        px = px < 0 ? 0 : px > 639 ? 639 : px;
        py = py < 0 ? 0 : py > 479 ? 479 : py;
        t = 1;
    } else if (uion && ui_act() && actif) {
        int bas = ((GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON)) & 0x8000) != 0;
        if (!bas) so_pris = 0;
        if (so_pris != 1)
            for (int i = ui_nz - 1; i >= 0 && !t; i--) {
                Zone *z = &ui_z[i];
                float a = ui_A[z->k][0] + (gx - ui_B[z->k][0]) / ui_e(z->k), b = ui_A[z->k][1] + (gy - ui_B[z->k][1]) / ui_e(z->k);
                if (a >= z->x && b >= z->y && a < z->x + z->w && b < z->y + z->h) {
                    t = 1;
                    px = (int)floorf(a);
                    py = (int)floorf(b);
                }
            }
        if (bas && !so_pris) so_pris = t ? 2 : 1;
    }
    px = px < 0 ? 0 : px >= W ? W - 1 : px;
    py = py < 0 ? 0 : py >= H ? H - 1 : py;
    so_gx = gx;
    so_gy = gy;
    so_ui = t;
    so_x = px;
    so_y = py;
    *x = px;
    *y = py;
}
/* element under the mouse: outside the enlarged interface it is the scenery, even where the original interface was */
static u32 ui_pick0;
static u32 __thiscall ui_pick(u32 self, int x, int y)
{
    if (uion && !so_ui && ui_act() && ok((void *)self, 0x68)) {
        u32 fin = self + 0x4c;
        for (u32 p = *(u32 *)(self + 0x50); p != fin && ok((void *)p, 12); p = *(u32 *)(p + 4)) {
            u32 e = *(u32 *)(p + 8);
            if (ok((void *)e, 0x44) && *(u32 *)e == 0xaeb90c) {
                int *q = (int *)(e + 0x34);
                if (x >= q[0] && y >= q[1] && x < q[0] + q[2] && y < q[1] + q[3]) return e;
            }
        }
    }
    return ((u32(__thiscall *)(u32, int, int))ui_pick0)(self, x, y);
}
static u32 mktramp(u32 a, int n)
{
    u8 *p = VirtualAlloc(0, 64, 0x3000, 0x40);
    memcpy(p, (void *)a, n);
    p[n] = 0xe9;
    *(u32 *)(p + n + 1) = a + n - ((u32)p + n + 5);
    return (u32)p;
}
static void jmp(u32 a, void *to, int n)
{
    DWORD o;
    VirtualProtect((void *)a, n, 0x40, &o);
    *(u8 *)a = 0xe9;
    *(u32 *)(a + 1) = (u32)to - (a + 5);
    for (int i = 5; i < n; i++) ((u8 *)a)[i] = 0x90;
    VirtualProtect((void *)a, n, o, &o);
}
/* ================= display ================= */
static void geometrie(void)
{
    DW = GetSystemMetrics(SM_CXSCREEN);
    DH = GetSystemMetrics(SM_CYSCREEN);
    if (DW * H > DH * W) {
        ah = DH;
        aw = DH * W / H;
    } else {
        aw = DW;
        ah = DW * H / W;
    }
    vx = (DW - aw) / 2;
    vy = (DH - ah) / 2;
    vw = aw;
    vh = ah;
}
static WNDPROC wpo;
static HWND wph;
/* wheel: continuous zoom, set directly through 0x5258F0 (the function the game's animation calls every frame). A notch moves the target,
 * the zoom slides to it; no step, no wait. The zoom keys keep their animation. Middle click: same as Alt (CURSOR_CAMARA) */
static float mo_d;
static DWORD mo_t;
static u32 tr_act, tr_tab;
static DWORD mo_lu;
/* original field of view: 640x480, so 960x540 in 16:9 (like the interface). The game opens every view at zoom 1 whatever the resolution; it
 * is set back to this field at the start of a mission and at each move to another place. When a zoom is set, the game itself keeps the view
 * inside the map */
static float zo_max = 4;
static int ci_by;
static float ci_F = 1; /* cutscene playing (see below), height of a black bar, enlargement */
static float zo_de(int w, int h) { return w * 3 == h * 4 ? h / 480.f : h / 540.f; }
static float zo_base(void) { return zo_de(W, H); }
/* limit: the game only checks the map edges below zoom 1 (it relied on a 640x480 screen). Done here for every zoom; in a room there is no
 * edge: stop at twice the original field. view+0xc4: camera; +0x28 kind of bounds (1: map of +0x2c x +0x30 pixels, 2: outline, 3: room) */
u32 tr_pz;
static float mo_mis;
static float zo_borne(u32 v, float z)
{
    u32 c = *(u32 *)(v + 0xc4);
    if (W <= 640 || (ci && z >= ci_F) || !ok((void *)c, 0x48)) return z;
    int *e = (int *)c;
    float m = 0;
    if (e[10] == 1 && e[11] > 0 && e[12] > 0) {
        m = (float)e[5] / e[11];
        if ((float)e[6] / e[12] > m) m = (float)e[6] / e[12];
        m *= 1.0005f;
    } else if (e[10] == 3 || *(u8 *)(v + 0x12d) || !*(u8 *)(v + 0x128))
        m = zo_de(e[5], e[6]) / 2;
    if (m > 1 && e[5] <= 640) m = 1;
    if (z < m) {
        z = m;
        mo_mis = z;
    }
    return z;
}
/* ---- in-mission cutscenes (state 10, object [0xb58488]+0x98). The game switched to 640x480 and showed only a 640x240 strip. The game
 * resolution is kept: full screen view, same centre, scene zooms multiplied by width/640, black bars on top and bottom: same framing.
 * Slides and videos (scene without a map) stay in 640x480, their real size */
static u32 __attribute__((thiscall)) h_pz(u32 v, float z)
{
    int d = GetCurrentThreadId() == tid;
    if (d) z = zo_borne(v, z);
    u32 a;
    memcpy(&a, &z, 4);
    u32 rr = cs(tr_pz, v, a);
    if (d && z == mo_mis) mo_mis = *(float *)(*(u32 *)(v + 0xc4) + 0x10);
    return rr;
}
/* steps of the + and - keys: 4 above 1, including the original field */
static void zo_paliers(void)
{
    float *p = (float *)0xb2462c, b = zo_base();
    if (*(int *)0xb24654 != 10 || p[4] != 1 || W <= 640) return;
    float n[4] = {4, 2.8f, 2, 1.4f};
    if (b > 2.01f) {
        n[0] = b * 2;
        n[1] = b * 1.4f;
        n[2] = b;
        n[3] = sqrtf(b);
    } else if (b < 1.99f && b > 1.01f)
        n[3] = b;
    memcpy(p, n, 16);
}
static void zo_lim(float m)
{
    zo_max = m;
    static const u32 im[2] = {0x6340b5, 0x634105};
    for (int i = 0; i < 2; i++) {
        DWORD o;
        if (*(u16 *)im[i] != 0x04c7) continue;
        VirtualProtect((void *)(im[i] + 3), 4, PAGE_EXECUTE_READWRITE, &o);
        *(float *)(im[i] + 3) = zo_max;
        VirtualProtect((void *)(im[i] + 3), 4, o, &o);
    }
    static const u32 l[] = {0x633d87, 0x633d96, 0x633de3, 0x633df2, 0x6340a4, 0x6340f4,
                            0x634160, 0x6341b9, 0x6347f8, 0x634807, 0x634838, 0x634847};
    for (int i = 0; i < 12; i++)
        if (*(u32 *)(l[i] + 2) == 0xaebf90) vp((void *)(l[i] + 2), &zo_max);
}
static void zo_haut(int w, int h)
{
    float b = zo_de(w, h);
    zo_lim(b > 2 ? b * 2 : 4);
}
/* the starting zoom is given to the game before it places the view: at zoom 1 it would first fit it in the map and lose sight of the
 * character */
static u32 tr_lieu, tr_taille;
static u32 __attribute__((thiscall)) h_lieu(u32 v, int n, u32 p, u32 e, u32 x, u32 y, float z, u32 f, u32 g)
{
    u32 de = (u32)__builtin_return_address(0);
    if (ci && z > 0 && (de == 0x8f48d3 || de == 0x8f494e))
        z *= ci_F; /* zoom written in the scene, meant for a width of 640 */
    else if (W > 640 && (z == -1.f || z == 1.f)) {
        float b = ci ? ci_F : zo_base(), q = 1; /* also applies to the small camera */
        if (z < 0) {
            u32 t = *(u32 *)0xb64a28;
            t = t ? *(u32 *)(t + 0x79c) : 0;
            if (t && n >= 0 && n < *(int *)(t + 8) && *(u32 *)(t + 4)) q = *(float *)(*(u32 *)(t + 4) + n * 0x288 + 0x118);
            if (!(q > .2f && q < 4)) q = 1;
        }
        if (b > 1) z = b * q;
    }
    return ((u32(__attribute__((thiscall)) *)(u32, int, u32, u32, u32, u32, float, u32, u32))tr_lieu)(v, n, p, e, x, y, z, f, g);
}
/* resolution change, or switch from the cutscene (640 wide) to the game: field of view and centre are kept. Other sizes (small camera,
 * split views) are left alone */
static int zo_ecran(int w, int h)
{
    if (w == 640) return h > 0 && h <= 480;
    for (int i = 1; i < 7; i++)
        if (res_l[i] == w && res_h[i] == h) return 1;
    return 0;
}
static void __attribute__((thiscall)) h_taille(u32 c)
{
    int *e = (int *)c, ow = e[5], oh = e[6];
    ((void(__attribute__((thiscall)) *)(u32))tr_taille)(c);
    if (ci || !*(u32 *)(c + 0x24) || ow == e[5] || !zo_ecran(e[5], e[6])) return;
    float *z = (float *)(c + 0x10), b = e[5] == 640 ? 1 : zo_de(e[5], e[6]);
    if (!zo_ecran(ow, oh)) {
        if (*z == 1.f) *z = b;
        return;
    }
    float a = ow == 640 ? 1 : zo_de(ow, oh);
    if (b > a && *z >= b * .9f && *z > a * 2) return; /* already at the scale of the new size */
    *z *= b / a;
}
/* safety net: game saved in another resolution, zoom now too small to fill the screen */
static int zo_vue(u32 v, u32 c, float z)
{
    static u32 l;
    static int n;
    u32 d = *(u32 *)(v + 0xdc);
    if (d != l) {
        l = d;
        n = 0;
    }
    if (!d || W <= 640 || n++ < 3) return 0;
    float m = zo_borne(v, z);
    if (!(m > z * 1.001f)) return 0;
    u32 a;
    memcpy(&a, &m, 4);
    *(u8 *)(v + 0x179) = 1;
    cs(0x5258f0, v, a);
    mo_mis = *(float *)(c + 0x10);
    return 1;
}
/* zoom_to_cursor: when it changes the zoom, 0x5258F0 gives the camera (0x633D40) the map point to put in the middle of the view. During the
 * wheel zoom it gets another one, so that the point under the mouse does not move */
static int zo_cur, zo_mol;
static void __attribute__((thiscall)) zo_centre(u32 c, float *pt, float z, u32 f)
{
    float q[2] = {pt[0], pt[1]}, a = *(float *)(c + 0x10), n = z > zo_max ? zo_max : z;
    if (zo_mol && a > 0 && n > 0) {
        int *e = (int *)c, *r = (int *)(*(u32 *)(c + 0x24) + 0x34);
        float x = (so_ui ? so_gx : so_x + .5f) - r[0], y = (so_ui ? so_gy : so_y + .5f) - r[1];
        if (x >= 0 && y >= 0 && x <= e[5] && y <= e[6]) {
            q[0] = ((float *)c)[2] + x / a - (x - e[5] / 2) / n;
            q[1] = ((float *)c)[3] + y / a - (y - e[6] / 2) / n;
        }
    }
    ((void(__attribute__((thiscall)) *)(u32, float *, float, u32))0x633d40)(c, q, z, f);
}
static void mo_image(void)
{
    static int va, reste, depuis = 99;
    static float but, ryt = 3;
    mo_lu = GetTickCount();
    if (depuis < 99) depuis++;
    if (mo_d && mo_lu - mo_t > 300) mo_d = 0;
    u32 g = *(u32 *)0xb5a650, x = g && ok((void *)(g + 0x1c), 4) ? *(u32 *)(g + 0x1c) : 0,
        v = x && ok((void *)(x + 0x24), 4) ? *(u32 *)(x + 0x24) : 0, c = v && ok((void *)v, 0x140) ? *(u32 *)(v + 0xc4) : 0;
    if (!c || !ok((void *)c, 0x20) || *(u8 *)(g + 0x598)) {
        mo_d = 0;
        va = 0;
        return;
    } /* 0x598: cutscene playing, the view belongs to the scene */
    if (*(u32 *)(v + 0xcc) || *(u32 *)(v + 0xd0)) {
        mo_d = 0;
        va = 0;
        return;
    } /* game animation running (keys) */
    int dehors = !*(u8 *)(v + 0x12d) && *(u8 *)(v + 0x128), nn = *(int *)0xb24654;
    float z = *(float *)(c + 0x10), *pal = (float *)0xb2462c;
    if (!(z > 0)) return;
    zo_paliers();
    if (zo_vue(v, c, z)) {
        if (!dehors) cs(0x5280b0, v, 1);
        mo_d = 0;
        va = 0;
        return;
    }
    if (va && fabsf(z - mo_mis) > z * 1e-4f) va = 0; /* zoom changed by something else */
    if (mo_d) {
        if (!va) but = z;
        va = 1;
        but *= (float)exp(mo_d * log(1.07));
        mo_d = 0;
        if (depuis > 12)
            ryt = 3;
        else
            ryt += ((float)depuis - ryt) * .35f;
        reste = (int)(ryt + 1.9f);
        if (reste < 3) reste = 3;
        if (reste > 8) reste = 8;
        depuis = 0; /* constant speed, matched to the pace of the notches: the next one arrives before the stop */
        if (dehors && nn > 0) {
            float a = 1e9f, b = 0;
            for (int i = 0; i < nn; i++) {
                u32 q = i - 4;
                if (*(u32 *)(v + 0xdc) && !(cs(0x90d0b0, *(u32 *)(v + 0xdc), q) & 0xff)) continue;
                if (pal[i] < a) a = pal[i];
                if (pal[i] > b) b = pal[i];
            }
            if (b > 0) {
                if (b < zo_max) b = zo_max;
                if (but < a) but = a;
                if (but > b) but = b;
            }
        }
    }
    if (!va) return;
    float fin = but;
    if (dehors)
        for (int i = 0; i < nn; i++)
            if (fabsf(but / pal[i] - 1) < .025f) fin = pal[i]; /* snapped to the game's steps, which look sharper */
    float e = (float)log(fin / z), n = fin;
    int bout = reste <= 1 && fabsf(e) <= .4f;
    if (!bout) {
        if (reste > 1) e /= reste--;
        if (e > .4f) e = .4f;
        if (e < -.4f) e = -.4f;
        n = z * (float)exp(e);
    }
    *(u8 *)(v + 0x179) = bout;
    u32 a;
    memcpy(&a, &n, 4);
    zo_mol = zo_cur && !(*(u8 *)(v + 0x210) & 15); /* not when the view follows someone */
    cs(0x5258f0, v, a);
    zo_mol = 0;
    if (!dehors) cs(0x5280b0, v, 1);
    mo_mis = *(float *)(c + 0x10);
    if (bout)
        va = 0;
    else if (mo_mis == z) {
        va = 0;
        *(u8 *)(v + 0x179) = 1;
    } /* limit reached */
}
/* 0x5ED260: index of the step with this exact value, otherwise -1 (the game then snaps to the step above); the value set by the wheel is
 * accepted as is */
static int __cdecl palier(float z)
{
    if (!ci) zo_paliers();
    int n = *(int *)0xb24654;
    for (int i = 0; i < n; i++)
        if (((float *)0xb2462c)[i] == z) return i;
    return z == mo_mis ? 0 : -1;
}
static u8 __attribute__((thiscall)) h_act(u32 self, int a)
{
    u32 de = (u32)__builtin_return_address(0);
    if (a == 2 && de == 0x515cab) mo_image();
    return (u8)cs(tr_act, self, a);
}

/* ================= sniper scope ================= 0x452B40(view): lens (scenery distorted by a displacement table) then ring, 1:1 and
 * under the interface. Here the ring goes to the cursor layer and the lens is done again on the final picture, at cursor size */
static int lu_dem, lu_on, lu_img, lu_w, lu_h;
static float *lu_d;
u32 tr_lun;
/* displacement table of a lens of the game, smoothed: for each point x, y, 1, inside or not. n: 4 scope, 8 binoculars */
static float *lu_lit(u32 g, int n, int *pw, int *ph)
{
    u32 a = *(u32 *)(g + 0xb0);
    if (!ok((void *)a, 16)) return 0;
    a = *(u32 *)(a + n);
    if (!ok((void *)a, 16)) return 0;
    u32 *im = (u32 *)*(u32 *)(a + 4);
    if (!ok(im, 0x28)) return 0;
    int w = im[1], h = im[2];
    u32 *li = (u32 *)im[7];
    if (w < 8 || h < 8 || w > 256 || h > 256 || !ok(li, h * 4)) return 0;
    float *d = calloc(w * h, 16), *e = calloc(w * h, 16);
    for (int y = 0; y < h; y++) {
        u16 *l = (u16 *)(li[y] + im[9]);
        if (!ok(l, w * 2)) {
            free(d);
            free(e);
            return 0;
        }
        for (int x = 0; x < w; x++)
            if (l[x] && l[x] < w * h) {
                float *p = d + (y * w + x) * 4;
                p[0] = l[x] % w - x;
                p[1] = l[x] / w - y;
                p[2] = 1;
                p[3] = 1;
            }
    }
    /* the game rounds and alternates from one pixel to the next: averaged, and extended beyond the edge */
    for (int n = 0; n < 3; n++) {
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                float sx = 0, sy = 0, k = 0;
                for (int j = -1; j <= 1; j++)
                    for (int i = -1; i <= 1; i++) {
                        int X = x + i, Y = y + j;
                        if (X < 0 || Y < 0 || X >= w || Y >= h) continue;
                        float *p = d + (Y * w + X) * 4;
                        if (p[2] > 0) {
                            float q = (2 - abs(i)) * (2 - abs(j));
                            sx += p[0] * q;
                            sy += p[1] * q;
                            k += q;
                        }
                    }
                float *o = e + (y * w + x) * 4, *p = d + (y * w + x) * 4;
                o[3] = p[3];
                o[2] = k > 0;
                o[0] = k > 0 ? sx / k : 0;
                o[1] = k > 0 ? sy / k : 0;
            }
        float *t = d;
        d = e;
        e = t;
    }
    free(e);
    *pw = w;
    *ph = h;
    L("lens %dx%d\n", w, h);
    return d;
}
static int lu_table(u32 g)
{
    if (!lu_d) lu_d = lu_lit(g, 4, &lu_w, &lu_h);
    return lu_d != 0;
}
static u32 __attribute__((thiscall)) h_lun(u32 g, u32 vue)
{
    int id = *(int *)(g + 0xcc);
    if (id >= 0 && id < 0xca) {
        int t = *(int *)(0xb5a6fc + id * 36);
        if ((t == 1 || t == 2) && W > 640 && !ci && actif && uion == 1 && GetCurrentThreadId() == tid && ui_act() && lu_table(g)) {
            lu_dem = t;
            lu_img = *(int *)(0xb5a704 + id * 36);
            return 0;
        }
    }
    return cs(tr_lun, g, vue);
}
/* after the interface: the ring, in the cursor layer */
static void lu_cercle(u32 cible)
{
    lu_on = lu_dem;
    lu_dem = 0;
    if (!lu_on || !lu_img) return;
    u32 g = *(u32 *)0xb58488;
    int q[4] = {so_x - 110, so_y - 110, so_x + 110, so_y + 110};
    if (!ui_borne(q)) return;
    u32 a[10] = {
        *(u32 *)(g + 0x18) - *(u32 *)(cible + 4), *(u32 *)(g + 0x1c) - *(u32 *)(cible + 8), lu_img, 0, 0, 1, 0x20, 0, 0, 0x3f800000};
    cu_trait(5, 0x4325c0, cible, a, 10, q);
}
static u32 tr_cie, tr_cis, tr_cim, tr_mie, tr_mis, tr_mim;
u32 tr_vis;
static void ct0(u32 f, u32 s) { ((void(__attribute__((thiscall)) *)(u32))f)(s); }
static void ct2(u32 f, u32 s, u32 a, u32 b) { ((void(__attribute__((thiscall)) *)(u32, u32, u32))f)(s, a, b); }
static u32 __attribute__((thiscall)) ci_l(u32 g) { return ci ? res_l[op_res] : 640; }
static u32 __attribute__((thiscall)) ci_h(u32 g) { return ci ? res_h[op_res] : 480; }
/* zoom steps: the game snaps the view to them at each change of place; during the scene they follow its enlargement */
static float ci_pal[10];
static void ci_paliers(int on)
{
    static const float o[4] = {4, 2.8f, 2, 1.4f};
    float *p = (float *)0xb2462c;
    if (*(int *)0xb24654 != 10) return;
    if (on) {
        memcpy(ci_pal, p, 40);
        for (int i = 0; i < 10; i++) p[i] = (i < 4 ? o[i] : ci_pal[i]) * ci_F;
    } else
        memcpy(p, ci_pal, 40);
}
static u32 ci_vue(void)
{
    u32 g = *(u32 *)0xb5a650, x = g ? *(u32 *)(g + 0x1c) : 0, v = x && ok((void *)(x + 0x24), 4) ? *(u32 *)(x + 0x24) : 0;
    return v && ok((void *)v, 0x140) && ok((void *)*(u32 *)(v + 0xc4), 0x20) ? v : 0;
}
static void ci_cadre(void)
{
    u32 g = *(u32 *)0xb5a650, x = g ? *(u32 *)(g + 0x1c) : 0;
    int q[4] = {0, 0, res_l[op_res], res_h[op_res]};
    if (x) ((void(__attribute__((thiscall)) *)(u32, int, int, int *))0x515150)(x, 10, 1, q);
}
static void ci_entre(u32 s, u32 tr)
{
    ci = res_l[op_res] > 640 && *(u32 *)0xb5a650;
    if (ci) {
        ci_F = res_l[op_res] / 640.f;
        ci_by = (int)((res_h[op_res] - 240 * ci_F) / 2);
        zo_lim(ci_F * 4);
        ci_paliers(1);
    }
    ct0(tr, s);
    if (!ci) return;
    u32 v = ci_vue();
    if (v) {
        float z = *(float *)(*(u32 *)(v + 0xc4) + 0x10) / zo_base() * ci_F;
        u32 a;
        memcpy(&a, &z, 4);
        *(u8 *)(v + 0x179) = 1;
        cs(0x5258f0, v, a);
    }
    L("cutscene: %dx%d, zoom x%g, bars %d\n", W, H, ci_F, ci_by);
}
static void __attribute__((thiscall)) h_cie(u32 s) { ci_entre(s, tr_cie); }
static void __attribute__((thiscall)) h_mie(u32 s) { ci_entre(s, tr_mie); } /* multiplayer */
static void ci_sort(u32 s, u32 tr)
{
    if (ci) {
        ci = 0;
        ci_by = 0;
        ci_paliers(0);
        zo_haut(res_l[op_res], res_h[op_res]);
        zo_paliers();
    }
    ct0(tr, s);
}
static void __attribute__((thiscall)) h_cis(u32 s) { ci_sort(s, tr_cis); }
static void __attribute__((thiscall)) h_mis(u32 s) { ci_sort(s, tr_mis); }
/* after each step of the scene: it shows either the map (game resolution) or a ready-made picture (640x480) */
static void ci_suit(u32 s, u32 tr)
{
    ct0(tr, s);
    if (!ci) return;
    u32 c = *(u32 *)(s + 0xc);
    if (!c || !ok((void *)c, 4) || !*(u8 *)c) return;
    int l = *(u8 *)(c + 2) ? res_l[op_res] : 640, h = l == 640 ? 480 : res_h[op_res];
    if (l == W && h == H) return;
    ct2(0x474f60, s, l, h);
    if (l > 640) ci_cadre();
}
static void __attribute__((thiscall)) h_cim(u32 s) { ci_suit(s, tr_cim); }
static void __attribute__((thiscall)) h_mim(u32 s) { ci_suit(s, tr_mim); }
static void __attribute__((thiscall)) ci_format(u32 x, int m, int b, int *q)
{
    if (!ci || q[0] || q[2] != 640) {
        ((void(__attribute__((thiscall)) *)(u32, int, int, int *))0x515150)(x, m, b, q);
        return;
    }
    ci_by = (int)((res_h[op_res] - q[3] * ci_F) / 2);
    if (ci_by < 0) ci_by = 0;
    ci_cadre();
}
static float ci_z(float z) { return ci ? z * ci_F : z; }
static void __attribute__((thiscall)) ci_zoom(u32 v, float z)
{
    z = ci_z(z);
    u32 a;
    memcpy(&a, &z, 4);
    cs(0x5258f0, v, a);
}
static void __attribute__((thiscall)) ci_zoom2(u32 v, float z, float y)
{
    z = ci_z(z);
    y = ci_z(y);
    u32 a, b;
    memcpy(&a, &z, 4);
    memcpy(&b, &y, 4);
    ct2(0x5283e0, v, a, b);
}
/* face of the speaker (100x100, top left): enlarged like the rest, without leaving the bar */
static float ci_g(void)
{
    float g = ci_by / 120.f;
    return g < 1 ? 1 : g > ci_F ? ci_F : g;
}
u32 __cdecl c_vis(u32 *a, u32 ecx)
{
    if (a[0] != 0x8da9fc || !ci || !uion || !ui_vu || !actif || GetCurrentThreadId() != tid || !ui_act() || !plein(a[1])) return 0;
    int x = *(int *)(ecx + 0x34), y = *(int *)(ecx + 0x38), q[4] = {x - 60, y - 100, x + 120, y + 50};
    float s = ui_s;
    ui_s = ci_g();
    static u16 *sv_;
    int n = ci_by * W * 2;
    if (!sv_) sv_ = malloc(IMG * 2);
    int r = ui_borne(q) && ui_scene();
    if (r) { /* background of the face: the black bar, only added at display time */
        memcpy(sv_, ui_sc, n);
        memset(ui_sc, 0, n);
        r = ui_pose(6, q);
        memcpy(ui_sc, sv_, n);
    }
    if (r) {
        int n0 = nvu;
        ui_cur = 6;
        appel(tr_vis, ecx, a + 1, 1);
        ui_cur = -1;
        ui_recolte(6, q);
        if (nvu < n0) n0 = 0;
        for (int *b = ui_b[6]; n0 < nvu; n0++)
            if (vu[n0].ly == 6) { /* head rendered in 3D: no pixel in the layer, but it must cover its place */
                Vu *w = &vu[n0];
                if (w->bx < b[0]) b[0] = w->bx;
                if (w->by < b[1]) b[1] = w->by;
                if (w->bx + w->bw > b[2]) b[2] = w->bx + w->bw;
                if (w->by + w->bh > b[3]) b[3] = w->by + w->bh;
            }
    }
    ui_s = s;
    return r;
}
__asm__(".globl _h_vis\n_h_vis:\n pushal\n leal 32(%esp),%eax\n pushl %ecx\n pushl %eax\n call _c_vis\n addl $8,%esp\n testl %eax,%eax\n "
        "popal\n jnz 1f\n jmp *_tr_vis\n1: ret $4\n");
extern void h_vis(void);
static int ci_app(u32 a, u32 av, void *to, int fait)
{
    if (*(u8 *)a != 0xe8 || *(int *)(a + 1) + a + 5 != av) return 0;
    if (fait) {
        DWORD o;
        VirtualProtect((void *)a, 5, PAGE_EXECUTE_READWRITE, &o);
        *(u32 *)(a + 1) = (u32)to - (a + 5);
        VirtualProtect((void *)a, 5, o, &o);
    }
    return 1;
}
static void ci_pose(void)
{
    struct {
        u32 a, av;
        void *to;
    } t[] = {{0x45eb5a, 0x4ed060, ci_h},      {0x45eb66, 0x4ed050, ci_l},    {0x45e3ca, 0x4ed060, ci_h},    {0x45e3d6, 0x4ed050, ci_l},
             {0x8f50d9, 0x515150, ci_format}, {0x8f36be, 0x5258f0, ci_zoom}, {0x8f36b8, 0x5283e0, ci_zoom2}};
    for (int f = 0; f < 2; f++)
        for (int i = 0; i < 7; i++)
            if (!ci_app(t[i].a, t[i].av, t[i].to, f)) {
                L("cutscenes: unexpected code at %x, left as is\n", t[i].a);
                return;
            }
    tr_cie = mktramp(0x45eb50, 10);
    jmp(0x45eb50, h_cie, 10);
    tr_cis = mktramp(0x45ec90, 6);
    jmp(0x45ec90, h_cis, 6);
    tr_cim = mktramp(0x45e7b0, 6);
    jmp(0x45e7b0, h_cim, 6);
    tr_mie = mktramp(0x45e3c0, 10);
    jmp(0x45e3c0, h_mie, 10);
    tr_mis = mktramp(0x45e510, 6);
    jmp(0x45e510, h_mis, 6);
    tr_mim = mktramp(0x45e150, 6);
    jmp(0x45e150, h_mim, 6);
    tr_vis = mktramp(0x6ced50, 7);
    jmp(0x6ced50, h_vis, 7);
}
/* key table: for each action, a list of combinations {count, 3 keys, exclusions}; ours are added at the end */
static void ajoute(u32 self, int a, int k1, int k2)
{
    u32 *t = (u32 *)(self + 0x3898 + a * 12), n = t[0], *e = (u32 *)t[1];
    int nk = k2 < 0 ? 1 : 2;
    for (u32 i = 0; i < n; i++)
        if ((int)e[6 * i] == nk && (int)e[6 * i + 1] == k1 && (nk < 2 || (int)e[6 * i + 2] == k2)) return;
    u32 *f = (u32 *)((u32(__cdecl *)(u32))0x4113f0)((n + 1) * 24);
    if (!f) return;
    memset(f, 0, (n + 1) * 24);
    if (n) memcpy(f, e, n * 24);
    f[6 * n] = nk;
    f[6 * n + 1] = k1;
    if (nk > 1) f[6 * n + 2] = k2;
    t[0] = n + 1;
    t[1] = (u32)f;
    if (n) ((void(__cdecl *)(void *))0x411410)(e);
    for (int j = 0; j < nk; j++) {
        u32 *q = (u32 *)(self + 0x18 + (j ? k2 : k1) * 0x68);
        u32 i = 0;
        while (i < q[0] && q[1 + i] != (u32)a) i++;
        if (i == q[0] && i < 19) {
            q[1 + i] = a;
            q[0]++;
        }
    }
}
static void __attribute__((thiscall)) h_tab(u32 self)
{
    enum { MIL = 70, G = 71, GG = 72, D = 73, DD = 74 };
    char **nm = (char **)(self + 8 + MIL * 0x68);
    if (ok(nm, 4) && ok(*nm, 8) && !strcmp(*nm, "BMIDDLE")) {
        ajoute(self, 18, MIL, -1);
        ajoute(self, 20, MIL, G);
        ajoute(self, 20, MIL, GG);
        ajoute(self, 21, MIL, D);
        ajoute(self, 21, MIL, DD);
        L("middle click added\n");
    }
    ((void(__attribute__((thiscall)) *)(u32))tr_tab)(self);
}
/* wheel button. The game (0x415230) reads GetKeyState on each frame: when the system missed the release, the camera stayed in rotation until
 * the game was started again. The button must also have been pressed in the window, and not released since: clicking again, escape or
 * alt-tab free it */
static int mi_bas, mi_faux;
static int __cdecl h_touche(int k)
{
    int e = GetKeyState(k);
    if (k != VK_MBUTTON || wph != hw) return e;
    if (e >= 0)
        mi_bas = mi_faux = 0;
    else if (!mi_bas) {
        if (++mi_faux == 25) L("wheel button seen as held without a click, ignored\n");
        return 0;
    }
    return e;
}
static LRESULT CALLBACK wproc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_MBUTTONDOWN || m == WM_MBUTTONDBLCLK)
        mi_bas = 1;
    else if (m == WM_MBUTTONUP || (m == WM_KEYDOWN && w == VK_ESCAPE) || (m == WM_ACTIVATE && !LOWORD(w)) || (m == WM_ACTIVATEAPP && !w))
        mi_bas = 0;
    if ((m == WM_ACTIVATE && !LOWORD(w)) || (m == WM_ACTIVATEAPP && !w) ||
        (m == WM_SIZE && w == SIZE_MINIMIZED)) { /* alt-tab: the game (0x410fd1) and ddraw closed the screen; the focus loss is hidden from
                                                    them, the game goes on */
        L("focus lost, message %x withheld\n", m);
        return DefWindowProcA(h, m, w, l);
    }
    if (m == 0x20a && GetTickCount() - mo_lu < 250) { /* not in the menus */
        mo_d += (short)HIWORD(w) / 120.f;
        mo_t = GetTickCount();
    }
    if (m >= WM_MOUSEFIRST && m <= 0x20e && aw) {
        int x, y;
        if (m == 0x20a || m == 0x20e)
            souris(so_gx, so_gy, &x, &y);
        else
            souris(((short)LOWORD(l) - vx + .5f) * W / aw, ((short)HIWORD(l) - vy + .5f) * H / ah, &x, &y);
        l = MAKELPARAM(x, y);
    }
    return CallWindowProcA(wpo, h, m, w, l);
}
static void fenetre(void)
{
    if (wph != hw) {
        wph = hw;
        wpo = (WNDPROC)SetWindowLongA(hw, GWL_WNDPROC, (LONG)wproc);
    }
    RECT r;
    GetWindowRect(hw, &r);
    geometrie();
    if (r.left || r.top || r.right != DW || r.bottom != DH) {
        SetWindowLongA(hw, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(hw, HWND_TOP, 0, 0, DW, DH, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        L("window %dx%d, game %dx%d\n", DW, DH, W, H);
    }
}
static struct {
    GLuint f, f1, c, d, r;
    int w, h, s;
} cib[3];
static void mkfbo(int k, int ms)
{
    int n = !cib[k].f;
    if (n) {
        pglGenFramebuffers(1, &cib[k].f);
        pglGenFramebuffers(1, &cib[k].f1);
        pglGenRenderbuffers(1, &cib[k].c);
        pglGenRenderbuffers(1, &cib[k].d);
        pglGenRenderbuffers(1, &cib[k].r);
    }
    fbo = cib[k].f;
    fb1 = cib[k].f1;
    if (!n && cib[k].w == vw && cib[k].h == vh && cib[k].s == ms) return;
    cib[k].w = vw;
    cib[k].h = vh;
    cib[k].s = ms;
    pglBindRenderbuffer(GL_RENDERBUFFER, cib[k].c);
    pglRenderbufferStorageMultisample(GL_RENDERBUFFER, ms, GL_RGBA8, vw, vh);
    pglBindRenderbuffer(GL_RENDERBUFFER, cib[k].d);
    pglRenderbufferStorageMultisample(GL_RENDERBUFFER, ms, GL_DEPTH24_STENCIL8, vw, vh);
    pglBindRenderbuffer(GL_RENDERBUFFER, cib[k].r);
    pglRenderbufferStorageMultisample(GL_RENDERBUFFER, 0, GL_RGBA8, vw, vh);
    pglBindFramebuffer(GL_FRAMEBUFFER, fb1);
    pglFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, cib[k].r);
    pglBindFramebuffer(GL_FRAMEBUFFER, fbo);
    pglFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, cib[k].c);
    pglFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, cib[k].d);
    L("target %d %dx%d x%d status %x\n", k, vw, vh, ms, pglCheckFramebufferStatus(GL_FRAMEBUFFER));
}
static void t_lance(void), t_arrete(void), rt_oubli(void);
static int glinit(void)
{
    if (rc && rcw == hw) return 1;
    if (rc) {
        t_arrete();
        wglMakeCurrent(0, 0);
        wglDeleteContext(rc);
        rc = 0;
        ntx = 0;
        en_oubli();
        rt_oubli();
        ju_oubli();
        memset(cib, 0, sizeof cib);
        for (int i = 0; i < 4096; i++)
            while (tab[i]) oubli(tab[i]->spr);
    }
    dc = GetDC(hw);
    PIXELFORMATDESCRIPTOR p = {sizeof p, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, 0, 32};
    int f = ChoosePixelFormat(dc, &p);
    if (!SetPixelFormat(dc, f, &p)) L("SetPixelFormat %lu\n", GetLastError());
    rc = wglCreateContext(dc);
    if (!rc || !wglMakeCurrent(dc, rc)) {
        L("no GL context %lu\n", GetLastError());
        rc = 0;
        return 0;
    }
    rcw = hw;
#define X(t, n)                                                                                                                            \
    p##n = (t)wglGetProcAddress(#n);                                                                                                       \
    if (!p##n) L("missing " #n "\n");
    GLF(X)
#undef X
    L("GL %s / %s\n", glGetString(GL_RENDERER), glGetString(GL_VERSION));
    pFence = (void *)wglGetProcAddress("glFenceSync");
    pAttend = (void *)wglGetProcAddress("glClientWaitSync");
    pOteFence = (void *)wglGetProcAddress("glDeleteSync");
    if (!pAttend || !pOteFence) pFence = 0;
    BOOL(WINAPI * si)(int) = (void *)wglGetProcAddress("wglSwapIntervalEXT");
    if (si) si(1);
    prog = mkprog(VS, FS);
    pbg = mkprog(VB, FB);
    uT = pglGetUniformLocation(prog, "T");
    uS = pglGetUniformLocation(prog, "S");
    uM = pglGetUniformLocation(prog, "M");
    uO = pglGetUniformLocation(prog, "O");
    uB = pglGetUniformLocation(prog, "B");
    uMode = pglGetUniformLocation(prog, "mode");
    uK = pglGetUniformLocation(prog, "K");
    uR = pglGetUniformLocation(prog, "R");
    uG = pglGetUniformLocation(prog, "G");
    uN = pglGetUniformLocation(prog, "N");
    uBo = pglGetUniformLocation(prog, "bord");
    uCi = pglGetUniformLocation(prog, "Ci");
    uCo = pglGetUniformLocation(prog, "Co");
    pglUseProgram(prog);
    {
        static const float I[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
        pglUniformMatrix3fv(uN, 1, 0, I);
    }
    pglUniform1i(pglGetUniformLocation(prog, "tx"), 0);
    pglUniform1i(pglGetUniformLocation(prog, "oc"), 1);
    peau = mkprog(VW, FW);
    aT = pglGetUniformLocation(peau, "T");
    aS = pglGetUniformLocation(peau, "S");
    aO = pglGetUniformLocation(peau, "O");
    aP = pglGetUniformLocation(peau, "P");
    pglUseProgram(peau);
    pglUniform1i(pglGetUniformLocation(peau, "tx"), 0);
    pglUniform1i(pglGetUniformLocation(peau, "oc"), 1);
    pglUniform1i(pglGetUniformLocation(peau, "sol"), 2);
    pglUniform1i(pglGetUniformLocation(peau, "ms"), 3);
    pglUniform1i(pglGetUniformLocation(peau, "fr"), 4);
    pui = mkprog(VB, "#version 130\nin vec2 uv;uniform sampler2D tx;uniform vec4 S;out vec4 c;\n" TXP LIB
                     "void main(){vec2 e=uv*S.xy;if(fl==0){vec4 t=texelFetch(tx,ivec2(floor(e)),0);if(t.a<.01)discard;c=t;return;}vec4 "
                     "t=F(tx,e,ivec2(S.xy),dFdx(e),dFdy(e));if(t.a<.01)discard;c=vec4(min(t.rgb/t.a,1.),t.a);}");
    iuS = pglGetUniformLocation(pui, "S");
    pglUseProgram(pui);
    pglUniform1i(pglGetUniformLocation(pui, "tx"), 0);
    tui = 0;
    ttet = 0; /* 3D placed on the picture: S = game size, target size; D = origin and step in game pixels */
    ptet = mkprog(
        VB, "#version 130\nin vec2 uv;uniform sampler2D tx;uniform sampler2D oc;uniform vec4 S;uniform vec3 D;uniform vec4 V;uniform vec4 "
            "Z;uniform vec4 M;uniform vec4 O;uniform vec4 B;out vec4 c;\n" TXB LIB "void main(){vec2 e=uv*S.xy;if(M.z>0.){vec2 "
            "s=(e-V.xy)/V.z+Z.zw;if(texelFetch(oc,ivec2(clamp(floor(s),vec2(0),M.zw-1.)+M.xy),0).r>.75)discard;}if(O.z>0.&&texelFetch(oc,"
            "ivec2(clamp(floor(e)-B.xy,vec2(0),O.zw-1.)+O.xy),0).r>.5)discard;vec2 "
            "p=(uv*S.xy-D.xy)/D.z;p.y=S.w-p.y;c=F(tx,p,ivec2(S.zw),dFdx(p),dFdy(p));if(c.a+c.r+c.g+c.b<.004)discard;}");
    cS = pglGetUniformLocation(ptet, "S");
    cD = pglGetUniformLocation(ptet, "D");
    cV = pglGetUniformLocation(ptet, "V");
    cZ = pglGetUniformLocation(ptet, "Z");
    cM = pglGetUniformLocation(ptet, "M");
    cO = pglGetUniformLocation(ptet, "O");
    cB = pglGetUniformLocation(ptet, "B");
    pglUseProgram(ptet);
    pglUniform1i(pglGetUniformLocation(ptet, "tx"), 0);
    pglUniform1i(pglGetUniformLocation(ptet, "oc"), 1);
    pl_pr = mkprog("#version 130\nin vec4 p;in vec4 t;uniform vec4 S;out vec4 k;void main(){vec2 "
                   "e=floor(mix(p.xy,p.zw,S.z)+.5)+.5;k=t;gl_Position=vec4(e.x/S.x*2.-1.,1.-e.y/S.y*2.,0.,1.);}",
                   "#version 130\nin vec4 k;out vec4 c;void main(){c=k;}");
    pl_uS = pglGetUniformLocation(pl_pr, "S");
    ponde = mkprog(VB, FO);
    wS = pglGetUniformLocation(ponde, "S");
    wO = pglGetUniformLocation(ponde, "O");
    wB = pglGetUniformLocation(ponde, "B");
    wT = pglGetUniformLocation(ponde, "T");
    wG = pglGetUniformLocation(ponde, "G");
    pglUseProgram(ponde);
    pglUniform1i(pglGetUniformLocation(ponde, "tx"), 0);
    pglUniform1i(pglGetUniformLocation(ponde, "oc"), 1);
    pmap = mkprog(VB, FM);
    uMS = pglGetUniformLocation(pmap, "S");
    uMO = pglGetUniformLocation(pmap, "O");
    pglUseProgram(pmap);
    pglUniform1i(pglGetUniformLocation(pmap, "tx"), 0);
    pglUniform1i(pglGetUniformLocation(pmap, "oc"), 1);
    pglUniform1i(pglGetUniformLocation(pmap, "mp"), 2);
    {
        GLuint q[2];
        glGenTextures(2, q);
        tvue = q[0];
        tmap = q[1];
        for (int i = 0; i < 2; i++) {
            glBindTexture(GL_TEXTURE_2D, q[i]);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexImage2D(GL_TEXTURE_2D, 0, 0x8D62, i ? MW : 3840, i ? MH : 2160, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, 0);
        }
    }
    pglGenBuffers(1, &vbo);
    GLuint t[2];
    glGenTextures(2, t);
    tbg = t[0];
    tocc = t[1];
    for (int i = 0; i < 2; i++) {
        glBindTexture(GL_TEXTURE_2D, t[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, AT, AH, 0, GL_RED, GL_UNSIGNED_BYTE, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, AT - 1, AH - 1, 1, 1, GL_RED, GL_UNSIGNED_BYTE, "");
    t_lance();
    return 1;
}
static void filtre(int lin)
{
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, lin ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, lin ? GL_LINEAR : GL_NEAREST);
}
static void fl_(GLuint p, int v)
{
    pglUseProgram(p);
    pglUniform1i(pglGetUniformLocation(p, "fl"), v);
}
static GLuint fe_pr, fe_pl;
static int fe_non;
static void fe_init(void);
/* filter setting changed */
static void filtres(void)
{
    static int f3;
    static GLuint pour;
    int l3 = op_ft == 1;
    if (pour != tbg) {
        pour = tbg;
        f3 = 0;
    }
    if (f3 != l3) {
        f3 = l3;
        for (int i = 0; i < ntx; i++) {
            glBindTexture(GL_TEXTURE_2D, tx[i].id);
            filtre(f3);
        }
    }
    fl_(pmap, op_f2);
    fl_(pbg, op_f2);
    fl_(peau, op_f2);
    fl_(pui, op_f2);
    fl_(ptet, op_f3);
    if (!fe_pr) fe_init();
    fl_(fe_pr, op_f3);
    fl_(fe_pl, op_ft == 3 ? 4 : op_ft);
    fl_(prog, op_ft == 3 ? 4 : op_ft);
}
static void attr(void)
{
    pglEnableVertexAttribArray(0);
    pglEnableVertexAttribArray(1);
    pglVertexAttribPointer(0, 3, GL_FLOAT, 0, 20, (void *)0);
    pglVertexAttribPointer(1, 2, GL_FLOAT, 0, 20, (void *)12);
}
/* stencil: a pixel already in shadow is not darkened twice; opaque pixels clear the mark */
/* rt_on: drawing an in-between view, 1 for a rotating room, 2 when only the characters move; rt_R turns the orientation of the current
 * frame into the wanted one (no perspective: exact computation) */
static int rt_on;
#define NSUB 12
static int sb_n;
static float rt_a; /* progress of the in-between view */
static int rt_mel_; /* the meshes of this view are blended: to be sent */
static void an_vue(void);
static float rt_R[9];
static void rt_mat(Mod *m, int on)
{
    static const float I[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    if (!on) {
        pglUniformMatrix3fv(uN, 1, 0, I);
        pglUniform3f(uCi, 0, 0, 0);
        pglUniform3f(uCo, 0, 0, 0);
        return;
    }
    float ko = 32000.f / m->ray, ki = m->kz > 0 ? 1 / m->kz : 0, N[9];
    memcpy(N, rt_R, sizeof N);
    N[2] *= ki;
    N[5] *= ki;
    N[6] *= ko;
    N[7] *= ko;
    N[8] *= ko * ki;
    pglUniformMatrix3fv(uN, 1, 1, N);
    pglUniform3f(uCi, m->ox_, m->oy_, m->cz);
    pglUniform3f(uCo, m->ox_, m->oy_, 32500);
}
static void lots(Mod *m, int o, int demi)
{
    int rt = rt_on == 1 && m->piece;
    if (rt) {
        rt_mat(m, 1);
        pglUniform1i(uBo, 1);
    }
    glEnable(GL_STENCIL_TEST);
    glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    glStencilFunc(GL_ALWAYS, 0, 255);
    int fondu = -1, dos = -1, mode = -1; /* current state: only changes are sent, each call is slow from a 32-bit program */
    if (demi) { /* submerged: depth first, then a single layer blended with the water */
        glColorMask(0, 0, 0, 0);
        glDisable(GL_BLEND);
        glEnable(GL_CULL_FACE);
        pglUniform1i(uMode, 0);
        for (int j = 0; j < m->nl; j++) {
            Lot *l = &m->l[j];
            if (l->n && l->tex && !l->dec) {
                glBindTexture(GL_TEXTURE_2D, l->tex);
                glDrawArrays(GL_TRIANGLES, o + l->first, l->n);
            }
        }
        glColorMask(1, 1, 1, 1);
        glDepthFunc(GL_LEQUAL);
    }
    for (int j = 0; j < m->nl; j++) {
        Lot *l = &m->l[j];
        if (!l->n) continue;
        int ombre = !l->dec && !l->tex, f = ombre || (!l->dec && demi), c = !l->dec && l->tex, mo = l->dec == 4 ? 4 : ombre;
        if (f != fondu) (fondu = f) ? glEnable(GL_BLEND) : glDisable(GL_BLEND);
        if (c != dos) (dos = c) ? glEnable(GL_CULL_FACE) : glDisable(GL_CULL_FACE);
        if (mo != mode) pglUniform1i(uMode, mode = mo);
        if (l->dec >= 2) glDepthFunc(GL_ALWAYS);
        if (l->dec == 3) glDepthMask(0);
        if (ombre)
            glStencilFunc(GL_NOTEQUAL, 1, 255);
        else
            glBindTexture(GL_TEXTURE_2D, l->tex);
        if (rt && l->dec == 3) rt_mat(m, 0);
        glDrawArrays(GL_TRIANGLES, o + l->first, l->n);
        if (rt && l->dec == 3) rt_mat(m, 1);
        if (ombre) glStencilFunc(GL_ALWAYS, 0, 255);
        if (l->dec >= 2) glDepthFunc(GL_LESS);
        if (l->dec == 3) glDepthMask(1);
    }
    if (demi) glDepthFunc(GL_LESS);
    if (rt) {
        rt_mat(m, 0);
        pglUniform1i(uBo, 0);
    }
    glDisable(GL_STENCIL_TEST);
}
/* outline: silhouette marked in the stencil (2), then drawn again all around at one game pixel, outside the silhouette, only once (4) */
static void contour4k(Vu *v, int o)
{
    Mod *m = v->m;
    glEnable(GL_STENCIL_TEST);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(0);
    glEnable(GL_BLEND);
    pglBlendFuncSeparate(GL_ONE, GL_ONE, GL_ZERO, GL_ONE);
    pglUniform2f(uR, v->hc, v->tc);
    pglUniform1i(uMode, 2);
    pglUniform3f(uK, v->kr, v->kg, v->kb);
    for (int k = -1; k < 24; k++) {
        float dx = k < 0 ? 0 : cosf(k * .2617994f), dy = k < 0 ? 0 : sinf(k * .2617994f);
        if (k < 0) {
            glColorMask(0, 0, 0, 0);
            glStencilMask(2);
            glStencilFunc(GL_ALWAYS, 2, 2);
            glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
        } else if (!k) {
            if (v->con == 2) pglUniform1i(uMode, 3);
            glColorMask(1, 1, 1, 1);
            glStencilMask(4);
            glStencilFunc(GL_EQUAL, 0, 6);
            glStencilOp(GL_KEEP, GL_KEEP, GL_INVERT);
        }
        pglUniform4f(uT, v->x + (dx - v->sx) * v->s, v->y + (dy - v->sy) * v->s, v->s, 2.f);
        pglUniform4f(uS, W, H, v->so + v->mdx - v->sx + dx + (v->fixe ? v->gx / v->s : 0),
                     v->sy_ + v->mdy - v->sy + dy + (v->fixe ? v->gy / v->s : 0));
        for (int j = 0; j < m->nl; j++) {
            Lot *l = &m->l[j];
            if (!l->n || !l->tex) continue;
            if (l->dec)
                glDisable(GL_CULL_FACE);
            else
                glEnable(GL_CULL_FACE);
            glDrawArrays(GL_TRIANGLES, o + l->first, l->n);
        }
    }
    glStencilMask(6);
    glClearStencil(0);
    glClear(GL_STENCIL_BUFFER_BIT);
    glStencilMask(255);
    glDisable(GL_STENCIL_TEST);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(1);
    glEnable(GL_CULL_FACE);
    pglBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
}
static void onde4k(Vu *v, int base)
{
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    pglUseProgram(ponde);
    pglUniform4f(wS, c_w * c_p, c_h * c_p, c_w, c_h);
    pglUniform4f(wO, v->ox_, v->oy_, v->bw, v->bh);
    pglUniform4f(wB, v->bx, v->by, rt_on == 1, 0);
    pglUniform4f(wT, v->x - (int)v->m->ox * v->s, v->y - (int)v->m->oy * v->s, v->s, v->ph);
    glBindTexture(GL_TEXTURE_2D, tonde);
    glDrawArrays(GL_TRIANGLE_STRIP, base, 4);
}

static void lots(Mod *m, int o, int demi);
static void uni_(Vu *v, int i, int libre);
static void uni_m(Vu *v, GLint l);
/* 3D rendering: points per map pixel, from ORIGINAL (1) to the zoom a mission starts with; 0 for MAX: one point per game pixel */
static float rd_n(void)
{
    static int p, w, h;
    static float n;
    if (p != op_rendu || w != W || h != H) {
        p = op_rendu;
        w = W;
        h = H;
        float m = zo_base();
        int i = ui_ind(m, p, 4);
        n = i == ui_nb(m) - 1 ? 0 : ui_cran(m, i, 4);
    }
    return n;
}
/* Returns the side of a point, in game pixels. Models are drawn in a target of that fineness (transparent, premultiplied colours), then
 * placed on the picture */
static float pas3(float z, float jeu)
{
    float n = rd_n();
    if (z < 1) z = 1;
    if (!n) return jeu;
    z /= n;
    return z > jeu ? z : jeu;
} /* never finer than the game resolution (the window's) */
static float phase(float v, float p)
{
    v = fmodf(v, p);
    return v > 0 ? v - p : v;
}
/* models of the target that have their own grid: box and grid origin, in game pixels. None: the whole target is one grid */
static struct {
    float b[4], x, y;
    Vu *v; /* what hides this model is applied when it is placed */
} c_l[250];
static int c_nl;
static void cib_vide(void)
{
    glEnable(GL_SCISSOR_TEST);
    glScissor(0, 0, c_w, c_h);
    glDepthMask(1);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);
}
static void cib_debut(float p, float x, float y)
{
    float m = 1;
    int w = vw, h = vh;
    c_f = fbo;
    c_f1 = fb1;
    vw = (int)(W * m) + 4;
    vh = (int)(H * m) + 4;
    mkfbo(2, op_rendu > 100 ? MSC : 0);
    c_p = p;
    c_x = x;
    c_y = y;
    c_w = (int)ceilf((W - x) / p - .001f);
    c_h = (int)ceilf((H - y) / p - .001f);
    if (c_w > vw) c_w = vw;
    if (c_h > vh) c_h = vh;
    vw = w;
    vh = h;
    pglBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, c_w, c_h);
    cib_vide();
    pglUseProgram(ponde);
    pglUniform2f(wG, x, y);
    pglUseProgram(prog);
    pglUniform4f(uG, x, y, c_w * p, c_h * p);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);
    glFrontFace(GL_CCW);
    glCullFace(GL_BACK);
    pglBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
}
static void cib_fin(int base, int X, int Y, int LX, int LY)
{
    static int tw, th;
    pglBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
    pglBindFramebuffer(GL_DRAW_FRAMEBUFFER, fb1);
    int ux = 0, uy = 0, uw = c_w, uh = c_h;
    if (c_nl) { /* only the used part */
        float u[4] = {1e9f, 1e9f, -1e9f, -1e9f};
        for (int i = 0; i < c_nl; i++) {
            u[0] = min(u[0], c_l[i].b[0]);
            u[1] = min(u[1], c_l[i].b[1]);
            u[2] = max(u[2], c_l[i].b[2]);
            u[3] = max(u[3], c_l[i].b[3]);
        }
        int x1 = (int)(u[2] / c_p) + 6, y1 = c_h - (int)(u[1] / c_p) + 4;
        ux = (int)(u[0] / c_p) - 4;
        uy = c_h - (int)(u[3] / c_p) - 6;
        if (ux < 0) ux = 0;
        if (uy < 0) uy = 0;
        if (x1 > c_w) x1 = c_w;
        if (y1 > c_h) y1 = c_h;
        uw = x1 > ux ? x1 - ux : 0;
        uh = y1 > uy ? y1 - uy : 0;
    }
    pglBlitFramebuffer(ux, uy, ux + uw, uy + uh, ux, uy, ux + uw, uy + uh, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    pglBindFramebuffer(GL_FRAMEBUFFER, fb1);
    if (!ttet) {
        glGenTextures(1, &ttet);
        tw = 0;
    }
    glBindTexture(GL_TEXTURE_2D, ttet);
    if (tw != cib[2].w || th != cib[2].h) {
        tw = cib[2].w;
        th = cib[2].h;
        filtre(0);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, tw, th, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    }
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, ux, uy, ux, uy, uw, uh);
    fbo = c_f;
    fb1 = c_f1;
    pglBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(X, Y, LX, LY);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    pglUseProgram(ptet);
    pglUniform4f(cS, W, H, c_w, c_h);
    pglUniform4f(cM, 0, 0, 0, 0);
    pglUniform4f(cO, 0, 0, 0, 0);
    if (!c_nl) {
        pglUniform3f(cD, c_x, c_y, c_p);
        glDrawArrays(GL_TRIANGLE_STRIP, base, 4);
    }
    for (int i = 0; i < c_nl; i++) {
        float *b = c_l[i].b, k = (float)vw / W, l = (float)vh / H;
        int x0 = (int)floorf(b[0] * k), x1 = (int)ceilf(b[2] * k), y0 = (int)floorf(b[1] * l), y1 = (int)ceilf(b[3] * l);
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 > vw) x1 = vw;
        if (y1 > vh) y1 = vh;
        if (x1 <= x0 || y1 <= y0) continue;
        pglUniform3f(cD, c_l[i].x, c_l[i].y, c_p);
        Vu *v = c_l[i].v;
        if (v) {
            uni_m(v, cZ);
            pglUniform4f(cV, v->x - v->sx * v->s, v->y - v->sy * v->s, v->s, 0);
            pglUniform4f(cM, v->mx, v->my, v->mw, v->mh);
            pglUniform4f(cO, v->ox_, v->oy_, v->bw, v->bh);
            pglUniform4f(cB, v->bx, v->by, 0, 0);
        } else {
            pglUniform4f(cM, 0, 0, 0, 0);
            pglUniform4f(cO, 0, 0, 0, 0);
        }
        glEnable(GL_SCISSOR_TEST);
        glScissor(x0, vh - y1, x1 - x0, y1 - y0);
        glDrawArrays(GL_TRIANGLE_STRIP, base, 4);
    }
    glDisable(GL_SCISSOR_TEST);
    c_nl = 0;
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_BLEND);
}
static void cib_grille(float x, float y)
{
    c_x = x;
    c_y = y;
    pglUseProgram(ponde);
    pglUniform2f(wG, x, y);
    pglUseProgram(prog);
    pglUniform4f(uG, x, y, c_w * c_p, c_h * c_p);
}
/* next model, box b, grid x,y. Models far enough from each other share the target; on overlap, what is there is placed first */
static void cib_place(float *b, float x, float y, int base, Vu *v)
{
    float e = 4 * c_p, u[4] = {b[0], b[1], b[2], b[3]};
    int la = -1, refait = 0;
    for (int t = 0; t < 2 && !refait; t++) /* again with the enlarged box */
        for (int i = 0; i < c_nl; i++) {
            float *a = c_l[i].b;
            if (i == la || u[0] >= a[2] + e || u[2] + e <= a[0] || u[1] >= a[3] + e || u[3] + e <= a[1]) continue;
            if (la >= 0 || v || c_l[i].v || fabsf(c_l[i].x - x) > 1e-3f || fabsf(c_l[i].y - y) > 1e-3f) {
                refait = 1;
                break;
            }
            la = i;
            u[0] = min(u[0], a[0]);
            u[1] = min(u[1], a[1]);
            u[2] = max(u[2], a[2]);
            u[3] = max(u[3], a[3]);
        }
    if (refait || c_nl >= 249) {
        cib_fin(base, 0, 0, vw, vh);
        cib_debut(c_p, -c_p, -c_p);
        la = -1;
        memcpy(u, b, sizeof u);
    }
    if (la < 0) la = c_nl++;
    memcpy(c_l[la].b, u, sizeof u);
    c_l[la].x = x;
    c_l[la].y = y;
    c_l[la].v = v;
    cib_grille(x, y);
}
static void cib_ouvre(int grilles, float p, float gx, float gy)
{
    if (!grilles)
        cib_debut(p, gx, gy);
    else {
        cib_debut(p, -p, -p);
        cib_grille(gx, gy);
    }
}
static void contour4k(Vu *v, int o);
static void cadre(Vu *v)
{
    float p = c_p;
    int x0 = (int)ceilf((v->cx - c_x) / p - .01f), x1 = (int)floorf((v->cx + v->cw - c_x) / p + .01f),
        y0 = (int)ceilf((v->cy - c_y) / p - .01f), y1 = (int)floorf((v->cy + v->ch - c_y) / p + .01f);
    if (x1 < x0) x1 = x0;
    if (y1 < y0) y1 = y0;
    glEnable(GL_SCISSOR_TEST);
    glScissor(x0, c_h - y1, x1 - x0, y1 - y0);
}
static int sc_of[251]; /* first vertex of each model of the scene */
static void calques(int base, int cur)
{
    static u32 *rg;
    static int rw, rh;
    if (!rg) rg = malloc(IMG * 4);
    if (!tui) {
        glGenTextures(1, &tui);
        glBindTexture(GL_TEXTURE_2D, tui);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        rw = 0;
    }
    if (rw != W || rh != H) {
        rw = W;
        rh = H;
        glBindTexture(GL_TEXTURE_2D, tui);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    }
    for (int n = 0; n < NCA; n++) {
        int k = ui_or[n];
        if ((k == 5 || k == 8) != cur) continue;
        int *b = ui_b[k], w = b[2] - b[0], h = b[3] - b[1];
        if (w <= 0 || h <= 0) continue;
        float e_ = ui_e(k);
        int X = (int)floorf((ui_B[k][0] - ui_A[k][0] * e_) * vw / W + .5f), Y = (int)floorf((ui_B[k][1] - ui_A[k][1] * e_) * vh / H + .5f),
            LX = (int)(vw * e_ + .5f), LY = (int)(vh * e_ + .5f);
        /* texture shared by all layers: 3 empty pixels around, otherwise the filter reads leftovers of another drawing at the edge */
        int e[4] = {b[0] - 3, b[1] - 3, b[2] + 3, b[3] + 3};
        ui_borne(e);
        w = e[2] - e[0];
        h = e[3] - e[1];
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                int i = (e[1] + y) * W + e[0] + x;
                u32 c = ui_p[k][i];
                rg[y * w + x] = ui_m[k][i] == 2 ? cu_r[k == 8][i]
                                : ui_m[k][i]    ? 0xff000000 | ((c >> 11) * 255 + 15) / 31 | (((c >> 5) & 63) * 255 + 31) / 63 << 8 |
                                                      ((c & 31) * 255 + 15) / 31 << 16
                                                : 0;
            }
        glViewport(X, vh - Y - LY, LX, LY);
        glDisable(GL_DEPTH_TEST);
        if (op_f2 || cur) {
            glEnable(GL_BLEND);
            pglBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        } else
            glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);
        pglUseProgram(pui);
        pglUniform4f(iuS, W, H, 0, 0);
        glEnable(GL_SCISSOR_TEST);
        {
            int x0 = X + b[0] * LX / W, y0 = Y + b[1] * LY / H, x1 = X + (b[2] * LX + W - 1) / W, y1 = Y + (b[3] * LY + H - 1) / H;
            glScissor(x0, vh - y1, x1 - x0, y1 - y0);
        }
        glBindTexture(GL_TEXTURE_2D, tui);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        envoi(e[0], e[1], w, h, GL_RGBA, GL_UNSIGNED_BYTE, 4, rg);
        glDrawArrays(GL_TRIANGLE_STRIP, base, 4);
        glDisable(GL_SCISSOR_TEST);
        int on = 0;
        for (int i = 0; i < nvu; i++) {
            if (vu[i].ly == k) {
                if (!on++) {
                    float p = pas3(vu[i].s, 1 / e_), x0 = floorf((ui_A[k][0] - ui_B[k][0] / e_) / p) * p,
                          y0 = floorf((ui_A[k][1] - ui_B[k][1] / e_) / p) * p;
                    cib_debut(p, x0 > 0 ? x0 : 0, y0 > 0 ? y0 : 0);
                }
                uni_(&vu[i], i, 0);
                Vu *v = &vu[i];
                if (k == 7) cadre(v);
                if (v->con)
                    contour4k(v, sc_of[i]);
                else
                    lots(v->m, sc_of[i], v->demi);
                if (k == 7) glDisable(GL_SCISSOR_TEST);
            }
        }
        if (on) cib_fin(base, X, vh - Y - LY, LX, LY);
        if (k == 7 && ju_vu) ju_dessine(base, X, Y, LX, LY);
    }
    glViewport(0, 0, vw, vh);
}
/* point of the mask for the origin of the model: masks stay at the game's rounded position; the scenery does not follow the character */
static void masque_place(Vu *v, float *X, float *Y)
{
    float x = v->mdx - v->sx + v->me, y = v->mdy - v->sy + v->me;
    if (v->con)
        x += v->so, y += v->sy_;
    else
        x += (int)v->m->ox, y += (int)v->m->oy;
    if (v->fixe) x += v->gx / v->s, y += v->gy / v->s;
    *X = x;
    *Y = y;
}
static void uni_m(Vu *v, GLint l)
{
    float x, y;
    masque_place(v, &x, &y);
    pglUniform4f(l, W, H, x, y);
}
/* libre: 1 nothing hides the model, 2 what hides it is applied when it is placed on the picture, 3 the same but for its own mask */
static void uni_(Vu *v, int i, int libre)
{
    pglUniform4f(uT, v->x - v->sx * v->s, v->y - v->sy * v->s, v->s, (float)i + 2.f);
    uni_m(v, uS);
    pglUniform4f(uM, v->mx, v->my, libre == 2 ? 0 : v->mw, v->mh);
    if (libre)
        pglUniform4f(uO, AT - 1, AH - 1, 1, 1);
    else
        pglUniform4f(uO, v->ox_, v->oy_, v->bw, v->bh);
    pglUniform4f(uB, v->bx, v->by, 0, 0);
}
/* sheet of characters: each one is drawn in its own cell, then placed. With points larger than the game's pixels, its picture does not
 * depend on its place, since its grid moves with it: drawn once per game frame, an in-between view only places the same pictures again.
 * With finer points, it is drawn again when it moves or when its pose changes. Characters are drawn together, in a few calls: each call is slow from a 32-bit program */
static struct {
    int on, x, y, w, h, lot; /* cell in the sheet; lot: drawn with the others */
    int mob;                 /* moves or changes pose: drawn again in the in-between views */
    float kx, ky, rx, ry, gx, gy, p; /* corner of the cell from the origin of the character, in points; the same before rounding;
                                        common grid, when points are as fine as the game's pixels */
} fe_c[250];
static GLuint fe_t, fe_vb;
static GLint fe_uS, fe_uF;
static int fe_w, fe_h, fe_u; /* size of the sheet, height used */
static float fe_b;           /* share of the old pose in this view */
static int fe_part;          /* only those that move are drawn again */
static int fe_re;            /* sheet drawn again in the in-between views */
#define FPA 8                /* opaque parts and shadows take turns, in the order of each character */
static int fe_n[FPA], fe_o[250][FPA];
static float *fe_d;
static int mv_a(int i);
static float fe_cale(float x, float r, float g, float p) { return (g + floorf((x + r * p - g) / p) * p - x) / p; }
static V *mv_v(int i, float *sx, float *sy);
/* cells of the frame; of: place of each model in the buffer of the others. Returns the size of that buffer */
static int fe_place(int *of)
{
    int TW = W + 4, TH = H + 4, X = 2, Y = 2, L_ = 0, tot = 0;
    if (rt_on == 2)
        for (int i = 0; i < nvu; i++)
            if (fe_c[i].on && fe_c[i].p <= 1.01f) {
                fe_c[i].kx = fe_cale(vu[i].x, fe_c[i].rx, fe_c[i].gx, fe_c[i].p);
                fe_c[i].ky = fe_cale(vu[i].y, fe_c[i].ry, fe_c[i].gy, fe_c[i].p);
            }
    for (int i = 0; i < nvu && rt_on != 2; i++) {
        Vu *v = &vu[i];
        Mod *m = v->m;
        fe_c[i].on = fe_c[i].lot = 0;
        if (v->ly >= 0 || !(v->s > 0 && v->s < 64) || m->piece || v->on || v->rep || v->cw < W || v->ch < H) continue;
        float p = pas3(v->s, 1), k = v->s / p, ma = 4 * k, rx = -(int)m->ox * k - ma - 1, ry = -(int)m->oy * k - ma - 1;
        int w = (int)ceilf((int)m->w * k + 2 * ma) + 4, h = (int)ceilf((int)m->h * k + 2 * ma) + 4;
        if (w > TW - 8) continue;
        if (X + w + 3 > TW) {
            X = 2;
            Y += L_ + 3;
            L_ = 0;
        }
        if (Y + h + 3 > TH) continue;
        fe_c[i].on = 1;
        fe_c[i].x = X;
        fe_c[i].y = Y;
        fe_c[i].rx = rx;
        fe_c[i].ry = ry;
        if (p > 1.01f) {
            fe_c[i].kx = floorf(rx);
            fe_c[i].ky = floorf(ry);
        } else {
            int cale = mapok && mzo != 1.f && fabsf(v->s - mzo) < .01f;
            fe_c[i].gx = cale ? phase(-(msx + mox) * mzo, p) : 0;
            fe_c[i].gy = cale ? phase(-(msy + moy) * mzo, p) : 0;
            fe_c[i].kx = fe_cale(v->x, rx, fe_c[i].gx, p);
            fe_c[i].ky = fe_cale(v->y, ry, fe_c[i].gy, p);
        }
        fe_c[i].w = w;
        fe_c[i].h = h;
        fe_c[i].p = p;
        X += w + 3;
        if (h > L_) L_ = h;
        int a = 0, ens = !v->con && !v->demi && nt_t && !fe_non;
        for (int j = 0; j < m->nl && ens; j++) {
            Lot *l = &m->l[j];
            if (!l->n) continue;
            if ((a & 1) != !l->tex) a++;
            if (a >= FPA || l->dec || (l->tex && (l->tex >= 65536 || !nt_[l->tex].c))) ens = 0;
        }
        fe_c[i].lot = ens;
    }
    if (rt_on != 2) fe_u = Y + L_ + 3;
    for (int i = 0; i < nvu; i++) {
        of[i] = tot;
        if (!fe_c[i].lot) tot += vu[i].m->nv;
    }
    return tot;
}
/* vertices of a character: place in the sheet, then place in the texture, layer and size */
__attribute__((target("sse2,fpmath=sse"), force_align_arg_pointer, noinline)) static void fe_f(int i)
{
    if (!fe_c[i].on || !fe_c[i].lot || (fe_part && !fe_c[i].mob)) return;
    Vu *v = &vu[i];
    Mod *m = v->m;
    int o[FPA], a = 0, m_ = mv_a(i);
    for (int j = 0; j < FPA; j++) o[j] = fe_o[i][j];
    float p = fe_c[i].p, k = v->s / p, ax_ = 2.f / (W + 4), ay_ = -2.f / fe_u, dx = 0, dy = 0,
          bx = ((v->sx + .5f) * -k - fe_c[i].kx + fe_c[i].x) * ax_ - 1, by = ((v->sy + .5f) * -k - fe_c[i].ky + fe_c[i].y) * ay_ + 1,
          bz = (i + 2.f) / 256 * -2 + 1, kz = 1 / 65536.f / 256;
    V *av = m_ >= 0 && fe_b > 0 ? mv_v(i, &dx, &dy) : 0;
    ax_ *= k;
    ay_ *= k;
    for (int j = 0; j < m->nl; j++) {
        Lot *l = &m->l[j];
        if (!l->n) continue;
        if ((a & 1) != !l->tex) a++;
        float *d = fe_d + 8 * o[a], c = 0, w = 1, h = 1;
        if (l->tex) {
            c = nt_[l->tex].c - 1;
            w = nt_[l->tex].w;
            h = nt_[l->tex].h;
        }
        V *q = m->v + l->first, *e = av ? av + l->first : 0;
        for (int n = 0; n < l->n; n++, q++, d += 8) {
            float x = q->x, y = q->y, z = q->z;
            if (e) {
                x += (e[n].x - x + dx) * fe_b;
                y += (e[n].y - y + dy) * fe_b;
                z += (e[n].z - z) * fe_b;
            }
            d[0] = x * ax_ + bx;
            d[1] = y * ay_ + by;
            d[2] = z * kz + bz;
            d[3] = c;
            d[4] = q->u * w;
            d[5] = q->v * h;
            d[6] = w;
            d[7] = h;
        }
        o[a] += l->n;
    }
}
static GLuint fe_vg, fe_vl;
static GLint fe_uM;
#define FES 5 /* places in turn: views still being drawn */
#define FEN 200000
static u8 *fe_vp;
static int fe_k;
static void vb_attr(void);
static void fe_ensemble(void)
{
    int n = 0, on = 0;
    memset(fe_n, 0, sizeof fe_n);
    for (int i = 0; i < nvu; i++) {
        if (!fe_c[i].on || !fe_c[i].lot || (fe_part && !fe_c[i].mob)) continue;
        Mod *m = vu[i].m;
        int a = 0;
        on++;
        memset(fe_o[i], 0, sizeof fe_o[i]);
        for (int j = 0; j < m->nl; j++) {
            if (!m->l[j].n) continue;
            if ((a & 1) != !m->l[j].tex) a++;
            fe_o[i][a] += m->l[j].n;
        }
    }
    if (!on) return;
    for (int a = 0; a < FPA; a++)
        for (int i = 0; i < nvu; i++)
            if (fe_c[i].on && fe_c[i].lot && (!fe_part || fe_c[i].mob)) {
                int q = fe_o[i][a];
                fe_o[i][a] = n;
                fe_n[a] += q;
                n += q;
            }
    static u8 *tampon_;
    int base = 0;
    if (!fe_vl) {
        pglGenBuffers(1, &fe_vl);
        if (pglBufferStorage && pglMapBufferRange) {
            pglGenBuffers(1, &fe_vg);
            pglBindBuffer(GL_ARRAY_BUFFER, fe_vg);
            pglBufferStorage(GL_ARRAY_BUFFER, FES * FEN * 32, 0, 0x2 | 0x40 | 0x80 | 0x200);
            fe_vp = pglMapBufferRange(GL_ARRAY_BUFFER, 0, FES * FEN * 32, 0x2 | 0x40 | 0x80);
        }
    }
    int direct = fe_vp && n <= FEN;
    if (direct) {
        fe_k = (fe_k + 1) % FES;
        base = fe_k * FEN * 32;
        fe_d = (float *)(fe_vp + base);
    } else
        fe_d = (float *)(tampon_ = realloc(tampon_, n * 32));
    if (!fe_d) return;
    par(fe_f, nvu);
    pglBindBuffer(GL_ARRAY_BUFFER, direct ? fe_vg : fe_vl);
    if (!direct) pglBufferData(GL_ARRAY_BUFFER, n * 32, fe_d, GL_STREAM_DRAW);
    for (int i = 0; i < 2; i++) {
        pglEnableVertexAttribArray(2 + i);
        pglVertexAttribPointer(2 + i, 4, GL_FLOAT, 0, 32, (void *)(base + i * 16));
    }
    pglDisableVertexAttribArray(0);
    pglDisableVertexAttribArray(1);
    pglUseProgram(fe_pl);
    glBindTexture(TCO, nt_t);
    glEnable(GL_STENCIL_TEST);
    glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    int f = 0;
    for (int a = 0; a < FPA; a++) {
        if (!fe_n[a]) continue;
        pglUniform1i(fe_uM, a & 1);
        if (a & 1) {
            glEnable(GL_BLEND);
            glDisable(GL_CULL_FACE);
            glStencilFunc(GL_NOTEQUAL, 1, 255);
        } else {
            glDisable(GL_BLEND);
            glEnable(GL_CULL_FACE);
            glStencilFunc(GL_ALWAYS, 0, 255);
        }
        glDrawArrays(GL_TRIANGLES, f, fe_n[a]);
        f += fe_n[a];
    }
    glDisable(GL_STENCIL_TEST);
    for (int i = 0; i < 2; i++) pglDisableVertexAttribArray(2 + i);
    vb_attr();
}
static void fe_dessine(int *of)
{
    int TW = W + 4, TH = H + 4, nb = 0, seuls = 0;
    fe_part = rt_on == 2;
    for (int i = 0; i < nvu; i++) {
        if (!fe_c[i].on || (fe_part && !fe_c[i].mob)) continue;
        nb++;
        seuls += !fe_c[i].lot;
    }
    if (!nb) return;
    int w_ = vw, h_ = vh, f = fbo, f1 = fb1;
    vw = TW;
    vh = TH;
    mkfbo(2, op_rendu > 100 ? MSC : 0);
    vw = w_;
    vh = h_;
    pglBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, TW, fe_u);
    c_w = TW;
    c_h = fe_u;
    cib_vide();
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glFrontFace(GL_CCW);
    glCullFace(GL_BACK);
    pglBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    fe_ensemble();
    if (seuls) {
        pglUseProgram(prog);
        glEnable(GL_SCISSOR_TEST);
        for (int i = 0; i < nvu; i++) {
            if (!fe_c[i].on || fe_c[i].lot || (fe_part && !fe_c[i].mob)) continue;
            Vu *v = &vu[i];
            float p = fe_c[i].p;
            glScissor(fe_c[i].x, fe_u - fe_c[i].y - fe_c[i].h, fe_c[i].w, fe_c[i].h);
            pglUniform4f(uG, v->x + (fe_c[i].kx - fe_c[i].x) * p, v->y + (fe_c[i].ky - fe_c[i].y) * p, TW * p, fe_u * p);
            uni_(v, i, v->demi ? 3 : 2);
            if (v->con)
                contour4k(v, of[i]);
            else
                lots(v->m, of[i], v->demi);
        }
        glDisable(GL_SCISSOR_TEST);
    }
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    pglBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
    pglBindFramebuffer(GL_DRAW_FRAMEBUFFER, fb1);
    pglBlitFramebuffer(0, 0, TW, fe_u, 0, 0, TW, fe_u, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    pglBindFramebuffer(GL_FRAMEBUFFER, fb1);
    if (!fe_t) {
        glGenTextures(1, &fe_t);
        fe_w = 0;
    }
    glBindTexture(GL_TEXTURE_2D, fe_t);
    if (fe_w != TW || fe_h != TH) {
        fe_w = TW;
        fe_h = TH;
        filtre(0);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, TW, TH, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    }
    if (!fe_part)
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, TW, fe_u);
    else
        for (int i = 0; i < nvu; i++)
            if (fe_c[i].on && fe_c[i].mob) {
                int x = fe_c[i].x, y = fe_u - fe_c[i].y - fe_c[i].h;
                glCopyTexSubImage2D(GL_TEXTURE_2D, 0, x, y, x, y, fe_c[i].w, fe_c[i].h);
            }
    fbo = f;
    fb1 = f1;
    pglBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, vw, vh);
}
/* s with every x replaced by y */
static char *remplace(const char *s, const char *x, const char *y)
{
    int n = 0;
    for (const char *p = s; (p = strstr(p, x)); p++) n++;
    char *r = malloc(strlen(s) + n * strlen(y) + 1), *o = r;
    for (const char *p; (p = strstr(s, x)); s = p + strlen(x)) {
        memcpy(o, s, p - s);
        o += p - s;
        o += sprintf(o, "%s", y);
    }
    strcpy(o, s);
    return r;
}
static void fe_init(void)
{
    fe_pr = mkprog(
        "#version 130\nin vec4 a0,a1,a2,a3,a4,a5;uniform vec4 S;flat out vec4 D,V,M,O,B;void main(){D=a1;V=a2;M=a3;O=a4;B=a5;"
        "gl_Position=vec4(a0.x/S.x*2.-1.,1.-a0.y/S.y*2.,0.,1.);}",
        "#version 130\nflat in vec4 D,V,M,O,B;uniform sampler2D tx;uniform sampler2D oc;uniform vec4 S;uniform vec4 T;out vec4 c;\n" TXB LIB
        "void main(){vec2 k=T.xy/S.xy,e=vec2(gl_FragCoord.x,S.y-gl_FragCoord.y)*k;if(M.z>0.){vec2 "
        "s=(e-V.xy)/V.z+B.zw;if(texelFetch(oc,ivec2(clamp(floor(s),vec2(0),M.zw-1.)+M.xy),0).r>.75)discard;}if(O.z>0.&&texelFetch(oc,"
        "ivec2(clamp(floor(e)-B.xy,vec2(0),O.zw-1.)+O.xy),0).r>.5)discard;vec2 "
        "p=(e-D.xy)/D.z;p.y=T.z-p.y;c=F(tx,p,textureSize(tx,0),vec2(k.x/D.z,0.),vec2(0.,k.y/D.z));if(c.a+c.r+c.g+c.b<.004)discard;}");
    fe_uS = pglGetUniformLocation(fe_pr, "S");
    fe_uF = pglGetUniformLocation(fe_pr, "T");
    pglUseProgram(fe_pr);
    pglUniform1i(pglGetUniformLocation(fe_pr, "tx"), 0);
    pglUniform1i(pglGetUniformLocation(fe_pr, "oc"), 1);
    pglGenBuffers(1, &fe_vb);
    /* the filters read an ordinary texture: same source, for a layer */
    char *f = remplace("#version 130\nin vec2 uv;flat in vec3 Q;uniform sampler2D tx;uniform int om;out vec4 c;\n"
                       "vec4 TX(sampler2D s,ivec2 i,ivec2 z){return texelFetch(s,ivec3(clamp(i,ivec2(0),z-1),int(Q.x)),0);}\n" LIB
                       "void main(){c=om==1?vec4(0,0,0,.52):vec4(F(tx,uv,ivec2(Q.yz),dFdx(uv),dFdy(uv)).rgb,1);}",
                       "sampler2D ", "sampler2DArray ");
    fe_pl = mkprog("#version 130\nin vec4 a0,a1;out vec2 uv;flat out vec3 Q;void main(){uv=a1.xy;Q=vec3(a0.w,a1.zw);"
                   "gl_Position=vec4(a0.xyz,1.);}",
                   f);
    free(f);
    fe_uM = pglGetUniformLocation(fe_pl, "om");
    pglUseProgram(fe_pl);
    pglUniform1i(pglGetUniformLocation(fe_pl, "tx"), 0);
    GLint bon = 0;
    pglGetProgramiv(fe_pl, GL_LINK_STATUS, &bon);
    fe_non = !bon;
}
static void masque_place(Vu *v, float *x, float *y);
static GLuint vb_n; /* buffer the models come from */
/* characters a..b-1 of the sheet, placed in this order */
#define FEQ 60000
static u8 *fe_qp;
static int fe_qk, fe_qn;
static void fe_pose(int a, int b)
{
    static float t[250 * 6][24];
    int n = 0;
    float k = (float)vw / W, l = (float)vh / H;
    for (int i = a; i < b; i++) {
        if (!fe_c[i].on) continue;
        Vu *v = &vu[i];
        float p = fe_c[i].p, x = v->x + fe_c[i].kx * p, y = v->y + fe_c[i].ky * p, x0 = floorf(x * k), y0 = floorf(y * l),
              x1 = ceilf((x + fe_c[i].w * p) * k), y1 = ceilf((y + fe_c[i].h * p) * l), mx, my;
        if (x1 <= 0 || y1 <= 0 || x0 >= vw || y0 >= vh) continue;
        masque_place(v, &mx, &my);
        if (p <= 1.01f) { /* one point per pixel: its place on the common grid, no more blur than in the game frame */
            x = fe_c[i].gx + floorf((x - fe_c[i].gx) / p + .5f) * p;
            y = fe_c[i].gy + floorf((y - fe_c[i].gy) / p + .5f) * p;
        }
        float q[24] = {0, 0, 0, 0, x - fe_c[i].x * p, y - fe_c[i].y * p, p, 0, v->x - v->sx * v->s, v->y - v->sy * v->s, v->s, 0,
                       v->mx, v->my, v->demi ? 0 : v->mw, v->mh, v->ox_, v->oy_, v->bw, v->bh, v->bx, v->by, mx, my};
        for (int j = 0; j < 6; j++) {
            q[0] = j == 1 || j == 2 || j == 4 ? x1 : x0;
            q[1] = j == 2 || j == 4 || j == 5 ? y1 : y0;
            memcpy(t[n++], q, sizeof q);
        }
    }
    if (!n) return;
    int base = 0;
    pglBindBuffer(GL_ARRAY_BUFFER, fe_vb);
    if (!fe_qp && !fe_qn) {
        fe_qn = 1;
        if (pglBufferStorage && pglMapBufferRange) {
            pglBufferStorage(GL_ARRAY_BUFFER, FEQ * 96, 0, 0x2 | 0x40 | 0x80 | 0x200);
            fe_qp = pglMapBufferRange(GL_ARRAY_BUFFER, 0, FEQ * 96, 0x2 | 0x40 | 0x80);
            if (!fe_qp) {
                pglGenBuffers(1, &fe_vb);
                pglBindBuffer(GL_ARRAY_BUFFER, fe_vb);
            }
        }
    }
    if (fe_qp) {
        if (fe_qk + n > FEQ) { /* start again from the beginning: what is there must have been drawn */
            glFinish();
            fe_qk = 0;
        }
        base = fe_qk * 96;
        fe_qk += n;
        memcpy(fe_qp + base, t, n * 96);
    } else
        pglBufferData(GL_ARRAY_BUFFER, n * 96, t, GL_STREAM_DRAW);
    for (int i = 0; i < 6; i++) {
        pglEnableVertexAttribArray(2 + i);
        pglVertexAttribPointer(2 + i, 4, GL_FLOAT, 0, 96, (void *)(base + i * 16));
    }
    pglDisableVertexAttribArray(0);
    pglDisableVertexAttribArray(1);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    pglUseProgram(fe_pr);
    pglUniform4f(fe_uS, vw, vh, 0, 0);
    pglUniform4f(fe_uF, W, H, fe_u, 0);
    glBindTexture(GL_TEXTURE_2D, fe_t);
    glDrawArrays(GL_TRIANGLES, 0, n);
    for (int i = 0; i < 6; i++) pglDisableVertexAttribArray(2 + i);
    vb_attr();
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_BLEND);
}
/* models of the frame: written straight into memory shared with the card. Several places in turn, an earlier drawing may still read one */
#define VBP 5000000
#define VBK 5
#define REPV 512
static u8 *vb_p;
static int vb_k, vb_non, vb_o;
static GLuint vb_g;
static void vb_attr(void)
{
    pglBindBuffer(GL_ARRAY_BUFFER, vb_n);
    pglEnableVertexAttribArray(0);
    pglEnableVertexAttribArray(1);
    pglVertexAttribPointer(0, 3, GL_FLOAT, 0, 20, (void *)vb_o);
    pglVertexAttribPointer(1, 2, GL_FLOAT, 0, 20, (void *)(vb_o + 12));
}
static void vb_oubli(void)
{
    vb_p = 0;
    vb_g = vb_n = fe_t = fe_pr = fe_vb = fe_pl = fe_vg = fe_vl = 0;
    fe_vp = fe_qp = 0;
    fe_qk = fe_qn = 0;
    nt_oubli(1);
    vb_non = 0;
}
/* of: first vertex of each model; q: the full-screen square, after the models. seuls: in-between view number seuls, only what changes */
static void vb_envoi(int *of, int tot, V *q, int seuls)
{
    if (seuls) {
        vb_attr();
        int k = tot + 4 + seuls * REPV, f = k + REPV; /* each view has its place: the card may still be drawing the previous one */
        for (int i = 0; i < nvu; i++)
            if (vu[i].rep && k + vu[i].m->nv <= f) {
                int n = vu[i].m->nv * sizeof(V);
                of[i] = k;
                k += vu[i].m->nv;
                if (vb_n == vb_g)
                    memcpy(vb_p + vb_o + of[i] * sizeof(V), vu[i].m->v, n);
                else
                    pglBufferSubData(GL_ARRAY_BUFFER, of[i] * sizeof(V), n, vu[i].m->v);
            }
        return;
    }
    int n = (tot + 4 + 16 * REPV) * sizeof(V);
    if (!vb_g && !vb_non) {
        vb_non = 1;
        if (pglBufferStorage && pglMapBufferRange) {
            pglGenBuffers(1, &vb_g);
            pglBindBuffer(GL_ARRAY_BUFFER, vb_g);
            pglBufferStorage(GL_ARRAY_BUFFER, VBK * VBP, 0, 0x2 | 0x40 | 0x80 | 0x200);
            vb_p = pglMapBufferRange(GL_ARRAY_BUFFER, 0, VBK * VBP, 0x2 | 0x40 | 0x80);
            if (vb_p) vb_non = 0;
        }
    }
    u8 *d;
    if (vb_non || n > VBP) {
        d = calloc(1, n);
        vb_n = vbo;
        vb_o = 0;
    } else {
        vb_k = (vb_k + 1) % VBK;
        vb_o = vb_k * VBP;
        vb_n = vb_g;
        d = vb_p + vb_o;
    }
    for (int i = 0; i < nvu; i++)
        if (!fe_c[i].lot) memcpy(d + of[i] * sizeof(V), vu[i].m->v, vu[i].m->nv * sizeof(V));
    memcpy(d + tot * sizeof(V), q, 4 * sizeof(V));
    if (vb_n == vbo) {
        pglBindBuffer(GL_ARRAY_BUFFER, vbo);
        pglBufferData(GL_ARRAY_BUFFER, n, d, GL_STREAM_DRAW);
        free(d);
    }
    vb_attr();
}
/* cursor the game redraws directly on screen between two frames: ours is moved, without touching the game's picture */
static int base_;
static HANDLE t_fil;
static double heure(void);
u32 tr_dir;
static void presente(void);
u32 __cdecl c_dir(u32 *a, u32 ecx)
{
    if (uion == 2 && W <= 640 && actif && t_fil && GetCurrentThreadId() == tid)
        return (a[3] & 0xff) != 0; /* the other thread follows the mouse */
    if (!(a[3] & 0xff) || !uion || !actif || !ui_act() || GetCurrentThreadId() != tid) return 0;
    if (!neuf) return 1;
    float x = so_ui ? so_gx : so_x + .5f, y = so_ui ? so_gy : so_y + .5f;
    if (x != ui_B[5][0] || y != ui_B[5][1]) {
        if (t_fil) return 1; /* the other thread follows the mouse */
        ui_B[5][0] = ui_B[8][0] = x;
        ui_B[5][1] = y;
        ui_B[8][1] = y + bu_dy;
        presente();
    }
    return 1;
}
__asm__(".globl _h_dir\n_h_dir:\n pushal\n leal 32(%esp),%eax\n pushl %ecx\n pushl %eax\n call _c_dir\n addl $8,%esp\n testl %eax,%eax\n "
        "popal\n jnz 1f\n jmp *_tr_dir\n1: ret $12\n");
extern void h_dir(void);
/* ================= smooth display ================= The game keeps its 25 frames/s. Each frame is stored in three parts (scene, interface,
 * cursor); a second thread assembles them at screen rate: cursor at the real mouse position, scene slid between the previous camera and the
 * new one (the uncovered strip comes from the previous frame) */
#define LOM 128 /* largest scope lens, in map pixels */
typedef struct {
    GLuint t[3];
    int lu;
    float le;
    int w, h, vx, vy, W, H, ui, cur, cam, id, bd;
    float bx, by, x, y, z;
    u32 g;
    int nk, K, rot, kj[12];
    GLuint kt[12], kf[12]; /* kf: ground around the ring in each view */
    int onde;
    int np[2];
    GLuint pb[2];
    int an, a_v[10];
    GLuint at[3];
    float a_x, a_y, a_s, a_p[2];
    float gr[3]; /* grid of the map: place of a corner, size of a pixel */
    int ln, lc[4], la[4]; /* scopes of enemy snipers: place on the map, what hides them, ring */
    float lx[4], ly[4];
    u8 lm[4][LOM * LOM];
} Tr;
static double t_pas = 1. / 240;
static Tr tr_[4];
static int t_cur = -1, t_prec = -1, t_gen;
static CRITICAL_SECTION t_cs;
static HANDLE t_fil;
static HGLRC t_rc;
static volatile int t_stop, t_photo;
static volatile LONG t_nb;
static double t_f, t_t0, t_T = .04, t_der;
static float t_sx, t_sy, t_sz;
static double heure(void)
{
    LARGE_INTEGER q;
    QueryPerformanceCounter(&q);
    return q.QuadPart / t_f;
}
static void t_camera(double t, float *x, float *y, float *z)
{
    Tr *c = &tr_[t_cur];
    float a = t_prec < 0 ? 1 : (float)((t - t_t0) / t_T);
    if (a > 1) a = 1;
    if (a < 0) a = 0;
    *x = t_sx + (c->x - t_sx) * a;
    *y = t_sy + (c->y - t_sy) * a;
    *z = t_sz + (c->z - t_sz) * a;
    if (a >= 1) {
        *x = c->x;
        *y = c->y;
        *z = c->z;
    }
}
static int t_libre(void)
{
    EnterCriticalSection(&t_cs);
    int i = 0;
    static int d;
    for (int k = 1; k <= 4; k++) {
        i = (d + k) & 3;
        if (i != t_cur && i != t_prec) break;
    }
    d = i;
    LeaveCriticalSection(&t_cs);
    Tr *s = &tr_[i];
    if (!s->t[0]) glGenTextures(3, s->t);
    if (s->w != vw || s->h != vh) {
        s->w = vw;
        s->h = vh;
        for (int k = 0; k < 3; k++) {
            glBindTexture(GL_TEXTURE_2D, s->t[k]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, vw, vh, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
            filtre(0);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
        }
    }
    return i;
}
static void t_range(GLuint t)
{
    pglBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
    pglBindFramebuffer(GL_DRAW_FRAMEBUFFER, fb1);
    pglBlitFramebuffer(0, 0, vw, vh, 0, 0, vw, vh, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    pglBindFramebuffer(GL_READ_FRAMEBUFFER, fb1);
    pglActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, t);
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, vw, vh);
    pglBindFramebuffer(GL_FRAMEBUFFER, fbo);
}
static void t_vide(void)
{
    glDepthMask(1);
    glStencilMask(~0u);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
}
static void t_publie(int i)
{
    double t = heure();
    EnterCriticalSection(&t_cs);
    Tr *n = &tr_[i], *v = t_cur >= 0 ? &tr_[t_cur] : 0;
    if (v && v->id == n->id && v->w == n->w && v->h == n->h && v->cam == n->cam)
        t_cur = i;
    else {
        double d = t - t_der;
        t_der = t;
        int suite = v && v->cam && n->cam && v->g == n->g && v->w == n->w && v->h == n->h && v->W == n->W && d < .15;
        if (suite) {
            float r = n->z / v->z, dx = n->x + (n->W / 2 - n->x) * (1 - 1 / r) - v->x, dy = n->y + (n->H / 2 - n->y) * (1 - 1 / r) - v->y;
            if (!(r > .6f && r < 1.7f) || fabsf(dx) > n->W * .35f || fabsf(dy) > n->H * .35f) suite = 0;
        }
        if (suite) {
            if (d > .015 && d < .08) t_T += .15 * (d - t_T);
            t_camera(t, &t_sx, &t_sy, &t_sz);
            t_prec = t_cur;
            t_t0 = t;
        } else
            t_prec = -1;
        t_cur = i;
    }
    t_gen++;
    LeaveCriticalSection(&t_cs);
}
static void t_quad(GLuint t, float x0, float y0, float x1, float y1, float w, float h, int lin, int bord)
{
    glBindTexture(GL_TEXTURE_2D, t);
    filtre(lin);
    float u0 = 0, v0 = 0, u1 = 1, v1 = 1;
    if (bord) { /* extended to the screen edges */
        float a = x1 - x0, b = y1 - y0;
        u0 = -x0 / a;
        u1 = (w - x0) / a;
        v0 = -y0 / b;
        v1 = (h - y0) / b;
        x0 = y0 = 0;
        x1 = w;
        y1 = h;
    }
    glBegin(GL_TRIANGLE_STRIP);
    glTexCoord2f(u0, 1 - v0);
    glVertex2f(x0, y0);
    glTexCoord2f(u1, 1 - v0);
    glVertex2f(x1, y0);
    glTexCoord2f(u0, 1 - v1);
    glVertex2f(x0, y1);
    glTexCoord2f(u1, 1 - v1);
    glVertex2f(x1, y1);
    glEnd();
}
static float t_o[3]; /* where the last scene was put: corner, scale */
static void t_scene(Tr *s, GLuint tex, float x, float y, float z, int bord)
{
    float k = (float)s->w / s->W, kv = (float)s->h / s->H, r = s->cam ? z / s->z : 1, X = s->cam ? (x - s->x * r) * k : 0,
          Y = s->cam ? (y - s->y * r) * kv : 0;
    int zo = fabsf(r - 1) > 1e-5f;
    if (!zo) {
        X = floorf(X + .5f);
        Y = floorf(Y + .5f);
        r = 1;
    }
    t_o[0] = X;
    t_o[1] = Y;
    t_o[2] = r;
    t_quad(tex, X, Y, X + s->w * r, Y + s->h * r, s->w, s->h, zo && op_f2, bord);
}
/* scope lens, centred on the cursor or on the target of an enemy sniper: reads the picture already
 * assembled. By default on the grid of the map, one colour for each of its pixels, like the characters of the 2001 game. fine_effects: as
 * in the game (0x90be30), each point is the average of its neighbours in the lens, at the scale of a map pixel; otherwise the enlarged
 * pixels make shimmering squares */
static GLuint lu_pr, lu_t[3];
static int lu_tw, lu_th;
static GLint lu_u[8];
/* e: size of a point of the lens; rouge: reddened; cache: parts hidden by the scenery */
static void t_lentille(Tr *s, float cx, float cy, int b, float e, int rouge, u8 *cache)
{
    if (!lu_pr) {
        lu_pr = mkprog("void main(){ gl_Position=ftransform(); gl_TexCoord[0]=gl_MultiTexCoord0; }",
                       "uniform sampler2D d,s,h; uniform vec4 r,q; uniform vec3 g; uniform float k; uniform vec4 G; "
                       "vec3 C(vec2 i){return texture2D(s,clamp(G.xy+(i+.5)*G.z,vec2(.5),q.yz-.5)/r.zw).rgb;} "
                       "void main(){ vec4 m=texture2D(d,gl_TexCoord[0].xy); "
                       "if(m.a<.5) discard; vec3 c=vec3(0.); if(G.z>0.){ vec2 p=(gl_FragCoord.xy-r.xy+vec2(m.x,-m.y)*q.x-G.xy)/G.z-.5,i=floor(p), "
                       "f=clamp((p-i-.5)*G.w+.5,0.,1.); c=mix(mix(C(i),C(i+vec2(1.,0.)),f.x),mix(C(i+vec2(0.,1.)),C(i+1.),f.x),f.y)*16.; } else for(int j=0;j<4;j++) for(int i=0;i<4;i++){ vec2 "
                       "o=(vec2(float(i),float(j))-1.5)*.25*g.x; vec4 n=texture2D(d,gl_TexCoord[0].xy+vec2(o.x,-o.y)*g.yz); if(n.b<.99) "
                       "n=m; vec2 p=clamp(gl_FragCoord.xy-r.xy+o+vec2(n.x,-n.y)*q.x,vec2(.5),q.yz-.5); c+=texture2D(s,p/r.zw).rgb; } "
                       "c/=16.; if(q.w>0.) c=c*.5+vec3(7./31.,0.,0.); gl_FragColor=vec4(c,1.-k*texture2D(h,gl_TexCoord[0].xy).a); }");
        lu_u[0] = pglGetUniformLocation(lu_pr, "d");
        lu_u[1] = pglGetUniformLocation(lu_pr, "s");
        lu_u[2] = pglGetUniformLocation(lu_pr, "r");
        lu_u[3] = pglGetUniformLocation(lu_pr, "q");
        lu_u[4] = pglGetUniformLocation(lu_pr, "g");
        lu_u[5] = pglGetUniformLocation(lu_pr, "h");
        lu_u[6] = pglGetUniformLocation(lu_pr, "k");
        lu_u[7] = pglGetUniformLocation(lu_pr, "G");
        glGenTextures(3, lu_t);
        glBindTexture(GL_TEXTURE_2D, lu_t[2]);
        filtre(0);
        lu_tw = 0;
        glBindTexture(GL_TEXTURE_2D, lu_t[0]);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexImage2D(GL_TEXTURE_2D, 0, 0x881A, lu_w, lu_h, 0, GL_RGBA, GL_FLOAT, lu_d);
        filtre(1);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
    }
    float x = cx - (lu_w / 2 + .5f) * e, y = cy - (lu_h / 2 + .5f) * e, X = x + lu_w * e, Y = y + lu_h * e;
    float pas = s->cam && !on_fin ? s->gr[2] * s->w / s->W * t_o[2] : 0; /* map pixel, in pixels of the screen */
    int bo = (int)ceilf(pas);
    int x0 = (int)floorf(x) - bo, y0 = (int)floorf(y) - bo, x1 = (int)ceilf(X) + bo, y1 = (int)ceilf(Y) + bo;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > s->w) x1 = s->w;
    if (y1 > s->h) y1 = s->h;
    if (x1 <= x0 || y1 <= y0) return;
    int w = x1 - x0, h = y1 - y0, sx = s->vx + x0, sy = b + s->h - y1;
    glReadBuffer(GL_BACK);
    glBindTexture(GL_TEXTURE_2D, lu_t[1]);
    if (w > lu_tw || h > lu_th) {
        if (w > lu_tw) lu_tw = w;
        if (h > lu_th) lu_th = h;
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, lu_tw, lu_th, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
        filtre(0);
    }
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, sx, sy, w, h);
    pglUseProgram(lu_pr);
    pglUniform1i(lu_u[0], 0);
    pglUniform1i(lu_u[1], 1);
    pglUniform4f(lu_u[2], sx, sy, lu_tw, lu_th);
    pglUniform4f(lu_u[3], e, w, h, rouge);
    pglUniform1i(lu_u[5], 2);
    pglUniform1f(lu_u[6], cache != 0);
    pglUniform4f(lu_u[7], t_o[0] + s->gr[0] * s->w / s->W * t_o[2] - x0, y1 - t_o[1] - s->gr[1] * s->h / s->H * t_o[2], pas,
                 op_f2 == 0 ? 1e6f : op_f2 == 1 ? 1 : pas);
    {
        float g = s->cam ? s->z * s->w / s->W : 0;
        if (g < e) g = e;
        if (g > 12) g = 12;
        pglUniform3f(lu_u[4], g, 1 / (e * lu_w), 1 / (e * lu_h));
    }
    if (cache) {
        pglActiveTexture(GL_TEXTURE0 + 2);
        glBindTexture(GL_TEXTURE_2D, lu_t[2]);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, lu_w, lu_h, 0, GL_ALPHA, GL_UNSIGNED_BYTE, cache);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    }
    pglActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, lu_t[1]);
    pglActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, lu_t[0]);
    if (cache) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    } else
        glDisable(GL_BLEND);
    glBegin(GL_TRIANGLE_STRIP);
    glTexCoord2f(0, 0);
    glVertex2f(x, y);
    glTexCoord2f(1, 0);
    glVertex2f(X, y);
    glTexCoord2f(0, 1);
    glVertex2f(x, Y);
    glTexCoord2f(1, 1);
    glVertex2f(X, Y);
    glEnd();
    pglUseProgram(0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
}
/* returns 0 if nothing changed since last time */
static int mv_on = 1, mv_prevu;
#include "rain.h"
#include "ring.h"
#include "scope.h"
#include "binoculars.h"
#include "wave.h"
static int t_compose(int force)
{
    static int gen = -1, ox, oy;
    static GLuint ovue;
    static float px, py, pz, pa, pph;
    EnterCriticalSection(&t_cs);
    if (t_cur < 0) {
        LeaveCriticalSection(&t_cs);
        return 0;
    }
    Tr *s = &tr_[t_cur];
    float x = 0, y = 0, z = 1;
    double t = heure();
    GLuint vue = 0;
    if (s->cam) t_camera(t, &x, &y, &z);
    if (s->rot && t_prec >= 0) {
        double a = (t - t_t0) / t_T;
        if (s->rot == 1) {
            x = s->x;
            y = s->y;
            z = s->z;
        }
        if (a < 1) {
            vue = tr_[t_prec].t[0];
            for (int k = 0; k < s->nk; k++)
                if (s->kj[k] <= a * s->K + .01) vue = s->kt[k];
        }
    }
    float av = 1; /* progress between the last two frames */
    if ((s->np[0] || s->np[1] || s->ln) && t_prec >= 0) {
        av = (float)((t - t_t0) / t_T);
        av = av < 0 ? 0 : av > 1 ? 1 : av;
    }
    float ph = 0; /* turn of the ground ring */
    if (s->an) {
        ph = (float)((t - t_t0) / t_T);
        ph = s->a_p[0] + (s->a_p[1] - s->a_p[0]) * (ph < 0 ? 0 : ph > 1 ? 1 : ph);
        ph = fmodf(floorf(ph + 16.001f), 16); /* its pictures as they are: moving the points between two pixels makes them tremble */
    }
    int dx = 0, dy = 0;
    POINT p;
    if (s->cur && GetForegroundWindow() == hw && GetCursorPos(&p)) {
        {
            int X = p.x - s->vx, Y = p.y - s->vy;
            X = X < 0 ? 0 : X >= s->w ? s->w - 1 : X;
            Y = Y < 0 ? 0 : Y >= s->h ? s->h - 1 : Y;
            p.x = X + s->vx;
            p.y = Y + s->vy;
        }
        dx = (int)floorf(p.x - s->vx + .5f - s->bx * s->w / s->W + .5f);
        dy = (int)floorf(p.y - s->vy + .5f - s->by * s->h / s->H + .5f);
    }
    if (!force && gen == t_gen && ox == dx && oy == dy && px == x && py == y && pz == z && ovue == vue && pa == av && pph == ph) {
        LeaveCriticalSection(&t_cs);
        return 0;
    }
    gen = t_gen;
    ovue = vue;
    ox = dx;
    oy = dy;
    px = x;
    py = y;
    pz = z;
    pa = av;
    pph = ph;
    pglUseProgram(0);
    pglBindFramebuffer(GL_FRAMEBUFFER, 0);
    pglActiveTexture(GL_TEXTURE0);
    glDrawBuffer(GL_BACK);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_BLEND);
    glColor4f(1, 1, 1, 1);
    glEnable(GL_TEXTURE_2D);
    int b = DH - s->vy - s->h;
    glDisable(GL_SCISSOR_TEST);
    if (s->w != DW || s->h != DH) {
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    glEnable(GL_SCISSOR_TEST);
    glScissor(s->vx, b, s->w, s->h);
    glViewport(s->vx, b, s->w, s->h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, s->w, s->h, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    int glisse = s->cam && t_prec >= 0 && (x != s->x || y != s->y || z != s->z);
    Tr *p_ = t_prec >= 0 ? &tr_[t_prec] : 0;
    GLuint vu_s = vue && vue != (p_ ? p_->t[0] : 0) ? vue : s->t[0];
    t_o[0] = t_o[1] = 0;
    t_o[2] = 1;
    if (vue && s->rot == 1)
        t_quad(vue, 0, 0, s->w, s->h, s->w, s->h, 0, 0);
    else if (vue && vue == p_->t[0]) { /* first in-between view not ready yet */
        if (glisse) t_scene(s, s->t[0], x, y, z, 1);
        t_scene(p_, vue, x, y, z, 0);
    } else {
        if (glisse) t_scene(p_, p_->t[0], x, y, z, 1);
        t_scene(s, vue ? vue : s->t[0], x, y, z, 0);
    }
    GLuint fo_s = s->at[2];
    if (s->onde && s->an) {
        if (vue == (p_ ? p_->t[0] : 0) && vue) fo_s = 0;
        for (int k = 0; k < s->nk; k++)
            if (vue && s->kt[k] == vue) fo_s = s->kf[k];
    }
    if (s->cur) an_dessine(s, ph, s->bx * s->w / s->W + dx, s->by * s->h / s->H + dy, t_o[0], t_o[1], t_o[2], vu_s, fo_s, b);
    pl_dessine(s, av);
    lo_affiche(s, p_, av, x, y, z, b);
    if (s->bd > 0) {
        glClearColor(0, 0, 0, 1);
        glScissor(s->vx, b, s->w, s->bd);
        glClear(GL_COLOR_BUFFER_BIT);
        glScissor(s->vx, b + s->h - s->bd, s->w, s->bd);
        glClear(GL_COLOR_BUFFER_BIT);
        glScissor(s->vx, b, s->w, s->h);
    } /* cutscene bars */
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    if (s->ui) t_quad(s->t[1], 0, 0, s->w, s->h, s->w, s->h, 0, 0);
    if (s->cur && s->lu && lu_d) t_lentille(s, s->bx * s->w / s->W + dx, s->by * s->h / s->H + dy, b, s->le, s->lu == 2, 0);
    if (s->cur) t_quad(s->t[2], dx, dy, dx + s->w, dy + s->h, s->w, s->h, 0, 0);
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);
    glFlush();
#if TEST /* file FILM "x y w h": 48 successive displayed pictures */
    {
        static int nf = -1, r[4];
        static u8 *o;
        static struct {
            double t, a;
            int id;
        } q[48];
        if (nf < 0 && GetFileAttributesA("FILM") != ~0u) {
            FILE *f = fopen("FILM", "r");
            if (f && fscanf(f, "%d %d %d %d", r, r + 1, r + 2, r + 3) == 4) nf = 0;
            if (f) fclose(f);
            DeleteFileA("FILM");
            if (!nf && !(o = malloc(r[2] * r[3] * 3 * 48))) nf = -1;
        }
        if (nf >= 0) {
            glReadBuffer(GL_BACK);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(r[0], DH - r[1] - r[3], r[2], r[3], GL_RGB, GL_UNSIGNED_BYTE, o + r[2] * r[3] * 3 * nf);
            q[nf].t = t;
            q[nf].a = (t - t_t0) / t_T;
            q[nf++].id = s->id * 10 + s->rot;
            if (nf == 48) {
                FILE *f = fopen("film.tmp", "wb");
                fwrite(r, 4, 4, f);
                fwrite(q, sizeof q, 1, f);
                fwrite(o, r[2] * r[3] * 3, 48, f);
                fclose(f);
                MoveFileExA("film.tmp", "film.bin", 1);
                free(o);
                nf = -1;
            }
        }
    }
#endif
    if (t_photo) {
        int n = s->w * s->h * 3;
        u8 *o = malloc(n);
        glReadBuffer(GL_BACK);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(s->vx, b, s->w, s->h, GL_RGB, GL_UNSIGNED_BYTE, o);
        FILE *f = fopen("photo.tmp", "wb");
        if (f) {
            fprintf(f, "P6\n%d %d\n255\n", s->w, s->h);
            for (int j = s->h - 1; j >= 0; j--) fwrite(o + j * s->w * 3, 1, s->w * 3, f);
            fclose(f);
            MoveFileExA("photo.tmp", "photo.ppm", 1);
        }
        free(o);
        t_photo = 0;
    }
    LeaveCriticalSection(&t_cs);
    return 1;
}
static DWORD WINAPI t_boucle(void *a)
{
    (void)a;
    HDC d = GetDC(hw);
    if (!wglMakeCurrent(d, t_rc)) {
        L("display thread: no context %lu\n", GetLastError());
        return 1;
    }
    BOOL(WINAPI * si)(int) = (void *)wglGetProcAddress("wglSwapIntervalEXT");
    if (si) si(1);
    DEVMODEA m;
    memset(&m, 0, sizeof m);
    m.dmSize = sizeof m;
    double pas = 1. / 240;
    if (EnumDisplaySettingsA(0, ENUM_CURRENT_SETTINGS, &m) && m.dmDisplayFrequency >= 50) pas = 1. / m.dmDisplayFrequency;
    t_pas = pas;
    L("smooth display: screen %lu Hz\n", m.dmDisplayFrequency);
    timeBeginPeriod(1);
    while (!t_stop) {
        double t = heure();
        if (!t_compose(t_photo)) {
            Sleep(1);
            continue;
        }
        SwapBuffers(d);
        InterlockedIncrement(&t_nb); /* if waiting for the screen has no effect, do not spin */
        double r = pas * .9 - (heure() - t);
        if (r > .001) Sleep((DWORD)(r * 1000));
    }
    wglMakeCurrent(0, 0);
    ReleaseDC(hw, d);
    return 0;
}
/* end-of-frame wait of the game (0x415140), same duration: instead of spinning, Wine reads the mouse there (no message removed) */
static double at_ms, at_som; /* time the game had left in its last frames, in ms (it may wait several times) */
static void __cdecl attente(float ms)
{
    if (ms > 0) at_som += ms;
    LARGE_INTEGER q;
    QueryPerformanceFrequency(&q);
    double f = (double)q.QuadPart;
    QueryPerformanceCounter(&q);
    double fin = q.QuadPart / f + ms * .001, t;
    for (;;) {
        QueryPerformanceCounter(&q);
        t = q.QuadPart / f;
        if (t >= fin) return;
        if (fin - t > .003) {
            GetQueueStatus(QS_MOUSE);
            Sleep(1);
        }
    }
}
static void t_lance(void)
{
    lu_pr = an_pr = an_tf = lo_pr = lo_t = 0;
    LARGE_INTEGER q;
    QueryPerformanceFrequency(&q);
    t_f = (double)q.QuadPart;
    static int cs_;
    if (!cs_) {
        cs_ = 1;
        InitializeCriticalSection(&t_cs);
    }
    t_stop = 0;
    t_cur = t_prec = -1;
    memset(tr_, 0, sizeof tr_);
    t_rc = wglCreateContext(dc);
    if (t_rc && wglShareLists(rc, t_rc))
        t_fil = CreateThread(0, 0, t_boucle, 0, 0, 0);
    else {
        L("smooth display unavailable %lu\n", GetLastError());
        if (t_rc) wglDeleteContext(t_rc);
        t_rc = 0;
    }
}
static void t_arrete(void)
{
    if (!t_fil) return;
    t_stop = 1;
    WaitForSingleObject(t_fil, 2000);
    CloseHandle(t_fil);
    t_fil = 0;
    wglDeleteContext(t_rc);
    t_rc = 0;
}
/* map, water and 2D picture of the current frame, kept on the graphics card for the in-between views */
static GLuint fd_t, fd_f;
static int fd_w, fd_h, fd_ok;
static void fond_copie(int rend)
{
    if (!rend) {
        fd_ok = 0;
        if (!fd_f) pglGenFramebuffers(1, &fd_f);
        if (!fd_t) glGenTextures(1, &fd_t);
        if (fd_w != vw || fd_h != vh) {
            fd_w = vw;
            fd_h = vh;
            pglActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, fd_t);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, vw, vh, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
            filtre(0);
            pglBindFramebuffer(GL_FRAMEBUFFER, fd_f);
            pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fd_t, 0);
        }
        fd_ok = 1;
    }
    pglBindFramebuffer(GL_READ_FRAMEBUFFER, rend ? fd_f : fbo);
    pglBindFramebuffer(GL_DRAW_FRAMEBUFFER, rend ? fbo : fd_f);
    pglBlitFramebuffer(0, 0, vw, vh, 0, 0, vw, vh, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    pglBindFramebuffer(GL_FRAMEBUFFER, fbo);
}
/* room: the waves come between two models, and so does the ground kept for the ring in the in-between views */
static int on_coupe(int k) { return pi_m && ((on_la() && on_ici(k)) || (rt_on && (rt_on == 1 || on_la()) && an_.pret && k == an_.nb)); }
static void on_place(int k)
{
    if (!on_coupe(k)) return;
    on_dessine(rt_on ? rt_a : 1, k);
    if (rt_on && k == an_.nb) an_vue();
    pglActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, tocc);
    pglActiveTexture(GL_TEXTURE0);
}
/* marker on the ground: its pixels are those of the map, on the grid of the map, with the same filter. base: the full-screen square */
static void rep_dessine(Vu *v, int base)
{
    int k = 0;
    while (k < NREP && &rep_[k].m != v->m) k++;
    if (k == NREP) return;
    float e = rep_[k].e, x = v->x, y = v->y;
    if (!pi_m) {
        int g = mapok && fabsf(mzo - e) < .01f;
        float gx = g ? -(msx + mox) * mzo : e == 1 ? 0 : v->xr, gy = g ? -(msy + moy) * mzo : e == 1 ? 0 : v->yr;
        x = gx + floorf((x - gx) / e + .5f) * e;
        y = gy + floorf((y - gy) / e + .5f) * e;
    }
    x -= rep_[k].ox * e;
    y -= rep_[k].oy * e;
    float K = (float)vw / W, l = (float)vh / H;
    int x0 = (int)floorf(x * K), y0 = (int)floorf(y * l), x1 = (int)ceilf((x + rep_[k].w * e) * K), y1 = (int)ceilf((y + rep_[k].h * e) * l);
    x0 = max(x0, 0);
    y0 = max(y0, 0);
    x1 = min(x1, vw);
    y1 = min(y1, vh);
    if (x1 <= x0 || y1 <= y0) return;
    glViewport(0, 0, vw, vh);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_SCISSOR_TEST);
    glScissor(x0, vh - y1, x1 - x0, y1 - y0);
    fl_(ptet, op_f2);
    pglUniform4f(cS, W, H, rep_[k].w, rep_[k].h);
    pglUniform3f(cD, x, y, e);
    pglUniform4f(cM, 0, 0, 0, 0);
    pglUniform4f(cO, v->ox_, v->oy_, v->bw, v->bh);
    pglUniform4f(cB, v->bx, v->by, 0, 0);
    glBindTexture(GL_TEXTURE_2D, rep_[k].t);
    glDrawArrays(GL_TRIANGLE_STRIP, base, 4);
    fl_(ptet, op_f3);
    glDisable(GL_SCISSOR_TEST);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_BLEND);
}
static void scene_(void)
{
    if (!rt_on) coupes();
    if (!rt_on)
        for (int i = 0; i < nvu; i++)
            if (vu[i].rep) {
                int k = rep_suit(&vu[i]);
                if (k >= 0) {
                    vu[i].x = vu[k].x;
                    vu[i].y = vu[k].y;
                }
            }

    pglBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, vw, vh);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDepthMask(1);
    glClearDepth(1);
    glClear(GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    en_debut();
    V q[4] = {{-1, 1, 0, 0, 0}, {1, 1, 0, 1, 0}, {-1, -1, 0, 0, 1}, {1, -1, 0, 1, 1}};
    if (rt_on == 2) {
        fond_copie(1);
        on_dessine(rt_a, -1);
        if (!pi_m) an_vue();
        goto modeles;
    }
    pglActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tbg);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 2);
    static int bw, bh;
    if (bw != W || bh != H) {
        bw = W;
        bh = H;
        glTexImage2D(GL_TEXTURE_2D, 0, 0x8D62, W, H, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, front);
        int f = GL_NEAREST;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, f);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f);
    } else
        envoi(0, 0, W, H, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, 2, front);
    if (mapok && actif) {
        for (int i = 0; i < nvig; i++)
            for (int y = vig[i][1]; y < vig[i][3]; y++)
                for (int x = vig[i][0]; x < vig[i][2]; x++) mapvue[y * W + x] = ~front[y * W + x];
        pglActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, tvue);
        envoi(0, 0, W, H, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, 2, mapvue);
        pglActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, tmap);
        if (sol_neuf) envoi(0, 0, msw, msh, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, 2, mapsrc);
        sol_neuf = 0;
        pglActiveTexture(GL_TEXTURE0);
        pglUseProgram(pmap);
        pglUniform4f(uMS, W, H, msw, msh);
        pglUniform4f(uMO, mox, moy, mzo, 0);
    } else
        pglUseProgram(pbg);
    pglBindBuffer(GL_ARRAY_BUFFER, vbo);
    pglBufferData(GL_ARRAY_BUFFER, sizeof q, q, GL_STREAM_DRAW);
    attr();
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    if (mapok && actif && eauok && neauv) {
        pglUseProgram(peau);
        pglUniform4f(aT, eaux, eauy, eaus, 0);
        pglUniform4f(aS, W, H, 0, 0);
        pglUniform4f(aO, mox, moy, mzo, 0);
        {
            float p = pas3(mzo, 1);
            int z = mzo != 1.f;
            pglUniform3f(aP, z ? phase(-(msx + mox) * mzo, p) : 0, z ? phase(-(msy + moy) * mzo, p) : 0, op_f2 ? 0 : p);
        }
        pglActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, tmasq);
        pglActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, tbg);
        pglActiveTexture(GL_TEXTURE0);
        pglBufferData(GL_ARRAY_BUFFER, neauv * sizeof(V), ((V *)eauv_), GL_STREAM_DRAW);
        attr();
        for (int i = 0; i < neaul; i++) {
            GLuint t = texp((u8 *)eaul[i].T, 256, 256, (u16 *)eaul[i].Q, 0);
            if (!t) continue;
            glBindTexture(GL_TEXTURE_2D, t);
            filtre(op_f2 == 1);
            glDrawArrays(GL_TRIANGLES, eaul[i].first, eaul[i].n);
        }
    }
    if (!rt_on && mv_prevu) fond_copie(0);
    if (!rt_on) on_dessine(1, -1);
    if (!rt_on && !an_fait) an_fond();
modeles:
    if (nvu) {
        int tot;
        for (int i = 0; i < nvu; i++) {
            Vu *v = &vu[i];
            int nc = 0;
            if (rt_on) continue;
            for (int y = 0; y < v->bh; y++) {
                u16 *f = front + (v->by + y) * W + v->bx, *a = v->av + y * v->bw;
                u8 *o = occ + (v->oy_ + y) * AT + v->ox_;
                if (v->ly >= 0) {
                    int i0 = (v->by + y) * W + v->bx;
                    for (int x = 0; x < v->bw; x++) {
                        int c = ui_m[v->ly][i0 + x] && ui_p[v->ly][i0 + x] != a[x];
                        o[x] = c ? 255 : 0;
                        nc += c;
                    }
                } else
                    for (int x = 0; x < v->bw; x++) {
                        int c = f[x] != a[x];
                        o[x] = c ? 255 : 0;
                        nc += c;
                    }
            }
            if (nc * 10 > v->bw * v->bh * 9)
                for (int y = 0; y < v->bh; y++) memset(occ + (v->oy_ + y) * AT + v->ox_, 255, v->bw);
        }
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        pglActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, tocc);
        if (!rt_on) envoi(0, 0, AT, ay + ah > AH ? AH : ay + ah, GL_RED, GL_UNSIGNED_BYTE, 1, occ);
        pglActiveTexture(GL_TEXTURE0);
        int *of = sc_of;
        tot = fe_place(of);
        vb_envoi(of, tot, q, rt_on == 2 && !rt_mel_ ? 1 + (sb_n + 1) % NSUB : 0);
        if (rt_on != 2 || fe_re) fe_dessine(of);
        for (int d = 0; d < nvu;) {
            on_place(d);
            if (vu[d].ly >= 0 || !(vu[d].s > 0 && vu[d].s < 64)) {
                d++;
                continue;
            } /* one group per scale: the scene, then what the game draws without zoom */
            float z = vu[d].s, p = pas3(z, 1);
            int f = d, cale = mapok && mzo != 1.f && fabsf(z - mzo) < .01f;
            while (f < nvu && (vu[f].ly >= 0 || fabsf(vu[f].s - z) < .001f) && (f == d || !on_coupe(f))) f++;
            float gx = cale ? phase(-(msx + mox) * mzo, p) : 0, gy = cale ? phase(-(msy + moy) * mzo, p) : 0;
            /* below MAX, the points are visible: each character has its own grid, which moves with it. On a common, still grid its points
             * change at every step, and the eye sees a much finer picture than the setting */
            int grilles = rd_n() && p > 1.01f, ouvert = 0, pose = d, feuille = 0; /* ouvert: target in use; pose: first character of the
                                                                                                    sheet to place */
            for (int i = d; i < f; i++) {
                ouvert |= vu[i].on && vu[i].ly < 0;
                feuille |= fe_c[i].on;
            }
            if (!feuille) ouvert = 1;
            if (ouvert) cib_ouvre(grilles, p, gx, gy);
            for (int i = d; ouvert && i < f; i++) {
                if (vu[i].on && vu[i].ly < 0) { /* room drawn separately */
                    static int tw, th;
                    if (!tonde) {
                        glGenTextures(1, &tonde);
                        pglGenFramebuffers(1, &fonde);
                    }
                    glBindTexture(GL_TEXTURE_2D, tonde);
                    if (tw != cib[2].w || th != cib[2].h) {
                        tw = cib[2].w;
                        th = cib[2].h;
                        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, tw, th, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
                        filtre(0);
                        pglBindFramebuffer(GL_FRAMEBUFFER, fonde);
                        pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tonde, 0);
                        pglBindFramebuffer(GL_FRAMEBUFFER, fbo);
                    }
                    occ[AT * AH - 1] = 0;
                    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                    pglActiveTexture(GL_TEXTURE1);
                    glTexSubImage2D(GL_TEXTURE_2D, 0, AT - 1, AH - 1, 1, 1, GL_RED, GL_UNSIGNED_BYTE, occ + AT * AH - 1);
                    pglActiveTexture(GL_TEXTURE0);
                    uni_(&vu[i], i, 1);
                    lots(vu[i].m, of[i], 0);
                    pglBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
                    pglBindFramebuffer(GL_DRAW_FRAMEBUFFER, fonde);
                    pglBlitFramebuffer(0, 0, c_w, c_h, 0, 0, c_w, c_h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
                    pglBindFramebuffer(GL_FRAMEBUFFER, fbo);
                    cib_vide();
                    break;
                }
            }
            for (; d < f; d++) {
                Vu *v = &vu[d];
                Mod *m = v->m;
                if (v->ly >= 0) continue;
                if (fe_c[d].on) {
                    if (ouvert) {
                        cib_fin(tot, 0, 0, vw, vh);
                        ouvert = 0;
                        pose = d;
                    }
                    continue;
                }
                if (v->rep) {
                    if (ouvert)
                        cib_fin(tot, 0, 0, vw, vh);
                    else
                        fe_pose(pose, d);
                    ouvert = 0;
                    pose = d + 1;
                    rep_dessine(v, tot);
                    continue;
                }
                if (!ouvert) {
                    fe_pose(pose, d);
                    cib_ouvre(grilles, p, gx, gy);
                    ouvert = 1;
                }
                int cou = v->cw < W || v->ch < H, dm = 0;
                if (grilles) {
                    float ma = 4 * v->s, b[4] = {v->x - (int)m->ox * v->s - ma, v->y - (int)m->oy * v->s - ma,
                                                 v->x + ((int)m->w - (int)m->ox) * v->s + ma, v->y + ((int)m->h - (int)m->oy) * v->s + ma};
                    if (m->piece || v->on || cou) {
                        b[0] = b[1] = 0;
                        b[2] = W;
                        b[3] = H;
                        cib_place(b, gx, gy, tot, 0);
                    } else {
                        dm = !v->demi;
                        cib_place(b, phase(v->x, p), phase(v->y, p), tot, dm ? v : 0);
                    }
                }
                uni_(v, d, dm ? 2 : 0);
                if (cou) cadre(v);
                if (v->on) {
                    onde4k(v, tot);
                    pglUseProgram(prog);
                    glEnable(GL_DEPTH_TEST);
                    glEnable(GL_CULL_FACE);
                } else if (v->con)
                    contour4k(v, of[d]);
                else
                    lots(m, of[d], v->demi);
                if (cou) glDisable(GL_SCISSOR_TEST);
            }
            if (ouvert)
                cib_fin(tot, 0, 0, vw, vh);
            else
                fe_pose(pose, f);
        }
        on_place(nvu);
        base_ = tot;
    } else {
        base_ = 0;
        pglBindBuffer(GL_ARRAY_BUFFER, vbo);
        pglBufferData(GL_ARRAY_BUFFER, sizeof q, q, GL_STREAM_DRAW);
        attr();
    }
}
/* rotating room: after the complete frame (already published, it will be shown last), the in-between views are drawn in the order the other
 * thread needs them. Characters go straight from their old place to the new one */
static GLuint sb_t[NSUB], sb_f[NSUB], sb_b;
/* around the ring: the ground of this view, when a wave distorts it */
static void an_vue(void)
{
    if (!(on_la() || rt_on == 1) || !an_.pret || an_.fw <= 0 || an_.fh <= 0) return;
    int k = (sb_n + 1) % NSUB;
    if (!sb_f[k]) glGenTextures(1, &sb_f[k]);
    pglActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sb_f[k]);
    glCopyTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, an_.fx, vh - an_.fy - an_.fh, an_.fw, an_.fh, 0);
    filtre(0);
}
static int sb_w, sb_h;
static int rt_nb, rt_mel;
static double rt_ms;
typedef struct {
    u32 cle;
    float x, y, P[3], sx, sy;
    int ex, nv, nl, d;
    u32 sig;
} Pos;
static V avv[150000], mel[150000];
static int navv;
static u32 signe(Mod *m)
{
    u32 h = m->nl;
    for (int j = 0; j < m->nl; j++) h = h * 33 + m->l[j].tex * 7 + m->l[j].n;
    return h;
}
static Pos av_[250];
static int nav;
static float av_R[9], av_x, av_y, av_z;
static u32 av_g;
static int av_p; /* the previous frame was a room */
static double av_t;
static int av_id = -1;
static void rt_garde(double t)
{
    nav = navv = 0;
    av_id = ca_id;
    av_g = ca_ok ? ca_g : 0;
    av_p = pi_m != 0;
    if (!av_g) return;
    memcpy(av_R, pi_R, sizeof av_R);
    av_x = ca_x;
    av_y = ca_y;
    av_z = ca_z;
    av_t = t;
    for (int i = 0; i < nvu; i++)
        if (vu[i].cle && vu[i].ly < 0) {
            av_[nav].cle = vu[i].cle;
            Pos *p = &av_[nav++];
            Mod *m = vu[i].m;
            p->x = vu[i].x;
            p->y = vu[i].y;
            p->sx = vu[i].sx;
            p->sy = vu[i].sy;
            p->ex = vu[i].ex;
            memcpy(p->P, vu[i].P, 12);
            p->nv = 0;
            if (!vu[i].con && (pi_m || !rd_n()) && navv + m->nv <= 150000) { /* otherwise nobody needs the old mesh */
                p->nv = m->nv;
                p->nl = m->nl;
                p->d = navv;
                p->sig = signe(m);
                memcpy(avv + navv, m->v, m->nv * sizeof(V));
                navv += m->nv;
            }
        }
}
static int rt_tourne(double t)
{
    if (!t_fil || !pi_m || !av_p || !ca_ok || !av_g || av_id == ca_id || av_g != ca_g || t - av_t > .15 || ca_z != av_z) return 0;
    float tr = 0, d = 0;
    for (int i = 0; i < 9; i++) {
        tr += pi_R[i] * av_R[i];
        float e = fabsf(pi_R[i] - av_R[i]);
        if (e > d) d = e;
    }
    return d > 1e-4f && tr > 1 + 2 * .8f; /* less than 37 degrees */
}
/* moving characters: same idea with the room or map still. The views are drawn for the new camera, the other thread slides them with the
 * scene. Characters go in a straight line from their old place to the new one; in MAX rendering, a pose
 * whose mesh kept its layout is blended as well (below, the points would change all the time) */
static struct {
    float dx, dy;
    int a; /* position in av_ of the old mesh, -1: not blended */
} mv_[250];
static int mv_nb;
static int mv_a(int i) { return rt_on == 2 ? mv_[i].a : -1; }
static V *mv_v(int i, float *sx, float *sy) /* old mesh of a character; what its origin moved by */
{
    Pos *p = &av_[mv_[i].a];
    *sx = vu[i].sx - p->sx;
    *sy = vu[i].sy - p->sy;
    return avv + p->d;
}
static int mv_bouge(double t)
{
    mv_nb = 0;
    if (TEST && GetFileAttributesA("MVOFF") != ~0u) return 0;
    if (!mv_on || !t_fil || !ca_ok || !av_g || av_id == ca_id || av_g != ca_g || av_p != (pi_m != 0) || t - av_t > .15 || !(av_z > 0))
        return 0;
    static u8 pris[250];
    memset(pris, 0, sizeof pris);
    float r = ca_z / av_z;
    if (r < .6f || r > 1.7f) return 0;
    for (int i = 0; i < nvu; i++) {
        Vu *v = &vu[i];
        mv_[i].dx = mv_[i].dy = 0;
        mv_[i].a = -1;
        if (!v->cle || v->ly >= 0 || v->por || v->rep) continue;
        for (int k = 0; k < nav; k++) {
            if (pris[k] || av_[k].cle != v->cle) continue;
            pris[k] = 1;
            float X = (av_[k].x - av_x) * r - (v->x - ca_x), Y = (av_[k].y - av_y) * r - (v->y - ca_y), l = 60 * ca_z;
            if (fabsf(X) > l || fabsf(Y) > l) break; /* moved elsewhere at once */
            if (fabsf(X) > .02f || fabsf(Y) > .02f) {
                mv_[i].dx = X;
                mv_[i].dy = Y;
                mv_nb++;
            }
            Mod *m = v->m;
            Pos *p = &av_[k];
            if (rd_n() || v->con || m->piece || !p->nv || p->nv != m->nv || p->nl != m->nl || p->sig != signe(m)) break;
            V *o = avv + p->d, *c = m->v;
            int pareil = 1, bon = 1;
            for (int j = 0; j < m->nv; j++) {
                if (o[j].u != c[j].u || o[j].v != c[j].v || fabsf(o[j].x - c[j].x) > 25 || fabsf(o[j].y - c[j].y) > 25) {
                    bon = 0;
                    break;
                }
                if (o[j].x != c[j].x || o[j].y != c[j].y || o[j].z != c[j].z) pareil = 0;
            }
            if (bon && !pareil) {
                mv_[i].a = k;
                mv_nb++;
            }
            break;
        }
    }
    mv_nb += on_la();
    return mv_nb > 0;
}
/* views sent to the card and not finished yet: up to three at a time, each one is given to the display thread when it is done */
static struct {
    void *f;
    int j, k;
    double t;
} rq_[3];
static int rq_n;
static void rq_rend(Tr *s, int K, double *lat, int attendre)
{
    while (rq_n) {
        if (rq_[0].f) {
            GLenum e = pAttend(rq_[0].f, 1, attendre ? 50000000ull : 0);
            if (e == 0x911B && !attendre) return; /* not finished */
            pOteFence(rq_[0].f);
        }
        *lat += .3 * (heure() - rq_[0].t - *lat);
        EnterCriticalSection(&t_cs);
        s->kj[s->nk] = rq_[0].j;
        s->kt[s->nk] = sb_t[rq_[0].k];
        s->kf[s->nk] = sb_f[rq_[0].k];
        s->K = K;
        s->nk++;
        t_gen++;
        LeaveCriticalSection(&t_cs);
        rq_n--;
        memmove(rq_, rq_ + 1, rq_n * sizeof *rq_);
        attendre = 0;
    }
}
static void rt_vues(int ti, double t0, int mode)
{
    if (sb_w != vw || sb_h != vh) {
        sb_w = vw;
        sb_h = vh;
        if (!sb_t[0]) glGenTextures(NSUB, sb_t);
        for (int k = 0; k < NSUB; k++) {
            glBindTexture(GL_TEXTURE_2D, sb_t[k]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, vw, vh, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
            filtre(0);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
        }
    }
    static Vu sv[250];
    int n = nvu;
    memcpy(sv, vu, n * sizeof(Vu));
    double T = t_T;
    int K = (int)(T / t_pas + .5);
    if (K > 10) K = 10;
    static double couts[2] = {.0015, .0015}, lats[2] = {.0015, .0015}, passe;
    double *co = &couts[mode - 1], *lat = &lats[mode - 1], cout = *co, deb = heure();
    int faits = 0, der = 0, re = 0;
    /* with points as fine as the game's pixels, the picture of a character depends on its place on the common grid: a moving one is
     * drawn again for each view, otherwise it could only jump by whole pixels and would tremble. The same when the scenery half hides it
     * (a lorry behind a tree): what hides it is then part of its picture, and would move with it */
    for (int i = 0; mode == 2 && i < n; i++)
        re |= fe_c[i].mob = mv_[i].a >= 0 || (fe_c[i].on && (fe_c[i].p <= 1.01f || (vu[i].demi && vu[i].mw)) && (mv_[i].dx != 0 || mv_[i].dy != 0));
    double budget = T * .4;
    if (mode == 2) { /* only the time the game does not use */
        budget = (at_ms * .001 + passe) * .8;
        if (budget > T * .7) budget = T * .7;
    }
    double fin = mode == 2 ? deb + budget - cout : t0 + T * .45;
    Tr *s = &tr_[ti];
    static u32 vus[250];
    {
        int k = (int)(budget / cout) + 1;
        if (K > k) K = k;
    }
    for (;;) {
        rq_rend(s, K, lat, rq_n == 3);
        double t = heure();
        if (t > fin) break;
        int j = (int)ceil((t + *lat - t0) / T * K);
        if (der >= j) j = der + 1;
        if (j < 1) j = 1;
        if (j >= K || s->nk + rq_n >= NSUB - 2) break;
        der = j;
        float a = (float)j / K, A[9];
        for (int i = 0; i < 9; i++) A[i] = av_R[i] + (pi_R[i] - av_R[i]) * a;
        {
            float *x = A, *y = A + 3, *z = A + 6, l = 1 / sqrtf(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]);
            for (int i = 0; i < 3; i++) x[i] *= l;
            float p = x[0] * y[0] + x[1] * y[1] + x[2] * y[2];
            for (int i = 0; i < 3; i++) y[i] -= p * x[i];
            l = 1 / sqrtf(y[0] * y[0] + y[1] * y[1] + y[2] * y[2]);
            for (int i = 0; i < 3; i++) y[i] *= l;
            float c[3] = {x[1] * y[2] - x[2] * y[1], x[2] * y[0] - x[0] * y[2], x[0] * y[1] - x[1] * y[0]};
            p = c[0] * z[0] + c[1] * z[1] + c[2] * z[2];
            for (int i = 0; i < 3; i++) z[i] = p < 0 ? -c[i] : c[i];
        }
        for (int i = 0; i < 3; i++)
            for (int k = 0; k < 3; k++)
                rt_R[3 * i + k] = A[3 * i] * pi_R[3 * k] + A[3 * i + 1] * pi_R[3 * k + 1] + A[3 * i + 2] * pi_R[3 * k + 2];
        float ex = (av_x - ca_x) * (1 - a), ey = (av_y - ca_y) * (1 - a);
        int nm = 0, nmel = 0;
        static struct {
            Mod *m;
            V *v;
        } ech[250];
        memset(vus, 0, sizeof vus);
        for (int i = 0; mode == 2 && i < n; i++) {
            Vu *v = &vu[i];
            v->x += v->gx = mv_[i].dx * (1 - a);
            v->y += v->gy = mv_[i].dy * (1 - a);
            Mod *m = v->m;
            if (mv_[i].a < 0 || fe_c[i].lot || nmel + m->nv > 150000) continue; /* lot: blended when it is sent */
            int deja = 0;
            for (int k = 0; k < nm; k++)
                if (ech[k].m == m) deja = 1;
            if (deja) continue;
            V *d = mel + nmel, *o = avv + av_[mv_[i].a].d, *c = m->v;
            float b = 1 - a, sx = v->sx - av_[mv_[i].a].sx, sy = v->sy - av_[mv_[i].a].sy;
            for (int k = 0; k < m->nv; k++) {
                d[k] = c[k];
                d[k].x += (o[k].x - c[k].x + sx) * b;
                d[k].y += (o[k].y - c[k].y + sy) * b;
                d[k].z += (o[k].z - c[k].z) * b;
            }
            ech[nm].m = m;
            ech[nm++].v = c;
            m->v = d;
            nmel += m->nv;
            rt_mel++;
        }
        for (int i = 0; mode == 1 && i < n; i++) {
            Vu *v = &vu[i];
            if (v->ly >= 0 || v->por || v->rep) continue;
            float dx = ex, dy = ey;
            Pos *p = 0;
            if (v->cle)
                for (int k = 0; k < nav; k++)
                    if (!vus[k] && av_[k].cle == v->cle) {
                        float X = (av_[k].x - v->x) * (1 - a), Y = (av_[k].y - v->y) * (1 - a);
                        vus[k] = 1;
                        if (fabsf(X) < W / 3 && fabsf(Y) < H / 3) {
                            dx = X;
                            dy = Y;
                            p = &av_[k];
                        }
                        break;
                    }
            if (v->ex) {
                float Q[3];
                for (int k = 0; k < 3; k++) Q[k] = v->P[k] + (p && p->ex ? (p->P[k] - v->P[k]) * (1 - a) : 0);
                dx = ca_x + ex + ca_z * (pi_m->dox + A[0] * Q[0] + A[1] * Q[1] + A[2] * Q[2]) - v->x;
                dy = ca_y + ey + ca_z * (pi_m->doy + A[3] * Q[0] + A[4] * Q[1] + A[5] * Q[2]) - v->y;
            }
            /* same mesh as in the previous frame: it turns too, vertex by vertex */
            if (p && !v->con && p->nv && p->nv == v->m->nv && p->nl == v->m->nl && nmel + p->nv <= 150000 && p->sig == signe(v->m)) {
                Mod *m = v->m;
                int deja = 0;
                for (int k = 0; k < nm; k++)
                    if (ech[k].m == m) deja = 1;
                if (!deja) {
                    V *d = mel + nmel, *o = avv + p->d, *c = m->v;
                    float b = 1 - a, sx = v->sx - p->sx, sy = v->sy - p->sy;
                    for (int k = 0; k < m->nv; k++) {
                        d[k] = c[k];
                        d[k].x += (o[k].x - c[k].x + sx) * b;
                        d[k].y += (o[k].y - c[k].y + sy) * b;
                        d[k].z += (o[k].z - c[k].z) * b;
                    }
                    ech[nm].m = m;
                    ech[nm++].v = c;
                    m->v = d;
                    nmel += m->nv;
                    rt_mel++;
                }
            }
            v->x += dx;
            v->y += dy;
            v->bx += (int)floorf(dx + .5f);
            v->by += (int)floorf(dy + .5f);
        }
        for (int i = 0; i < n; i++)
            if (vu[i].rep) {
                int k = rep_suit(&vu[i]);
                if (k >= 0) {
                    int bx = (int)floorf(vu[k].x - sv[k].x + .5f), by = (int)floorf(vu[k].y - sv[k].y + .5f);
                    vu[i].x = vu[k].x;
                    vu[i].y = vu[k].y;
                    if (mode == 1) {
                        vu[i].bx += bx;
                        vu[i].by += by;
                    }
                }
            }
        rt_on = mode;
        rt_mel_ = nm > 0;
        fe_b = 1 - a;
        fe_re = re || nm;
        rt_a = a;
        GLuint f_ = fbo;
        int sk = (sb_n + 1) % NSUB;
        if (mode == 2) { /* straight into the texture of the view, without going through the target and its copies */
            if (!sb_b) pglGenFramebuffers(1, &sb_b);
            pglBindFramebuffer(GL_FRAMEBUFFER, sb_b);
            pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sb_t[sk], 0);
            fbo = sb_b;
        }
        on_ex = mode == 1 ? ex : 0;
        on_ey = mode == 1 ? ey : 0;
        scene_();
        rt_on = fe_re = 0;
        fe_b = 0;
        on_ex = on_ey = 0;
        for (int k = 0; k < nm; k++) ech[k].m->v = ech[k].v;
        memcpy(vu, sv, n * sizeof(Vu));
        sb_n = sk;
        if (mode == 2) {
            fbo = f_;
            pglBindFramebuffer(GL_FRAMEBUFFER, fbo);
        } else
            t_range(sb_t[sb_n]);
        rq_[rq_n].f = pFence ? pFence(0x9117, 0) : 0;
        if (pFence)
            glFlush();
        else
            glFinish();
        rq_[rq_n].j = j;
        rq_[rq_n].k = sb_n;
        rq_[rq_n++].t = t;
        faits++;
    }
    while (rq_n) rq_rend(s, K, lat, 1);
    if (faits) {
        double d = heure() - deb;
        cout += .3 * (d / faits - cout);
        rt_nb += faits;
        rt_ms += d * 1000;
    }
    *co = s->nk ? cout : cout * .9; /* a single slow view must not stop them for good */
    if (mode == 2) passe = heure() - deb;
}
static void pa_oubli(void);
static void rt_oubli(void)
{
    vb_oubli();
    fd_t = fd_f = an_at = lo_t = 0;
    sol_neuf = 1;
    pa_oubli();
    fd_w = sb_w = 0;
    memset(sb_t, 0, sizeof sb_t);
    memset(sb_f, 0, sizeof sb_f);
    sb_b = 0;
    on_pr = 0;
}
#include "pause.h"
#include "progress.h"
#include "portrait.h"
static int frais_;
static void presente(void)
{
    static DWORD tf;
    static int nf;
    static double tgpu;
    if (!hw || !front) return;
    {
        static u16 der[IMG / 61 + 1];
        if (W * H <= IMG) {
            if (!neuf)
                for (int k = 0, j = 0; k < W * H; k += 61) der[j++] = front[k]; /* scene redrawn */
            else if (nvu || mapok) {
                int e = 0, n = 0;
                for (int k = 0, j = 0; k < W * H; k += 61) {
                    n++;
                    e += front[k] == der[j++];
                }
                if (e * 10 < n * 6) {
                    if (!ui_vu) ui_eteint();
                    mapok = 0;
                    ca_ok = 0;
                    ca_id++;
                    if (pfrais)
                        retire(0);
                    else {
                        nvu = navt = 0;
                        ax = ay = ah = 0;
                    }
                }
            }
        } /* picture shown again without being redrawn (pause, zoom change): our models are kept; other screen: they are removed */
        if (uion == 2) {
            if (!cu_vu || W > 640) ui_eteint();
            cu_vu = 0;
            ca_ok = 0;
        } else if (!neuf && !ui_vu)
            ui_eteint();
        ui_vu = 0;
        frais_ = !neuf;
        pfrais = 0;
    }
    {
        u32 g = *(u32 *)0xb58490;
        if (op_natif && W == 640 && ok((void *)g, 0x60) && *(int *)(g + 0x54) != 3) *(int *)(g + 0x54) = 3;
    } /* resolution: always the mode set by res_pose */
    fenetre();
    if (!glinit()) return;
    LARGE_INTEGER q0, q1, qf;
    QueryPerformanceCounter(&q0);
    mkfbo(0, 0);
    filtres();
    double t_ici = heure();
    int tourne = 0;
    if (av_id != ca_id) {
        at_ms += .3 * ((at_som < 40 ? at_som : 40) - at_ms);
        at_som = 0;
    }
    if (ca_ok && uion == 1 && actif) tourne = rt_tourne(t_ici) ? 1 : mv_bouge(t_ici) ? 2 : 0;
    mv_prevu = tourne == 2;
    an_piece();
#if TEST
    {
        static int der = -1;
        if (an_fait && der != an_.nb) {
            der = an_.nb;
            for (int i = 0; i < nvu; i++)
                L("ordre %d/%d : piece %d on %d rep %d cle %x\n", i, an_.nb, vu[i].m->piece, vu[i].on, vu[i].rep, vu[i].cle);
        }
    }
#endif
    scene_();
    {
        int i = t_libre();
        Tr *s = &tr_[i];
        s->vx = vx;
        s->vy = vy;
        s->W = W;
        s->H = H;
        s->x = ca_x;
        s->y = ca_y;
        s->z = ca_z;
        s->g = ca_g;
        s->id = ca_id;
        s->bd = ci && W > 640 ? ci_by * vh / H : 0;
        int pa = pa_vu && pa_hd(); /* pause menu */
        s->ui = (uion && actif) || pa || pr_;
        s->cam = ca_ok && s->ui && uion == 1 && !pr_;
        s->nk = 0;
        s->onde = tourne == 1 || (tourne && on_la());
        s->rot = tourne;
        s->cur = s->ui && !pr_ && (ui_b[5][2] > ui_b[5][0] || ui_b[8][2] > ui_b[8][0]);
        s->bx = ui_B[5][0];
        s->by = ui_B[5][1];
        s->lu = s->ui && uion == 1 && W > 640 && !pa && !pr_ ? lu_on : 0;
        s->le = cu_s * vw / W;
        s->ln = s->cam && !pa ? lo_n : 0;
        {
            int g = mapok && fabsf(mzo - ca_z) < .01f;
            s->gr[0] = g ? -(msx + mox) * mzo : ca_x;
            s->gr[1] = g ? -(msy + moy) * mzo : ca_y;
            s->gr[2] = ca_z;
        }
        lo_publie(s);
        t_range(s->t[0]);
        if (s->ui) {
            glDisable(GL_STENCIL_TEST);
            t_vide();
            if (uion && actif && !pr_) calques(base_, 0);
            if (pr_)
                pr_dessine();
            else if (pa)
                pa_dessine();
            t_range(s->t[1]);
            if (s->cur) {
                t_vide();
                calques(base_, 1);
                t_range(s->t[2]);
            }
        }
        if (TEST && GetFileAttributesA("PHOTO") != ~0u) {
            DeleteFileA("PHOTO");
            FILE *f = fopen("photo_jeu.bin", "wb");
            fwrite(front, 2, W * H, f);
            fclose(f);
            L("photo : %d persos, %dx%d, zoom %g\n", nvu, W, H, nvu ? vu[0].s : 0.);
            t_photo = 1;
        }
        pl_publie(s);
        an_publie(s);
        if (pr_) s->np[0] = s->np[1] = s->an = 0;
        glFinish();
        {
            Tr *v = t_cur >= 0 ? &tr_[t_cur] : 0;
            if (v && v->id == s->id && v->w == s->w && v->h == s->h) {
                s->nk = v->nk;
                s->K = v->K;
                s->rot = v->rot;
                memcpy(s->kj, v->kj, sizeof s->kj);
                memcpy(s->kt, v->kt, sizeof s->kt);
                memcpy(s->kf, v->kf, sizeof s->kf);
            }
        }
        t_publie(i);
        if (!t_fil) t_compose(1);
        if (tourne && t_prec >= 0) rt_vues(i, t_t0, tourne);
        if (av_id != ca_id) rt_garde(t_ici);
    }
    QueryPerformanceCounter(&q1);
    QueryPerformanceFrequency(&qf);
    tgpu += (q1.QuadPart - q0.QuadPart) * 1000. / qf.QuadPart;
    if (!t_fil) SwapBuffers(dc);
    GLenum e = glGetError();
    static int ne;
    if (e && ne++ < 10) L("GL error %x\n", e);
    nf++;
    DWORD t = GetTickCount();
    if (t - tf > 5000) {
        LONG na = InterlockedExchange(&t_nb, 0);
        if (tf)
            L("%.1f frames/s, display %.0f/s, render %.2f ms/frame, characters %.1f/frame, left to the game %.1f, models %d, textures %d, "
              "interface %.2f ms, in-between views %d at %.2f ms, idle %.1f ms\n",
              nf * 1000. / (t - tf), na * 1000. / (t - tf), tgpu / nf, (double)st_perso / nf, (double)st_jeu / nf, nmod, ntx,
              ui_ms * 1000. / qf.QuadPart / nf, rt_nb, rt_nb ? rt_ms / rt_nb : 0., at_ms);
        rt_nb = 0;
        rt_ms = 0;
        ui_ms = 0;
        tf = t;
        nf = 0;
        tgpu = 0;
        st_perso = st_jeu = st_mesh = 0;
    }
    static int k;
    int d = (GetAsyncKeyState(VK_SCROLL) & 0x8000) != 0;
    static int bas;
    if (d && !k) bas = !bas;
    k = d;
    if (bas && frais_) {
        bas = 0;
        actif = !actif;
        L("4K %s\n", actif ? "active" : "coupee");
    }
}
/* ================= DirectDraw: the screen is handled here ================= */
typedef IDirectDrawSurface7 S7;
typedef HRESULT(WINAPI *PCS)(void *, DDSURFACEDESC2 *, void **, IUnknown *);
typedef HRESULT(WINAPI *PQI)(void *, REFIID, void **);
typedef HRESULT(WINAPI *PCL)(void *, HWND, DWORD);
typedef HRESULT(WINAPI *PGM)(void *, DDSURFACEDESC2 *);
typedef HRESULT(WINAPI *PBLT)(void *, RECT *, void *, RECT *, DWORD, DDBLTFX *);
typedef HRESULT(WINAPI *PBF)(void *, DWORD, DWORD, void *, RECT *, DWORD);
typedef HRESULT(WINAPI *PPF)(void *, DDPIXELFORMAT *);
typedef HRESULT(WINAPI *PSD)(void *, DDSURFACEDESC2 *);
static struct {
    void **vt;
    PCS cs;
    PQI qi;
    PCL cl;
    PGM gm;
} dv[8];
static struct {
    void **vt;
    PBLT b;
    PBF bf;
    PPF pf;
    PSD sd;
} sv[8];
static int ndv, nsv;
static void *prim;
static int fd(void *s)
{
    void **v = *(void ***)s;
    for (int i = 0; i < ndv; i++)
        if (dv[i].vt == v) return i;
    return 0;
}
static int fs(void *s)
{
    void **v = *(void ***)s;
    for (int i = 0; i < nsv; i++)
        if (sv[i].vt == v) return i;
    return 0;
}
static void pf565(DDPIXELFORMAT *p)
{
    memset(p, 0, sizeof *p);
    p->dwSize = sizeof *p;
    p->dwFlags = DDPF_RGB;
    p->dwRGBBitCount = 16;
    p->dwRBitMask = 0xf800;
    p->dwGBitMask = 0x7e0;
    p->dwBBitMask = 0x1f;
}
static void tampon(void)
{
    if (front && fw == W && fh == H) return;
    free(front);
    front = calloc(W * H, 2);
    fw = W;
    fh = H;
}
static void copie(void *src, RECT *q, int dx, int dy, int dw, int dh)
{
    tampon();
    DDSURFACEDESC2 d;
    memset(&d, 0, sizeof d);
    d.dwSize = sizeof(DDSURFACEDESC);
    S7 *s = src;
    HRESULT r = s->lpVtbl->Lock(s, 0, &d, DDLOCK_WAIT | DDLOCK_READONLY, 0);
    if (r) {
        memset(&d, 0, sizeof d);
        d.dwSize = sizeof d;
        r = s->lpVtbl->Lock(s, 0, &d, DDLOCK_WAIT | DDLOCK_READONLY, 0);
    }
    if (r) return;
    int sx = q ? q->left : 0, sy = q ? q->top : 0, sw = q ? q->right - q->left : (int)d.dwWidth,
        sh = q ? q->bottom - q->top : (int)d.dwHeight;
    if (dw <= 0) {
        dw = sw;
        dh = sh;
    }
    if (sw >= W && sh >= H) lastsrc = d.lpSurface;
    if (dw == sw && dh == sh && !dx && !dy && dw == W && dh == H) {
        pcopie(front, W * 2, (u8 *)d.lpSurface + sy * d.lPitch + sx * 2, d.lPitch, W * 2, H);
        dh = 0;
    }
    for (int y = 0; y < dh; y++) {
        int Y = dy + y;
        if (Y < 0 || Y >= H) continue;
        u16 *p = (u16 *)((u8 *)d.lpSurface + (sy + (dh == sh ? y : y * sh / dh)) * d.lPitch) + sx;
        if (dw == sw) {
            int a = dx < 0 ? -dx : 0, b = dw;
            if (dx + b > W) b = W - dx;
            if (b > a) memcpy(front + Y * W + dx + a, p + a, (b - a) * 2);
        } else
            for (int x = 0; x < dw; x++)
                if (dx + x >= 0 && dx + x < W) front[Y * W + dx + x] = p[x * sw / dw];
    }
    s->lpVtbl->Unlock(s, 0);
}
/* screen read (background kept under the cursor): the screen is our picture, not the real surface */
static HRESULT lecture(void *s, int dx, int dy, RECT *q)
{
    if (!front) return 0;
    int sx = q ? q->left : 0, sy = q ? q->top : 0, w = (q ? q->right : W) - sx, h = (q ? q->bottom : H) - sy;
    DDSURFACEDESC2 d;
    memset(&d, 0, sizeof d);
    d.dwSize = sizeof(DDSURFACEDESC);
    S7 *o = s;
    HRESULT r = o->lpVtbl->Lock(o, 0, &d, DDLOCK_WAIT, 0);
    if (r) {
        memset(&d, 0, sizeof d);
        d.dwSize = sizeof d;
        r = o->lpVtbl->Lock(o, 0, &d, DDLOCK_WAIT, 0);
    }
    if (r) return r;
    for (int y = 0; y < h; y++) {
        int Y = sy + y, Z = dy + y;
        if (Y < 0 || Y >= H || Z < 0 || Z >= (int)d.dwHeight) continue;
        int a = 0, b = w;
        if (sx + a < 0) a = -sx;
        if (dx + a < 0) a = -dx;
        if (sx + b > W) b = W - sx;
        if (dx + b > (int)d.dwWidth) b = d.dwWidth - dx;
        if (b > a) memcpy((u8 *)d.lpSurface + Z * d.lPitch + (dx + a) * 2, front + Y * W + sx + a, (b - a) * 2);
    }
    o->lpVtbl->Unlock(o, 0);
    return 0;
}
static HRESULT WINAPI hBlt(void *s, RECT *r, void *src, RECT *q, DWORD f, DDBLTFX *fx)
{
    if (src && src == prim && s != prim) return lecture(s, r ? r->left : 0, r ? r->top : 0, q);
    if (s != prim) return sv[fs(s)].b(s, r, src, q, f, fx);
    tid = GetCurrentThreadId();
    static int n;
    if (n++ < 6)
        L("Blt screen src %p r %ld,%ld,%ld,%ld f %lx\n", src, r ? r->left : -1, r ? r->top : -1, r ? r->right : -1, r ? r->bottom : -1, f);
    if (src)
        copie(src, q, r ? r->left : 0, r ? r->top : 0, r ? r->right - r->left : W, r ? r->bottom - r->top : H);
    else {
        tampon();
        if (f & DDBLT_COLORFILL)
            for (int i = 0; i < W * H; i++) front[i] = (u16)fx->dwFillColor;
    }
    presente();
    neuf = 1;
    return 0;
}
static HRESULT WINAPI hBF(void *s, DWORD x, DWORD y, void *src, RECT *q, DWORD f)
{
    if (src && src == prim && s != prim) return lecture(s, x, y, q);
    if (s != prim) return sv[fs(s)].bf(s, x, y, src, q, f);
    tid = GetCurrentThreadId();
    copie(src, q, x, y, 0, 0);
    presente();
    neuf = 1;
    return 0;
}
static HRESULT WINAPI hPF(void *s, DDPIXELFORMAT *p)
{
    if (s != prim) return sv[fs(s)].pf(s, p);
    pf565(p);
    return 0;
}
static HRESULT WINAPI hSD(void *s, DDSURFACEDESC2 *d)
{
    HRESULT r = sv[fs(s)].sd(s, d);
    if (s == prim && !r) {
        d->dwWidth = W;
        d->dwHeight = H;
        d->lPitch = W * 2;
        pf565(&d->ddpfPixelFormat);
    }
    return r;
}
static void hooksurf(void *s)
{
    void **v = *(void ***)s;
    for (int i = 0; i < nsv; i++)
        if (sv[i].vt == v) return;
    if (nsv == 8) return;
    int i = nsv++;
    sv[i].vt = v;
    sv[i].b = v[5];
    sv[i].bf = v[7];
    sv[i].pf = v[21];
    sv[i].sd = v[22];
    vp(v + 5, hBlt);
    vp(v + 7, hBF);
    vp(v + 21, hPF);
    vp(v + 22, hSD);
}
static HRESULT WINAPI hCS(void *d, DDSURFACEDESC2 *de, void **o, IUnknown *u)
{
    DDSURFACEDESC2 c;
    memset(&c, 0, sizeof c);
    memcpy(&c, de, de->dwSize <= sizeof c ? de->dwSize : sizeof c);
    DWORD cap = (de->dwFlags & DDSD_CAPS) ? de->ddsCaps.dwCaps : 0;
    if (!(cap & DDSCAPS_PRIMARYSURFACE) && !(c.dwFlags & DDSD_PIXELFORMAT)) {
        c.dwFlags |= DDSD_PIXELFORMAT;
        pf565(&c.ddpfPixelFormat);
    }
    HRESULT r = dv[fd(d)].cs(d, &c, o, u);
    if (!r) {
        hooksurf(*o);
        if (cap & DDSCAPS_PRIMARYSURFACE) prim = *o;
    }
    L("surface %p caps %lx flags %lx %lux%lu r=%lx\n", r ? 0 : *o, cap, de->dwFlags, de->dwWidth, de->dwHeight, r);
    return r;
}
static HRESULT WINAPI hCL(void *d, HWND h, DWORD f)
{
    lastsrc = 0;
    ui_t = 0;
    L("cooperative %p %lx\n", h, f);
    if (h) hw = h;
    return dv[fd(d)].cl(d, h, DDSCL_NORMAL);
}
static HRESULT mode(int w, int h, int b)
{
    L("mode %dx%dx%d\n", w, h, b);
    if (ui_sc) ui_eteint();
    ui_t = 0;
    W = w;
    H = h;
    neuf = 1;
    nouvelle();
    lastsrc = 0;
    tampon();
    if (hw) fenetre();
    return 0;
}
static HRESULT WINAPI hDM1(void *d, DWORD w, DWORD h, DWORD b) { return mode(w, h, b); }
static HRESULT WINAPI hDM2(void *d, DWORD w, DWORD h, DWORD b, DWORD r, DWORD f) { return mode(w, h, b); }
static HRESULT WINAPI hRM(void *d) { return 0; }
static HRESULT WINAPI hGM(void *d, DDSURFACEDESC2 *e)
{
    HRESULT r = dv[fd(d)].gm(d, e);
    if (!r) {
        e->dwWidth = W;
        e->dwHeight = H;
        e->lPitch = W * 2;
        pf565(&e->ddpfPixelFormat);
    }
    return r;
}
static void hookdd(void *d, int ver);
static HRESULT WINAPI hQI(void *d, REFIID g, void **o)
{
    HRESULT r = dv[fd(d)].qi(d, g, o);
    if (!r) {
        if (IsEqualGUID(g, &IID_IDirectDraw2) || IsEqualGUID(g, &IID_IDirectDraw4) || IsEqualGUID(g, &IID_IDirectDraw7)) hookdd(*o, 2);
    }
    return r;
}
static void hookdd(void *d, int ver)
{
    void **v = *(void ***)d;
    for (int i = 0; i < ndv; i++)
        if (dv[i].vt == v) return;
    if (ndv == 8) return;
    int i = ndv++;
    dv[i].vt = v;
    dv[i].cs = v[6];
    dv[i].qi = v[0];
    dv[i].cl = v[20];
    dv[i].gm = v[12];
    vp(v, hQI);
    vp(v + 6, hCS);
    vp(v + 20, hCL);
    vp(v + 12, hGM);
    vp(v + 19, hRM);
    vp(v + 21, ver == 1 ? (void *)hDM1 : (void *)hDM2);
    L("interface DirectDraw v%d\n", ver);
}
typedef HRESULT(WINAPI *PDDC)(GUID *, void **, IUnknown *);
static PDDC rDDC;
static HRESULT WINAPI hDDC(GUID *g, void **o, IUnknown *u)
{
    HRESULT r = rDDC(g, o, u);
    if (!r) hookdd(*o, 1);
    return r;
}
/* ================= mouse: game coordinates <-> screen ================= */
static BOOL WINAPI mGet(POINT *p)
{
    BOOL r = GetCursorPos(p);
    if (hw && aw) {
        int x, y;
        souris((p->x - vx + .5f) * W / aw, (p->y - vy + .5f) * H / ah, &x, &y);
        p->x = x;
        p->y = y;
    }
    return r;
}
static BOOL WINAPI mSet(int x, int y)
{
    if (hw && aw && pa_hd()) {
        float x0, f;
        pa_cadre(&x0, &f);
        x = vx + (int)((x0 + (x + .5f) * f) * aw / W);
        y = vy + (int)((y + .5f) * f * ah / H);
    } else if (hw && aw) {
        x = vx + (x * aw + aw / 2) / W;
        y = vy + (y * ah + ah / 2) / H;
    }
    return SetCursorPos(x, y);
}
static BOOL WINAPI mS2C(HWND h, POINT *p) { return h == hw ? 1 : ScreenToClient(h, p); }
static BOOL WINAPI mC2S(HWND h, POINT *p) { return h == hw ? 1 : ClientToScreen(h, p); }
static BOOL WINAPI mCR(HWND h, RECT *r)
{
    if (h && h == hw) {
        SetRect(r, 0, 0, W, H);
        return 1;
    }
    return GetClientRect(h, r);
}
static BOOL WINAPI mWR(HWND h, RECT *r)
{
    if (h && h == hw) {
        SetRect(r, 0, 0, W, H);
        return 1;
    }
    return GetWindowRect(h, r);
}
static HWND WINAPI mWFP(POINT p)
{
    if (hw && aw) {
        p.x = vx + (p.x * aw + aw / 2) / W;
        p.y = vy + (p.y * ah + ah / 2) / H;
    }
    return WindowFromPoint(p);
}
static BOOL WINAPI mSWP(HWND h, HWND a, int x, int y, int w, int g, UINT f)
{
    if (h && h == hw) return 1;
    return SetWindowPos(h, a, x, y, w, g, f);
}
/* zoomed map: the game only plans for 24 columns and 24 rows of 64 pixel pieces; drawn in smaller blocks.
 * (target,step,x,y,width,height,flag) */
u32 tr_zo1, tr_zo2;
static u32 paves(u32 f, u32 self, u32 *a)
{
    float pas = *(float *)(self + 0x30), ech = *(float *)(self + 0x20);
    int w = a[4], h = a[5];
    if (!(pas > 0 && pas < 64) || !(ech > 0)) return appel(f, self, a, 7);
    int m = (int)(1344 / pas) & ~7;
    if (m < 64) m = 64;
    if (w <= m && h <= m) return appel(f, self, a, 7);
    u32 r = 1;
    for (int y = 0; y < h; y += m)
        for (int x = 0; x < w; x += m) {
            u32 b[7];
            memcpy(b, a, 28);
            b[0] = a[0] + (y * a[1] + x) * 2;
            ((float *)b)[2] = ((float *)a)[2] + x * pas / ech;
            ((float *)b)[3] = ((float *)a)[3] + y * pas / ech;
            b[4] = w - x < m ? w - x : m;
            b[5] = h - y < m ? h - y : m;
            r &= appel(f, self, b, 7);
        }
    return r;
}
u32 __cdecl c_zo1(u32 *a, u32 ecx) { return paves(tr_zo1, ecx, a + 1); }
u32 __cdecl c_zo2(u32 *a, u32 ecx) { return paves(tr_zo2, ecx, a + 1); }
#define HZO(n)                                                                                                                             \
    __asm__(".globl _h_zo" #n "\n_h_zo" #n                                                                                                 \
            ":\n pushl %ebx\n pushl %esi\n pushl %edi\n pushl %ebp\n leal 16(%esp),%eax\n pushl %ecx\n pushl %eax\n call _c_zo" #n         \
            "\n addl $8,%esp\n popl %ebp\n popl %edi\n popl %esi\n popl %ebx\n ret $0x1c\n");                                              \
    extern void h_zo##n(void);
HZO(1)
HZO(2)
/* ================= Graphics options page ================= */
static void zo_haut(int, int);
static void res_pose(void)
{
    DWORD o;
    zo_haut(res_l[op_res], res_h[op_res]);
    u32 l[3] = {0x4ecff7, 0x4ed09a, 0x4ecf5e}, h[2] = {0x4ed037, 0x4ed0e3};
    for (int i = 0; i < 3; i++) {
        VirtualProtect((void *)l[i], 4, 0x40, &o);
        *(u32 *)l[i] = res_l[op_res];
    }
    for (int i = 0; i < 2; i++) {
        VirtualProtect((void *)h[i], 4, 0x40, &o);
        *(u32 *)h[i] = res_h[op_res];
    }
}
/* optional changes to the base game, applied in memory: 1 yes, 0 no, not in the file: the exe is left as it is */
#include "patches.h"
#define NCO 4
static const char *const co_nom[NCO] = {"show_health_bars", "death_as_normal", "medkit_in_water", "trade_crash_fix"};
static const CoZ *const co_z[NCO] = {co_z0, co_z1, co_z2, co_z3};
static int co_v[NCO] = {-1, -1, -1, -1};
static int co_etat(int k)
{
    int o = 1, c = 1;
    for (const CoZ *z = co_z[k]; z->n; z++) {
        if (memcmp((void *)z->a, z->o, z->n)) o = 0;
        if (memcmp((void *)z->a, z->c, z->n)) c = 0;
    }
    return c ? 1 : o ? 0 : -1;
}
/* settings: DLL name + .ini, next to the game */
static const char *op_ini(void)
{
    static char n[80];
    if (!n[0]) {
        extern IMAGE_DOS_HEADER __ImageBase;
        char p[MAX_PATH] = "";
        GetModuleFileNameA((HMODULE)&__ImageBase, p, sizeof p - 1);
        char *b = p;
        for (char *c = p; *c; c++)
            if (*c == '\\' || *c == '/') b = c + 1;
        char *e = strrchr(b, '.');
        if (e) *e = 0;
        snprintf(n, sizeof n, "%.70s.ini", *b ? b : "comm2enhanced");
    }
    return n;
}
static void op_ecrit(void);
static void co_pose(void)
{
    int neuf = 0;
    for (int k = 0; k < NCO; k++) {
        int e = co_etat(k), v = co_v[k];
        if (e < 0) {
            L("%s: unexpected code, left as is\n", co_nom[k]);
            continue;
        }
        if (v < 0) {
            co_v[k] = e;
            neuf = 1;
        } else if (v != e)
            for (const CoZ *z = co_z[k]; z->n; z++) {
                DWORD o;
                if (!VirtualProtect((void *)z->a, z->n, PAGE_EXECUTE_READWRITE, &o)) continue;
                memcpy((void *)z->a, v ? z->c : z->o, z->n);
                VirtualProtect((void *)z->a, z->n, o, &o);
            }
        L("%s: exe %d, wanted %d, now %d\n", co_nom[k], e, v, co_etat(k));
    }
    FlushInstructionCache(GetCurrentProcess(), 0, 0);
    if (neuf || GetFileAttributesA(op_ini()) == ~0u) op_ecrit();
}
/* first start: largest resolution the screen can show, interface as large as in 1280x720, sharp bilinear */
static void op_defaut(void)
{
    int w = GetSystemMetrics(SM_CXSCREEN), h = GetSystemMetrics(SM_CYSCREEN);
    op_res = 3;
    for (int i = 3; i < 7; i++)
        if (res_l[i] <= w && res_h[i] <= h) op_res = i;
    op_ui = op_cu = res_h[op_res] * 100 / 720;
}
static void op_lit(void)
{
    op_defaut();
    FILE *f = fopen(op_ini(), "r");
    if (!f) return;
    char n[32], li[256], *e;
    int v;
    static const struct {
        const char *n;
        int *v, max;
    } r[8] = {{"filter_textures", &op_ft, 3}, {"filter_3d", &op_f3, 3},     {"filter_2d", &op_f2, 3},
              {"smooth_movement", &mv_on, 1}, {"hd_pause_menu", &pa_op, 1}, {"fine_waves", &on_fin, 1}, /* its name in version 2.0 */
              {"fine_effects", &on_fin, 1},   {"zoom_to_cursor", &zo_cur, 1}};
    while (fgets(li, sizeof li, f)) {
        if (sscanf(li, " %31[^ =\t\r\n]%*[ =\t]%d", n, &v) != 2 || n[0] == ';' || n[0] == '#' || n[0] == '[') continue;
        for (int k = 0; k < NCO; k++)
            if (!strcmp(n, co_nom[k])) co_v[k] = v != 0;
        for (int k = 0; k < 8; k++)
            if (!strcmp(n, r[k].n) && v >= 0 && v <= r[k].max) *r[k].v = v;
        if (!strcmp(n, "resolution") && (e = strpbrk(li, "xX")))
            for (int i = 0; i < 7; i++)
                if (res_l[i] == v && res_h[i] == atoi(e + 1)) op_res = i;
        if (!strcmp(n, "render_3d")) { /* 0 to 4: levels of versions 1.0 and 1.1 */
            static const int a[5] = {100, 125, 150, 200, UI_MAX};
            if (v >= 0 && v < 5) op_rendu = a[v];
            if (v >= 100) op_rendu = v < UI_MAX ? v : UI_MAX;
        }
        if (!strcmp(n, "interface_scale") && v >= 100) op_ui = v < UI_MAX ? v : UI_MAX;
        if (!strcmp(n, "cursor_scale") && v >= 100) op_cu = v < UI_MAX ? v : UI_MAX;
    }
    fclose(f);
}
static void op_ecrit(void)
{
    char t[90];
    snprintf(t, sizeof t, "%s.new", op_ini());
    FILE *f = fopen(t, "w");
    if (!f) return;
    fprintf(f,
            "; Graphics: also set in game, Options > Graphics options\n; resolution: 640x480 800x600 1024x768 1280x720 1920x1080 2560x1440 "
            "3840x2160\nresolution=%dx%d\n",
            res_l[op_res], res_h[op_res]);
    fprintf(
        f,
        "; percent: 100 = original, 9900 = max\nrender_3d=%d\ninterface_scale=%d\ncursor_scale=%d\n; "
        "0 = off, 1 = linear, 2 = sharp bilinear, 3 = FSR\nfilter_textures=%d\nfilter_3d=%d\nfilter_2d=%d\n"
        "; Characters and vehicles move at the screen's refresh rate: 1 = on, 0 = off\nsmooth_movement=%d\n"
        "; Pause menu over the mission at the game resolution: 1 = on, 0 = off (640x480), applied at next start\nhd_pause_menu=%d\n"
        "; Noise and explosion waves, sniper scopes, binoculars: 0 = pixels of the original game, 1 = as fine as render_3d, applied at next "
        "start\nfine_effects=%d\n"
        "; Mouse wheel zoom: 0 = towards the middle of the screen, 1 = towards the cursor, applied at next start\nzoom_to_cursor=%d\n",
        op_rendu, op_ui, op_cu, op_ft, op_f3, op_f2, mv_on, pa_op, on_fin, zo_cur);
    fprintf(f, "\n; Optional changes to the base game: 1 = on, 0 = off, applied at next start.\n; Multiplayer: all players should use the "
               "same values.\n");
    for (int k = 0; k < NCO; k++)
        if (co_v[k] >= 0) fprintf(f, "%s=%d\n", co_nom[k], co_v[k]);
    int bon = !ferror(f);
    if (fclose(f)) bon = 0;
    if (!bon || !MoveFileExA(t, op_ini(), MOVEFILE_REPLACE_EXISTING)) DeleteFileA(t);
}
/* The page reuses the game's old video page (table 0xae845c), still in the exe but hidden, and its "video" button of the options menu.
 * Pictures: comm2enhanced.grl, made from the player's own menu pictures and fonts (page_options.h). Sliders, values, clicks, Esc: the
 * game's code. */
#define TC __attribute__((thiscall))
/* highest value of slider i in the chosen resolution */
static float op_m(int i) { return i == 1 ? zo_de(res_l[op_res], res_h[op_res]) : ui_max(res_l[op_res], res_h[op_res]); }
static const char *op_nom[7][NUI] = {{"640X480", "800X600", "1024X768", "1280X720", "1920X1080", "2560X1440", "3840X2160"},
                                     {0},
                                     {0},
                                     {0},
                                     {"NON", "LINEAIRE", "SHARP BILINEAR", "FSR"},
                                     {"NON", "LINEAIRE", "SHARP BILINEAR", "FSR"},
                                     {"NON", "LINEAIRE", "SHARP BILINEAR", "FSR"}};
static char op_tx[4][NUI][12], op_vir = ',';
static int op_nb[7] = {7, NUI, NUI, NUI, 4, 4, 4};
static int *const op_v[7] = {&op_res, &op_rendu, &op_ui, &op_cu, &op_ft, &op_f3, &op_f2};
static int op_cent(int i) { return i > 0 && i < 4; } /* in percent: 1 3D rendering, 2 interface, 3 cursor */
static int op_q(int i) { return i == 1 ? 4 : 2; }
static int op_val(int i) { return op_cent(i) ? ui_ind(op_m(i), *op_v[i], op_q(i)) : *op_v[i]; }
/* steps of these sliders in the chosen resolution, and their names */
static void ui_noms(void)
{
    for (int l = 1; l < 4; l++) {
        float m = op_m(l);
        int n = op_nb[l] = ui_nb(m);
        for (int i = 0; i < n; i++) {
            int c = (int)(ui_cran(m, i, op_q(l)) * 100 + .5f);
            char *t = op_tx[l][i];
            if (i == n - 1)
                strcpy(t, "MAX");
            else if (!i && l == 1)
                strcpy(t, "ORIGINAL");
            else {
                int k = sprintf(t, "X%d", c / 100);
                if (c % 100) k += sprintf(t + k, "%c%02d", op_vir, c % 100);
                if (c % 100 && c % 10 == 0) t[k - 1] = 0;
            }
            op_nom[l][i] = t;
        }
    }
}
static void ui_plage(int i, u32 w)
{
    u32 *t = *(u32 **)(w + 0xdc);
    for (int j = 0; j < op_nb[i]; j++) t[j] = (u32)op_nom[i][j];
    *(u32 *)(w + 0xe0) = op_nb[i];
    u32 h[3] = {0, op_nb[i] - 1, op_val(i)};
    appel(0x8dfb90, w, h, 3);
}
static u32 *op_cur(u32 page) { return *(u32 **)(page + 0xcc); } /* our sliders, stored in an unused field of the page */
static u32 op_alloc(u32 n) { return ((u32(__cdecl *)(u32))0x4113f0)(n); }
/* creation: base page then seven game sliders (margins and button size of "computer performance") */
static u32 TC op_init(u32 *p, u32 a, u32 b, u32 c, u32 d)
{
    ((void(TC *)(u32 *))(*(u32 **)p)[1])(p);
    p[0x32] = p[0x33] = p[0x34] = 0;
    u32 x[4] = {a, b, c, d};
    if (appel(0x47a8f0, (u32)p, x, 4)) {
        appel(0x47a970, (u32)p, x, 0);
        return !*(u8 *)(p + 10);
    }
    u32 *cu = calloc(7, 4);
    if (!cu) return 0;
    p[0x33] = (u32)cu;
    ui_noms();
    for (int i = 0; i < 7; i++) {
        u32 w = op_alloc(0xec);
        if (!w) return 0;
        w = appel(0x8df230, w, x, 0);
        u32 g[6] = {262, 30, 18, 18, 27, (u32)-9};
        appel(0x8df410, w, g, 6);
        u32 h[3] = {0, op_nb[i] - 1, op_val(i)};
        appel(0x8dfb90, w, h, 3);
        u32 *t = (u32 *)op_alloc(4 * NUI);
        for (int j = 0; j < op_nb[i]; j++) t[j] = (u32)op_nom[i][j];
        *(u32 *)(w + 0xdc) = (u32)t;
        *(u32 *)(w + 0xe0) = op_nb[i];
        *(u32 *)(w + 0xe4) = 0xffff;
        *(u32 *)(w + 0xe8) = *(u32 *)0xb5a674;
        *(u8 *)(w + 0xc1) = 1;
        cu[i] = w;
        ((void(TC *)(u32 *, u32))(*(u32 **)p)[0x13])(p, w);
    }
    p[0x32] = cu[0];
    return !*(u8 *)(p + 10);
}
static void TC op_place(u32 *p, u32 r)
{
    cs(0x8d7bc0, (u32)p, r);
    u32 *c = op_cur((u32)p);
    if (c)
        for (int i = 0; i < 7; i++)
            if (c[i]) {
                u32 x[2] = {p[0x2c] + 350, p[0x2d] + 130 + 43 * i - 15};
                appel(0x8dfa60, c[i], x, 2);
            }
}
static void TC op_charge(u32 *p)
{
    static const struct {
        u32 ch, im;
    } m[3] = {{0x4638f0, 0x463a60}, {0x4648a0, 0x464920}, {0x45c970, 0x45c9f0}};
    u32 k = p[0x25], g = p[0x24];
    u32 r[4] = {0, 0, 0, 0}, t[2];
    cs(0x40ee50, *(u32 *)0xb58654, (u32)t);
    r[2] = t[0];
    r[3] = t[1];
    ((void(TC *)(u32 *, u32 *))(*(u32 **)p)[0x11])(p, r);
    u32 b = 0;
    if (g && k < 3) {
        u32 x[2] = {0xb0bec0, 0xb0bedc};
        appel(m[k].ch, g, x, 2);
        b = cs(m[k].im, g, 0xb0beb4);
    }
    u32 *c = op_cur((u32)p);
    if (c)
        for (int i = 0; i < 7; i++)
            if (c[i]) {
                *(u32 *)(c[i] + 0xd8) = b;
                cs(0x8dfe70, c[i], op_val(i));
            }
    cs(0x8d8460, (u32)p, 0);
}
static void TC op_avis(u32 *p, u32 w, u32 e, u32 z)
{
    u32 *c = op_cur((u32)p);
    if (!c || e != 5) return;
    for (int i = 0; i < 7; i++)
        if (w == c[i]) {
            int v = *(int *)(w + 0xbc);
            if (v < 0 || v >= op_nb[i] || v == op_val(i)) return;
            if (!*(u8 *)(w + 0xc0)) { /* arrow or rail: the game moves by a fifth of the range, we want one step */
                int d = op_val(i);
                v = v > d ? d + 1 : d - 1;
                cs(0x8dfe70, w, v);
            }
            *op_v[i] = !op_cent(i) ? v : v == op_nb[i] - 1 ? UI_MAX : (int)(ui_cran(op_m(i), v, op_q(i)) * 100 + .5f);
            if (i == 0) {
                res_pose();
                ui_noms();
                for (int k = 1; k < 4; k++) ui_plage(k, c[k]);
            }
            op_ecrit();
            L("option %d : %d %d %d %d %d %d %d\n", i, op_res, op_rendu, op_ui, op_cu, op_ft, op_f3, op_f2);
        }
}
/* options menu: the old resolution selector is replaced by the "video" button */
static void TC om_place(u32 *p, u32 r)
{
    cs(0x476660, (u32)p, r);
    if (p[0x36]) {
        u32 x[2] = {p[0x2c] + 0x76, p[0x2d] + (p[0x25] == 0 ? 0x82 : 0x7a)};
        appel(0x8e0140, p[0x36], x, 2);
    }
}
static void TC om_clic(u32 *p, u32 a, int *m)
{
    u32 x[2] = {a, (u32)m};
    appel(m[0] == 0x204 ? 0x4762b0 : 0x8d78b0, (u32)p, x, 2);
}
#define PO_LOG(...) L(__VA_ARGS__)
#include "page_options.h"
/* slider values in the game language; decimal comma, except in English */
static void op_langue(int l)
{
    for (int i = 4; i < 7; i++) {
        op_nom[i][0] = po_non[l];
        op_nom[i][1] = po_lin[l];
    }
    if (!l) op_vir = '.';
}
static void op_pose_page(void)
{
    int lg_ = po_langue();
    DWORD t0 = GetTickCount();
    op_langue(lg_);
    if (!po_genere("comm2enhanced.grl", lg_)) {
        L("comm2enhanced.grl could not be made: options page of the game unchanged\n");
        return;
    }
    L("options page: language %d, %lu ms\n", lg_, GetTickCount() - t0);
    DWORD o;
    static const char f[] = "comm2enhanced.grl";
    VirtualProtect((void *)0xb0bf00, 0x200, 0x40, &o);
    VirtualProtect((void *)0xb0bec0, 0x40, 0x40, &o);
    memcpy((void *)0xb0bec0, f, sizeof f);
    memcpy((void *)0xb0bfc4, f, sizeof f);
    u32 *v = (u32 *)0xae845c, *m = (u32 *)0xae84f0;
    vp(v + 36, op_init);
    vp(v + 17, op_place);
    vp(v + 34, op_charge);
    vp(v + 22, op_avis);
    vp(m + 17, om_place);
    vp(m + 8, om_clic);
    vp(m + 2, (void *)0x4751b0);
    op_natif = 1;
    VirtualProtect((void *)0x475320, 1, 0x40, &o);
    *(u8 *)0x475320 = 0xeb; /* this page no longer changes the game's video mode on exit */
}
/* crash report: comm2enhanced_crash.txt (address, registers, stack), to find the cause afterwards */
#include "audio.h"
static LONG CALLBACK veh(EXCEPTION_POINTERS *e)
{
    if (au_faute(e)) return EXCEPTION_CONTINUE_EXECUTION;
    static int n;
    DWORD k = e->ExceptionRecord->ExceptionCode;
    if ((k >> 28) != 0xc || n >= 12) return 0;
    n++;
    CONTEXT *c = e->ContextRecord;
    FILE *f = fopen("comm2enhanced_crash.txt", n == 1 ? "w" : "a");
    if (!f) return 0;
    MEMORY_BASIC_INFORMATION mi = {0};
    char mn[260] = "?";
    VirtualQuery((void *)c->Eip, &mi, sizeof mi);
    if (mi.AllocationBase) GetModuleFileNameA(mi.AllocationBase, mn, 260);
    extern IMAGE_DOS_HEADER __ImageBase;
    fprintf(f,
            "CRASH %lx thread %lx/%lx eip %lx (%s + %lx) access %lx %lx\neax %lx ebx %lx ecx %lx edx %lx esi %lx edi %lx ebp %lx esp %lx "
            "dll %x picture %dx%d nvu %d nmod %d prof %d np %d zoom %g\n",
            k, GetCurrentThreadId(), tid, c->Eip, mn, c->Eip - (DWORD)mi.AllocationBase, e->ExceptionRecord->ExceptionInformation[0],
            e->ExceptionRecord->ExceptionInformation[1], c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp, (u32)&__ImageBase,
            W, H, nvu, nmod, prof, np_, mzo);
    if (ok((void *)c->Esp, 1024)) {
        u32 *p = (u32 *)c->Esp;
        for (int i = 0; i < 256; i++) fprintf(f, "%x%s", p[i], i % 12 == 11 ? "\n" : " ");
    }
    fprintf(f, "\n");
    fclose(f);
    if (lg) fflush(lg);
    return 0;
}
/* row of map pieces: the game has a shared table of 56 entries (0xba7b98) read in 39 places; 4K needs 61. It gets a larger one */
static u32 rangee[256];
static void rangee_pose(void)
{
    static const u32 l[] = {0x954355, 0x954387, 0x95441e, 0x95446b, 0x954d77, 0x95521c, 0x9552f5, 0x95531e, 0x95539f, 0x955db1,
                            0x95672f, 0x9583ee, 0x95904a, 0x95908b, 0x9590d6, 0x959117, 0x95917a, 0x959bf2, 0x95a4f0, 0x95b7bb,
                            0x95c4f2, 0x95c552, 0x95c5e7, 0x95c64f, 0x95c6be, 0x95deac, 0x95df03, 0x95dfb7, 0x95e6e3, 0x95e73b,
                            0x95e7eb, 0x95f409, 0x95f572, 0x95f5c9, 0x95f636, 0x95fc79, 0x95fdd7, 0x95fe32, 0x95fe9f};
    int n = sizeof l / 4, k, i;
    for (int t = 0; t < 2; t++)
        for (i = 0; i < n; i++) {
            for (k = 1; k < 8; k++)
                if (*(u32 *)(l[i] + k) == 0xba7b98) break;
            if (k == 8) {
                L("map row: unexpected code at %x\n", l[i]);
                return;
            }
            if (t) {
                DWORD o;
                VirtualProtect((void *)(l[i] + k), 4, PAGE_EXECUTE_READWRITE, &o);
                *(u32 *)(l[i] + k) = (u32)rangee;
                VirtualProtect((void *)(l[i] + k), 4, o, &o);
            }
        }
}
/* explosion shock wave (ONDAS.GRL): the game builds its sprite then draws it. At a zoom other than 1, the two computations differ by one
 * pixel: right at an edge, the first gives up (off screen) but the drawing still happens, on a sprite never filled -> crash. The drawing is
 * skipped when the first step gave up */
extern void h_souffle(void);
__asm__(
    ".globl _h_souffle\n_h_souffle:\n pushal\n leal 36(%esp),%eax\n pushl %ebp\n pushl %esi\n pushl %eax\n call _on_prend\n addl "
    "$12,%esp\n "
    "testl %eax,%eax\n popal\n jnz 2f\n addl $4,%esp\n movl $0,0xba1174\n movl $0x938df0,%eax\n call *%eax\n cmpl $0,0xba1174\n jne 1f\n "
    "pushl $0x94322b\n ret\n1: pushl $0x9431e6\n ret\n2: addl $32,%esp\n pushl $0x94322b\n ret\n");
static void souffle_pose(void)
{
    static const u8 v[5] = {0xe8, 0x0a, 0x5c, 0xff, 0xff}, w[3] = {0x8b, 0x4d, 0x0c};
    u8 *q = (u8 *)0x9431e1;
    DWORD o;
    if (memcmp(q, v, 5) || memcmp((void *)0x94322b, w, 3)) {
        L("shock wave: unexpected code, left as is\n");
        return;
    }
    if (VirtualProtect(q, 5, PAGE_EXECUTE_READWRITE, &o)) {
        *(u32 *)(q + 1) = (u32)h_souffle - 0x9431e6;
        VirtualProtect(q, 5, o, &o);
    }
}
/* same trap for the sprite put together by 0x90c3d0 and drawn by 0x947ef0: its own screen test (0x90c430) is noted, and the drawing is
 * skipped when it gave up */
extern void h_lentille(void), h_lentille_vue(void);
__asm__(
    ".globl _h_lentille\n_h_lentille:\n pushal\n pushl %edi\n pushl %esi\n pushl %ebp\n call _c_lentille\n addl $12,%esp\n testl %eax,%eax\n "
    "popal\n jz 2f\n addl $20,%esp\n pushl $0x94809d\n ret\n2: movl $0,_len_vu\n addl $4,%esp\n movl $0x90c970,%eax\n call *%eax\n cmpl $0,_len_vu\n jne 1f\n "
    "pushl $0x94809d\n ret\n1: pushl $0x948011\n ret\n"
    ".globl _h_lentille_vue\n_h_lentille_vue:\n popl _len_ret\n movl $0x420cf0,%eax\n call *%eax\n pushl _len_ret\n testb %al,%al\n "
    "je 1f\n movl $1,_len_vu\n1: ret\n");
u32 len_vu __attribute__((used)), len_ret __attribute__((used));
static void lentille_pose(void)
{
    static const u8 v[5] = {0xe8, 0x5f, 0x49, 0xfc, 0xff}, w[5] = {0xe8, 0xbb, 0x48, 0xb1, 0xff}, f[3] = {0x5f, 0x5e, 0x5b};
    u8 *q = (u8 *)0x94800c, *t = (u8 *)0x90c430;
    DWORD o;
    if (memcmp(q, v, 5) || memcmp(t, w, 5) || memcmp((void *)0x94809d, f, 3)) {
        L("sprite at the edge: unexpected code, left as is\n");
        return;
    }
    if (!VirtualProtect(t, 5, PAGE_EXECUTE_READWRITE, &o)) return;
    *(u32 *)(t + 1) = (u32)h_lentille_vue - 0x90c435;
    VirtualProtect(t, 5, o, &o);
    if (!VirtualProtect(q, 5, PAGE_EXECUTE_READWRITE, &o)) return;
    *(u32 *)(q + 1) = (u32)h_lentille - 0x948011;
    VirtualProtect(q, 5, o, &o);
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, void *x)
{
    if (r != 1) return 1;
    lg = fopen("comm2enhanced.log", "w");
    SetProcessDPIAware();
    AddVectoredExceptionHandler(1, veh);
    au_pose();
    op_lit();
    co_pose();
    res_pose();
    {
        DWORD o;
        VirtualProtect((void *)0x9522cf, 4, 0x40, &o);
        if (*(u32 *)0x9522cf == 0x18) *(u32 *)0x9522cf = 0x40;
    }
    occ = calloc(AT, AH);
    mapsrc = calloc(MW * MH, 2);
    mapvue = calloc(IMG, 2);
    ui_fd = calloc(IMG, 2);
    for (int k = 0; k < NCA; k++) {
        ui_p[k] = calloc(IMG, 2);
        ui_pq[k] = calloc(IMG, 2);
        ui_m[k] = calloc(IMG, 1);
        ui_mq[k] = calloc(IMG, 1);
    }
    ui_sc = calloc(IMG, 2);
    rDDC = *(PDDC *)0xbaa794;
    vp((void *)0xbaa794, hDDC);
    vp((void *)0xbaac14, mGet);
    vp((void *)0xbaab2c, mSet);
    vp((void *)0xbaac20, mS2C);
    vp((void *)0xbaab30, mC2S);
    vp((void *)0xbaabe0, mCR);
    vp((void *)0xbaab64, mWR);
    vp((void *)0xbaac18, mWFP);
    vp((void *)0xbaab8c, mSWP);
    tr_mesh = mktramp(0x9212b0, 8);
    jmp(0x9212b0, h_mesh, 8);
    tr_obj = mktramp(0x93cfc0, 9);
    jmp(0x93cfc0, h_obj, 9);
    u8 *c = (u8 *)0x4324b0;
    L("4324b0: %02x %02x %02x %02x %02x %02x\n", c[0], c[1], c[2], c[3], c[4], c[5]);
    tr_act = mktramp(0x470b30, 6);
    jmp(0x470b30, h_act, 6);
    tr_tab = mktramp(0x466990, 5);
    jmp(0x466990, h_tab, 5);
    jmp(0x415230, h_touche, 5);
    tr_colle = mktramp(0x4324b0, 6);
    jmp(0x4324b0, h_colle, 6);
    {
        static const u32 mel[3] = {0x90e186, 0x90e571, 0x90e5db};
        int bon = 1;
        for (int i = 0; i < 3; i++)
            if (*(u8 *)mel[i] != 0x74) bon = 0;
        if (bon)
            for (int i = 0; i < 3; i++) {
                DWORD o;
                VirtualProtect((void *)mel[i], 1, PAGE_EXECUTE_READWRITE, &o);
                *(u8 *)mel[i] = 0xeb;
                VirtualProtect((void *)mel[i], 1, o, &o);
            }
        L("zoom animation blur removed: %d\n", bon);
    }
    tr_piece = mktramp(0x9275e0, 9);
    jmp(0x9275e0, h_piece, 9);
    tr_pol = mktramp(0x96fc70, 9);
    jmp(0x96fc70, h_pol, 9);
    tr_onde = mktramp(0x433070, 6);
    jmp(0x433070, h_onde, 6);
#if TEST
    tr_essai = mktramp(0x59a6f0, 6);
    jmp(0x59a6f0, h_essai, 6);
#endif
    tr_fin = mktramp(0x91b5b0, 5);
    jmp(0x91b5b0, h_fin, 5);
    tr_plat = mktramp(0x4325c0, 7);
    jmp(0x4325c0, h_plat, 7);
    { /* tile loader queue: 300 places originally, ~540 needed on screen; the extra ones were dropped until the next frame (bottom half of
         the map wrong at each version change) */
        u8 *q = (u8 *)0x4e7c74;
        DWORD vp;
        if (q[0] == 0x68 && *(u32 *)(q + 1) == 300 && VirtualProtect(q, 5, PAGE_EXECUTE_READWRITE, &vp)) {
            *(u32 *)(q + 1) = 2048;
            VirtualProtect(q, 5, vp, &vp);
        }
    }
    tr_lieu = mktramp(0x51e780, 5);
    jmp(0x51e780, h_lieu, 5);
    tr_taille = mktramp(0x634870, 5);
    jmp(0x634870, h_taille, 5);
    if (ci_app(0x5259c4, 0x633d40, zo_centre, 0)) ci_app(0x5259c4, 0x633d40, zo_centre, 1);
    tr_pz = mktramp(0x5258f0, 5);
    jmp(0x5258f0, h_pz, 5);
    tr_ea1 = mktramp(0x97a8c0, 6);
    jmp(0x97a8c0, h_ea1, 6);
    tr_ea2 = mktramp(0x97ae80, 6);
    jmp(0x97ae80, h_ea2, 6);
    tr_sol = mktramp(0x953ea0, 9);
    jmp(0x953ea0, h_sol, 9);
    tr_ui = mktramp(0x8d9940, 8);
    jmp(0x8d9940, h_ui, 8);
    tr_cur = mktramp(0x90ac80, 6);
    jmp(0x90ac80, h_cur, 6);
    tr_carnet = mktramp(0x52ab20, 8);
    jmp(0x52ab20, h_carnet, 8);
    tr_zo1 = mktramp(0x95ef80, 9);
    jmp(0x95ef80, h_zo1, 9);
    tr_zo2 = mktramp(0x95f7f0, 9);
    jmp(0x95f7f0, h_zo2, 9);
    { /* sound output: 44100 Hz instead of 22050, for higher quality music files */
        u8 *q = (u8 *)0x402bf9;
        DWORD vp;
        if (q[0] == 0x68 && *(u32 *)(q + 1) == 22050 && VirtualProtect(q, 5, PAGE_EXECUTE_READWRITE, &vp)) {
            *(u32 *)(q + 1) = 44100;
            VirtualProtect(q, 5, vp, &vp);
        }
    }
    op_pose_page();
    {
        static const u8 v[6] = {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c};
        if (!memcmp((void *)0x452b40, v, 6)) {
            tr_lun = mktramp(0x452b40, 6);
            jmp(0x452b40, h_lun, 6);
            if (!memcmp((void *)0x655950, "\x53\x8b\xd9\x56\x8b\x43\x0c", 7)) {
                tr_jum = mktramp(0x655950, 7);
                jmp(0x655950, h_jum, 7);
            }
        } else
            L("scope: unexpected code, left as is\n");
    }
    ci_pose();
    pa_pose();
    pl_pose();
    msg_pose();
    pr_pose();
    bo_pose();
    if (TEST && GetFileAttributesA("PLUIE") != ~0u) { /* rain from the start */
        static const u8 p[5] = {0xb8, 1, 0, 0, 0};
        DWORD o;
        VirtualProtect((void *)0x4e4a3d, 5, 0x40, &o);
        memcpy((void *)0x4e4a3d, p, 5);
    }
    tr_sil = mktramp(0x9469f0, 7);
    jmp(0x9469f0, h_sil, 7);
    jmp(0x415140, attente, 7);
    jmp(0x5ed260, palier, 9);
    tr_dir = mktramp(0x90ad70, 5);
    jmp(0x90ad70, h_dir, 5);
    ui_pick0 = *(u32 *)(0xae905c + 0x5c);
    vp((void *)(0xae905c + 0x5c), ui_pick);
    rangee_pose();
    souffle_pose();
    lentille_pose();
    L("ready\n");
    return 1;
}

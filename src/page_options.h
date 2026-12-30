/* Graphics options page: language and pictures. Everything is made at first start from the player's own files (menus and fonts of
 * DATA.PCK): no game picture is distributed. po_langue(): 0 English, 1 French, 2 German, 3 Spanish. po_genere(): writes the .grl if it is
 * missing or comes from another language or version. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifdef _WIN32
#define po_seek _fseeki64
#else
#include <strings.h>
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#define po_seek fseeko
#endif
#define PO_VERSION 1
#define PW 640
#define PH 480
#define PN (PW * PH)
typedef unsigned char po8;
typedef unsigned int po32;
#ifndef PO_LOG
#define PO_LOG(...) fprintf(stderr, __VA_ARGS__)
#endif
/* ---- texts (latin-1) ---- */
static const char *const po_titre[4] = {"GRAPHICS OPTIONS", "OPTIONS GRAPHIQUES", "GRAFIKOPTIONEN",
                                        "OPCIONES GR\xc1"
                                        "FICAS"};
static const char *const po_noms[4][7] = {
    {"GAME RESOLUTION", "3D RENDERING", "INTERFACE SIZE", "CURSOR SIZE", "3D TEXTURES", "3D UPSCALING", "2D FILTERING"},
    {"RESOLUTION DU JEU", "RENDU 3D", "TAILLE DE L'INTERFACE", "TAILLE DU CURSEUR", "TEXTURES 3D", "AGRANDISSEMENT 3D", "FILTRAGE 2D"},
    {"SPIELAUFL\xd6"
     "SUNG",
     "3D-DARSTELLUNG",
     "INTERFACE-GR\xd6"
     "SSE",
     "CURSOR-GR\xd6"
     "SSE",
     "3D-TEXTUREN", "3D-HOCHSKALIERUNG", "2D-FILTERUNG"},
    {"RESOLUCI\xd3"
     "N DEL JUEGO",
     "RENDERIZADO 3D",
     "TAMA\xd1"
     "O DE LA INTERFAZ",
     "TAMA\xd1"
     "O DEL CURSOR",
     "TEXTURAS 3D", "ESCALADO 3D", "FILTRADO 2D"}};
static const char *const po_non[4] = {"OFF", "NON", "AUS", "NO"}, *const po_lin[4] = {"LINEAR", "LINEAIRE", "LINEAR", "LINEAL"};
/* ---- game files: next to the game first, otherwise in DATA.PCK ---- */
typedef struct {
    const char *nom;
    po8 *d;
    po32 n;
} PoF;
static void po_lit(PoF *f, int nb)
{
    int reste = 0;
    for (int i = 0; i < nb; i++) {
        f[i].d = 0;
        f[i].n = 0;
        FILE *h = fopen(f[i].nom, "rb");
        if (!h) {
            reste++;
            continue;
        }
        fseek(h, 0, SEEK_END);
        long n = ftell(h);
        rewind(h);
        if (n > 0 && (f[i].d = calloc(n + 16, 1))) f[i].n = (po32)fread(f[i].d, 1, n, h);
        fclose(h);
    }
    if (!reste) return;
    FILE *h = fopen("DATA.PCK", "rb");
    if (!h) return;
    setvbuf(h, 0, _IOFBF, 1 << 18);
    char ch[1024] = "";
    int prof = 0, lg[32];
    po8 e[48];
    struct {
        po32 o, n;
    } ou[16] = {{0, 0}};
    while (fread(e, 48, 1, h) == 1) {
        char n[37];
        memcpy(n, e, 36);
        n[36] = 0;
        po32 z, o;
        memcpy(&z, e + 40, 4);
        memcpy(&o, e + 44, 4);
        int l = (int)strlen(ch);
        if (e[36] == 255) {
            if (!prof) break;
            ch[lg[--prof]] = 0;
            if (!prof) break;
            continue;
        }
        if (e[36] > 1 || l + 40 > (int)sizeof ch) break;
        if (e[36] == 1) {
            if (prof >= 32) break;
            lg[prof++] = l;
            strcat(ch, n);
            strcat(ch, "/");
            continue;
        }
        for (int i = 0; i < nb && i < 16; i++)
            if (!f[i].d && !_strnicmp(f[i].nom, ch, l) && !_stricmp(f[i].nom + l, n)) {
                ou[i].o = o;
                ou[i].n = z;
            }
    }
    for (int i = 0; i < nb && i < 16; i++)
        if (!f[i].d && ou[i].n && ou[i].n < (32u << 20) && !po_seek(h, ou[i].o, SEEK_SET) && (f[i].d = calloc(ou[i].n + 16, 1)))
            f[i].n = (po32)fread(f[i].d, 1, ou[i].n, h);
    fclose(h);
}
static int po_mot(const po8 *t, const char *cle, const char *val)
{
    size_t k = strlen(cle);
    for (const char *p = (const char *)t; p && *p;) {
        while (*p == '\r' || *p == '\n') p++;
        if (!strncmp(p, cle, k) && (p[k] == ' ' || p[k] == '\t')) {
            p += k;
            while (*p == ' ' || *p == '\t' || *p == '"') p++;
            return !_strnicmp(p, val, strlen(val));
        }
        p = strchr(p, '\n');
    }
    return 0;
}
static int po_langue(void)
{
    PoF f = {"DATA/STR/GLOBAL.STR", 0, 0};
    po_lit(&f, 1);
    if (!f.d) return 0;
    int l = po_mot(f.d, "SSAL", "OUI")                                     ? 1
            : po_mot(f.d, "MOPT", "OPTIONEN") || po_mot(f.d, "SSAL", "JA") ? 2
            : po_mot(f.d, "MOPT", "OPCI")                                  ? 3
                                                                           : 0;
    free(f.d);
    return l;
}
/* ---- .GRL pictures and .FNC fonts ---- */
typedef struct {
    char nom[33];
    const po8 *d, *pal;
    po32 n;
    int w, h;
} PoI;
static int po_items(const PoF *f, PoI *t, int max)
{
    if (!f->d || f->n < 24 || memcmp(f->d, "GFRL", 4)) return 0;
    const po8 *b = f->d;
    po32 n, np;
    memcpy(&n, b + 8, 4);
    memcpy(&np, b + 12, 4);
    if (n > 4096 || np > 4096) return 0;
    po32 D = 24 + 64 * n + 44 * np;
    int k = 0;
    if (D > f->n) return 0;
    for (po32 i = 0; i < n && k < max; i++) {
        const po8 *o = b + 24 + 64 * i;
        po32 q[6], p;
        memcpy(t[k].nom, o, 32);
        t[k].nom[32] = 0;
        memcpy(q, o + 32, 24);
        if (q[2] >= np) continue;
        memcpy(&p, b + 24 + 64 * n + 44 * q[2] + 32, 4);
        if (D + q[0] + q[1] > f->n || D + p + 768 > f->n || q[4] > 2048 || q[5] > 2048) continue;
        t[k].d = b + D + q[0];
        t[k].n = q[1];
        t[k].pal = b + D + p;
        t[k].w = q[4];
        t[k].h = q[5];
        k++;
    }
    return k;
}
/* lines: empty, half, full, half ...; returns the colours (floats, 3 per pixel) and the coverage */
static void po_dec(const po8 *b, const po8 *fin, const po8 *pal, int w, int h, float *c, float *a)
{
    const po8 *q = b + 4 + 4 * h;
    for (int y = 0; y < h; y++) {
        po32 r;
        memcpy(&r, b + 4 + 4 * y, 4);
        const po8 *p = q + r;
        int x = 0;
        while (x < w && p < fin) {
            x += *p++;
            for (int s = 0; s < 3 && x < w && p < fin; s++) {
                int m = *p++;
                for (; m-- && x < w && p < fin; x++, p++) {
                    if (c)
                        for (int k = 0; k < 3; k++) c[(y * w + x) * 3 + k] = pal[*p * 3 + k];
                    if (a) a[y * w + x] = s == 1 ? 1 : .5f;
                }
            }
        }
    }
}
static float *po_image(const PoI *t, int n, const char *nom, int w, int h)
{
    for (int i = 0; i < n; i++)
        if (!_stricmp(t[i].nom, nom) && t[i].w == w && t[i].h == h) {
            float *c = calloc(w * h * 3, 4);
            if (c) po_dec(t[i].d, t[i].d + t[i].n, t[i].pal, w, h, c, 0);
            return c;
        }
    PO_LOG("picture %s missing\n", nom);
    return 0;
}
/* ---- computing ---- */
typedef struct {
    int w, h;
    float *d;
} PoM; /* mask */
static PoM po_m(int w, int h)
{
    PoM m = {w, h, calloc((size_t)w * h + 1, 4)};
    return m;
}
static void po_flou(float *a, int w, int h, float sy, float sx)
{
    float *t = malloc(w * h * 4);
    for (int ax = 0; ax < 2; ax++) {
        float s = ax ? sx : sy;
        if (s <= 0) continue;
        int r = (int)(3 * s + 1);
        float k[64], z = 0;
        if (r > 31) r = 31;
        for (int i = -r; i <= r; i++) z += k[i + r] = expf(-i * i / 2.f / s / s);
        memcpy(t, a, w * h * 4);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                float v = 0;
                for (int i = -r; i <= r; i++) {
                    int X = ax ? x + i : x, Y = ax ? y : y + i;
                    X = X < 0 ? 0 : X >= w ? w - 1 : X;
                    Y = Y < 0 ? 0 : Y >= h ? h - 1 : Y;
                    v += k[i + r] * t[Y * w + X];
                }
                a[y * w + x] = v / z;
            }
    }
    free(t);
}
static float po_lanc(float x)
{
    x = fabsf(x);
    if (x < 1e-4f) return 1;
    if (x >= 3) return 0;
    x *= 3.14159265f;
    return 3 * sinf(x) * sinf(x / 3) / x / x;
}
static PoM po_ech(PoM a, int w, int h)
{
    PoM t = po_m(w, a.h), r = po_m(w, h);
    for (int ax = 0; ax < 2; ax++) {
        int n = ax ? h : w, m = ax ? a.h : a.w;
        float e = (float)m / n, s = e > 1 ? e : 1;
        for (int i = 0; i < n; i++) {
            float c = (i + .5f) * e - .5f;
            int j0 = (int)ceilf(c - 3 * s), j1 = (int)floorf(c + 3 * s);
            for (int l = 0; l < (ax ? w : a.h); l++) {
                float v = 0, z = 0;
                for (int j = j0; j <= j1; j++) {
                    float k = po_lanc((j - c) / s);
                    z += k;
                    if (j >= 0 && j < m) v += k * (ax ? t.d[j * w + l] : a.d[l * a.w + j]);
                }
                v /= z;
                v = v < 0 ? 0 : v > 1 ? 1 : v;
                if (ax)
                    r.d[i * w + l] = v;
                else
                    t.d[l * w + i] = v;
            }
        }
    }
    free(t.d);
    return r;
}
static void po_met(float *c, PoM a, int x, int y)
{
    memset(c, 0, PN * 4);
    for (int j = 0; j < a.h; j++)
        for (int i = 0; i < a.w; i++)
            if (x + i >= 0 && x + i < PW && y + j >= 0 && y + j < PH) c[(y + j) * PW + x + i] = a.d[j * a.w + i];
}
/* a word in one of the game's fonts; o0,o1: top and bottom of the letter O, to set height and line regardless of accents */
static PoM po_mot_image(const PoF *f, const char *t, int esp, int blanc, int *o0, int *o1)
{
    PoM r = po_m(1, 1);
    const po8 *b = f->d;
    if (!b || f->n < 5364) return r;
    int n = 256;
    while (n && !b[3 + n]) n--;
    int W = 0;
    *o0 = 0;
    *o1 = 1;
    for (int pas = 0; pas < 2; pas++) {
        int x = 0;
        if (pas) {
            free(r.d);
            r = po_m(W + 4, 64);
        }
        for (int k = -1; k < 0 || t[k]; k++) {
            po8 c = k < 0 ? 'O' : (po8)t[k];
            if (c == ' ' && blanc) {
                x += blanc;
                continue;
            }
            const po8 *q = memchr(b + 4, c, n);
            if (!q) continue;
            int g = (int)(q - b - 4);
            po32 m[2], o;
            memcpy(m, b + 272 + 16 * g, 8);
            memcpy(&o, b + 3728 + 4 * g, 4);
            int w = m[0], h = m[1];
            if (w > 256 || h > 64 || 4592 + o + 4 + 4 * h > f->n) continue;
            if (k < 0) {
                if (pas) {
                    float *a = calloc(w * h, 4);
                    int u = -1, v = 0;
                    po_dec(b + 4592 + o, b + f->n, 0, w, h, 0, a);
                    for (int y = 0; y < h; y++)
                        for (int i = 0; i < w; i++)
                            if (a[y * w + i] > .6f) {
                                if (u < 0) u = y;
                                v = y + 1;
                            }
                    if (u >= 0) {
                        *o0 = u;
                        *o1 = v;
                    }
                    free(a);
                }
                continue;
            }
            if (pas) {
                float *a = calloc(w * h, 4);
                po_dec(b + 4592 + o, b + f->n, 0, w, h, 0, a);
                for (int y = 0; y < h; y++)
                    for (int i = 0; i < w; i++)
                        if (x + i < r.w) r.d[y * r.w + x + i] = a[y * w + i];
                free(a);
            }
            x += w + esp;
        }
        W = x;
    }
    return r;
}
/* enlarged word: the letter O is "haut" pixels high; larg_max narrows it if needed. *cy: middle of the letters */
static PoM po_grand(const PoF *f, const char *t, int esp, int blanc, float haut, int larg_max, int net, float *cy)
{
    int a, b;
    PoM m = po_mot_image(f, t, esp, blanc, &a, &b);
    float k = haut / (b - a);
    if (m.w * k > larg_max) k = (float)larg_max / m.w;
    PoM r = po_ech(m, (int)(m.w * k + .5f), (int)(m.h * k + .5f));
    free(m.d);
    *cy = (a + b) * k / 2;
    if (net)
        for (int i = 0; i < r.w * r.h; i++) {
            float v = (r.d[i] - .28f) / .44f;
            v = v < 0 ? 0 : v > 1 ? 1 : v;
            r.d[i] = v * v * (3 - 2 * v);
        }
    return r;
}
static void po_ecrit(float *im, const float *a, float cr, float cg, float cb, int dx, int dy, float s, float f)
{
    static const float n[3] = {14, 11, 7};
    float co[3] = {cr, cg, cb}, *o = calloc(PN, 4);
    for (int y = dy; y < PH; y++)
        for (int x = dx; x < PW; x++) o[y * PW + x] = a[(y - dy) * PW + x - dx];
    po_flou(o, PW, PH, s, s);
    for (int i = 0; i < PN; i++) {
        float q = o[i] * f;
        for (int k = 0; k < 3; k++) {
            float v = im[i * 3 + k] * (1 - q) + n[k] * q;
            im[i * 3 + k] = v * (1 - a[i]) + co[k] * a[i];
        }
    }
    free(o);
}
/* dark reflection of the title, as on the other pages: stretched, turned by "deg", blurred */
static void po_reflet(float *im, PoM t, float kx, float ky, float deg, int x, int y, float s, float f)
{
    float r = deg * 3.14159265f / 180, c = cosf(r), n = sinf(r), w = t.w * kx, h = t.h * ky, H = w * n + h * c, W = w * c + h * n;
    float *o = calloc(PN, 4);
    for (int Y = 0; Y < PH; Y++)
        for (int X = 0; X < PW; X++) {
            float u = X - x - W / 2 + .5f, v = Y - y - H / 2 + .5f, a = (u * c - v * n + w / 2) / kx - .5f,
                  b = (u * n + v * c + h / 2) / ky - .5f;
            int i = (int)floorf(a), j = (int)floorf(b);
            if (i < 0 || j < 0 || i + 1 >= t.w || j + 1 >= t.h) continue;
            a -= i;
            b -= j;
            const float *p = t.d + j * t.w + i;
            o[Y * PW + X] = (p[0] * (1 - a) + p[1] * a) * (1 - b) + (p[t.w] * (1 - a) + p[t.w + 1] * a) * b;
        }
    po_flou(o, PW, PH, s, s);
    for (int i = 0; i < PN; i++)
        for (int k = 0; k < 3; k++) im[i * 3 + k] *= 1 - o[i] * f;
    free(o);
}
static int po_cmp(const void *a, const void *b)
{
    float x = *(const float *)a, y = *(const float *)b;
    return (x > y) - (x < y);
}
static float po_bande(float y, float a, float b) { return 1 / (1 + expf(-(y - a))) * (1 / (1 + expf(y - b))); }
static void po_rect(float *m, int x0, int y0, int x1, int y1, float s)
{
    memset(m, 0, PN * 4);
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) m[y * PW + x] = 1;
    po_flou(m, PW, PH, s, s);
}
/* blank paper: what the menus have in common, where a text or a slider does not stand out from the others */
static float *po_fond(float **A, const float *O, const float *J, const float *GO, const float *NO)
{
    float *cl = calloc(PN * 3, 4), *po = calloc(PN * 8, 4), *tm = malloc(PN * 4), *m = malloc(PN * 4);
    for (int i = 0; i < PN; i++)
        for (int k = 0; k < 3; k++) {
            float v[8];
            for (int j = 0; j < 8; j++) v[j] = A[j][i * 3 + k];
            qsort(v, 8, 4, po_cmp);
            float md = (v[3] + v[4]) / 2;
            for (int j = 0; j < 8; j++) {
                float e = fabsf(A[j][i * 3 + k] - md);
                if (e > po[j * PN + i]) po[j * PN + i] = e;
            }
        }
    for (int j = 0; j < 8; j++) {
        float *p = po + j * PN;
        memcpy(tm, p, PN * 4);
        for (int y = 0; y < PH; y++)
            for (int x = 0; x < PW; x++) {
                float s = 0;
                for (int v = -2; v < 3; v++)
                    for (int u = -2; u < 3; u++) {
                        int X = x + u, Y = y + v;
                        X = X < 0 ? 0 : X >= PW ? PW - 1 : X;
                        Y = Y < 0 ? 0 : Y >= PH ? PH - 1 : Y;
                        s += tm[Y * PW + X];
                    }
                s /= 175;
                p[y * PW + x] = expf(-s * s) + 1e-6f;
            }
    }
    for (int i = 0; i < PN; i++) {
        float z = 0;
        for (int j = 0; j < 8; j++) z += po[j * PN + i];
        for (int k = 0; k < 3; k++) {
            float v = 0;
            for (int j = 0; j < 8; j++) v += po[j * PN + i] * A[j][i * 3 + k];
            cl[i * 3 + k] = v / z;
        }
    }
    /* the title is in the same place everywhere: this strip comes from the NOTA screen, matched in brightness */
    po_rect(m, 110, 30, 540, 84, 3);
    float g[3];
    for (int k = 0; k < 3; k++) {
        float a = 0, b = 0;
        for (int y = 14; y < 100; y++)
            for (int x = (y < 30 ? 100 : 250); x < 550; x++)
                if (y < 30 || y >= 84) {
                    a += cl[(y * PW + x) * 3 + k];
                    b += NO[(y * PW + x) * 3 + k];
                }
        g[k] = a / b;
    }
    for (int i = 0; i < PN; i++)
        for (int k = 0; k < 3; k++) cl[i * 3 + k] = cl[i * 3 + k] * (1 - m[i]) + NO[i * 3 + k] * g[k] * m[i];
    /* strips where one given menu is blank: options (top), in-game options (middle and bottom) */
    memset(m, 0, PN * 4);
    for (int y = 253; y < 277; y++)
        for (int x = 110; x < 530; x++) m[y * PW + x] = 1;
    po_flou(m, PW, PH, .4f, 2);
    for (int y = 0; y < PH; y++) {
        float w[4] = {po_bande(y, -99, 84), po_bande(y, 84, 126), po_bande(y, 126, 211), po_bande(y, 211, 999)}, v = po_bande(y, 280, 999),
              z = w[0] + w[1] + w[2] + w[3], q3[3] = {1, 1, 1};
        if (y >= 250 && y < 280)
            for (int k = 0; k < 3; k++) {
                float a = 0, b = 0;
                for (int x = 530; x < 575; x++) {
                    a += O[(y * PW + x) * 3 + k];
                    b += GO[(y * PW + x) * 3 + k];
                }
                q3[k] = a / b;
            }
        for (int x = 0; x < PW; x++)
            for (int k = 0; k < 3; k++) {
                int i = y * PW + x;
                float b = O[i * 3 + k] * (1 - m[i]) + GO[i * 3 + k] * q3[k] * m[i];
                b = b * (1 - v) + J[i * 3 + k] * v;
                cl[i * 3 + k] = (cl[i * 3 + k] * w[0] + O[i * 3 + k] * w[1] + J[i * 3 + k] * w[2] + b * w[3]) / z;
            }
    }
    free(po);
    free(tm);
    free(m);
    return cl;
}
/* ---- writing: colours brought back to the palette of the original picture, with error diffusion ---- */
typedef struct {
    char nom[33];
    po8 *d;
    const po8 *pal;
    po32 n;
    int w, h;
    int a_moi;
} PoS;
static PoS po_sortie(const char *nom, float *im, int w, int h, const po8 *pal)
{
    PoS s;
    memset(&s, 0, sizeof s);
    strcpy(s.nom, nom);
    s.w = w;
    s.h = h;
    s.pal = pal;
    s.a_moi = 1;
    s.d = malloc(8 + 4 * h + (size_t)(w + 4 * (w / 255 + 2)) * h);
    short *ca = malloc(2 << 18);
    memset(ca, 255, 2 << 18);
    po8 *q = s.d + 4 + 4 * h, *q0 = q;
    for (int y = 0; y < h; y++) {
        po32 r = (po32)(q - q0);
        memcpy(s.d + 4 + 4 * y, &r, 4);
        for (int x = 0; x < w;) {
            int c = w - x < 255 ? w - x : 255;
            *q++ = 0;
            *q++ = 0;
            *q++ = (po8)c;
            for (int e = x + c; x < e; x++) {
                float *p = im + (y * w + x) * 3;
                int v[3];
                for (int k = 0; k < 3; k++) {
                    float f = p[k] < 0 ? 0 : p[k] > 255 ? 255 : p[k];
                    p[k] = f;
                    v[k] = (int)(f + .5f);
                }
                int cl = (v[0] >> 2) << 12 | (v[1] >> 2) << 6 | v[2] >> 2, b = ca[cl];
                if (b < 0) {
                    int bd = 1 << 30;
                    for (int i = 0; i < 256; i++) {
                        int a = pal[i * 3] - v[0], g = pal[i * 3 + 1] - v[1], u = pal[i * 3 + 2] - v[2], d = a * a + g * g + u * u;
                        if (d < bd) {
                            bd = d;
                            b = i;
                        }
                    }
                    ca[cl] = (short)b;
                }
                *q++ = (po8)b;
                for (int k = 0; k < 3; k++) {
                    float e2 = p[k] - pal[b * 3 + k];
                    if (e2 > 24) e2 = 24;
                    if (e2 < -24) e2 = -24;
                    if (x + 1 < w) p[3 + k] += e2 * 7 / 16;
                    if (y + 1 < h) {
                        if (x) p[w * 3 - 3 + k] += e2 * 3 / 16;
                        p[w * 3 + k] += e2 * 5 / 16;
                        if (x + 1 < w) p[w * 3 + 3 + k] += e2 / 16;
                    }
                }
            }
            if (x < w) *q++ = 0;
        }
    }
    free(ca);
    po32 n = (po32)(q - q0);
    memcpy(s.d, &n, 4);
    s.n = n + 4 + 4 * h;
    return s;
}
static int po_ecrit_grl(const char *fn, PoS *s, int n, const po32 *marque)
{
    char t[300];
    snprintf(t, sizeof t, "%s.neuf", fn);
    FILE *f = fopen(t, "wb");
    if (!f) return 0;
    po32 e[5] = {100, n, n, 64, 44}, off = 0, po = 0;
    fwrite("GFRL", 1, 4, f);
    fwrite(e, 4, 5, f);
    for (int i = 0; i < n; i++) {
        char nm[32] = {0};
        memcpy(nm, s[i].nom, 31);
        po32 q[8] = {off, s[i].n, i, 2, s[i].w, s[i].h, 0, 0};
        fwrite(nm, 1, 32, f);
        fwrite(q, 4, 8, f);
        off += s[i].n;
    }
    po = off;
    for (int i = 0; i < n; i++) {
        char nm[32] = {0};
        memcpy(nm, s[i].nom, 31);
        po32 q[3] = {po + 768 * i, 768, 256};
        fwrite(nm, 1, 32, f);
        fwrite(q, 4, 3, f);
    }
    for (int i = 0; i < n; i++) fwrite(s[i].d, 1, s[i].n, f);
    for (int i = 0; i < n; i++) fwrite(s[i].pal, 1, 768, f);
    fwrite(marque, 4, 3, f);
    int bon = !ferror(f);
    if (fclose(f)) bon = 0;
    if (!bon) {
        remove(t);
        return 0;
    }
    remove(fn);
    return !rename(t, fn);
}
static const po8 *po_pal(const PoI *t, int n, const char *nom)
{
    for (int i = 0; i < n; i++)
        if (!_stricmp(t[i].nom, nom)) return t[i].pal;
    return 0;
}
/* 1 if the file is ready */
static int po_genere(const char *fn, int lang)
{
    po32 mq[3] = {0x32636e65, PO_VERSION, (po32)lang}, lu[3] = {0, 0, 0};
    FILE *h = fopen(fn, "rb");
    if (h) {
        if (!fseek(h, -12, SEEK_END) && fread(lu, 4, 3, h) == 3 && !memcmp(lu, mq, 12)) {
            fclose(h);
            return 1;
        }
        fclose(h);
    }
    enum { OPT, SON, JEU, NOTA, PAUSE, TUTO, F12, F19, NF };
    PoF f[NF] = {{"DATA/MENUS/OPTIONS.GRL"},       {"DATA/MENUS/SOUNDOPTS.GRL"},    {"DATA/MENUS/GAMEOPTIONS.GRL"},
                 {"DATA/MENUS/NOTA.GRL"},          {"DATA/MENUS/INGAME.GRL"},       {"DATA/MENUS/TUTORIALLISTA.GRL"},
                 {"DATA/FONTS/FONT_12_COLOR.FNC"}, {"DATA/FONTS/FONT_19_COLOR.FNC"}};
    po_lit(f, NF);
    int bon = 0;
    PoI t[6][32];
    int n[6];
    for (int i = 0; i < 6; i++) n[i] = po_items(&f[i], t[i], 32);
    float *I[9] = {po_image(t[OPT], n[OPT], "Options", PW, PH),
                   po_image(t[OPT], n[OPT], "OptionsInGame", PW, PH),
                   po_image(t[SON], n[SON], "SOUNDOPTS", PW, PH),
                   po_image(t[JEU], n[JEU], "gameoptions", PW, PH),
                   po_image(t[JEU], n[JEU], "gameoptionsingame", PW, PH),
                   po_image(t[PAUSE], n[PAUSE], "InGame", PW, PH),
                   po_image(t[PAUSE], n[PAUSE], "InGameRed", PW, PH),
                   po_image(t[TUTO], n[TUTO], "tutorial", PW, PH),
                   po_image(t[NOTA], n[NOTA], "NOTA", PW, PH)};
    float *b = po_image(t[OPT], n[OPT], "SOUNDO", 407, 25);
    int complet = b && f[F12].n > 5364 && f[F19].n > 5364;
    for (int i = 0; i < 9; i++)
        if (!I[i]) complet = 0;
    if (complet) {
        float *O = I[0], *S = I[2], *cl = po_fond(I, O, I[4], I[3], I[8]), *pg = malloc(PN * 12), *ma = malloc(PN * 4),
              *mb = malloc(PN * 4);
        PoS s[40];
        int ns = 0;
        float cy;
        const char *ti = po_titre[lang];
        /* the page */
        memcpy(pg, cl, PN * 12);
        PoM T = po_grand(&f[F19], ti, 2, 9, 28.8f, 520, 1, &cy);
        po_reflet(pg, T, .93f, .93f, 2.5f, 34, (int)(20 - cy * .93f), .6f, .42f);
        po_reflet(pg, T, 1.09f, 2.25f, 0, 62, (int)(66 - cy * 2.25f), 1, .33f);
        static float r1[30][PW][3], en[30][9][3];
        static const int cr[6] = {397, 431, 465, 498, 531, 565};
        for (int y = 0; y < 30; y++) {
            for (int x = 0; x < PW; x++)
                for (int k = 0; k < 3; k++) {
                    float v[5];
                    for (int j = 0; j < 5; j++) {
                        int i = ((112 + 40 * j + y) * PW + x) * 3 + k;
                        v[j] = S[i] - cl[i];
                    }
                    qsort(v, 5, 4, po_cmp);
                    r1[y][x][k] = v[2];
                }
            for (int k = 0; k < 3; k++) {
                float pl[8], mo = 0;
                for (int i = 0; i < 8; i++) {
                    pl[i] = 0;
                    for (int j = 0; j < 6; j++) pl[i] += r1[y][cr[j] + 9 + i][k] / 6;
                    mo += pl[i] / 8;
                }
                for (int i = 0; i < 9; i++) {
                    en[y][i][k] = -mo;
                    for (int j = 0; j < 6; j++) en[y][i][k] += r1[y][cr[j] - 4 + i][k] / 6;
                }
                for (int j = 0; j < 6; j++)
                    for (int i = 0; i < 11; i++) r1[y][cr[j] - 5 + i][k] = pl[i % 8];
            }
        }
        static const int cran[7] = {7, 5, 1, 1, 4, 4, 4};
        for (int l = 0; l < 7; l++) {
            int y0 = 115 + 43 * l;
            for (int y = 0; y < 30; y++) {
                float p = y < 5 ? 1 : y < 23 ? 1.17f : .92f + .08f * (y - 23) / 6;
                for (int x = 0; x < 346; x++) {
                    float g = (x - 60) / 110.f;
                    g = g < 0 ? 0 : g > 1 ? 1 : g;
                    for (int k = 0; k < 3; k++) pg[((y0 + y) * PW + x) * 3 + k] *= 1 + (p - 1) * g;
                }
                for (int x = 346; x < PW; x++)
                    for (int k = 0; k < 3; k++) pg[((y0 + y) * PW + x) * 3 + k] += r1[y][x][k];
                for (int i = 0; i < cran[l] - 1; i++) {
                    int c = (int)(377 + 208 * (i + .5f) / (cran[l] - 1) + .5f);
                    for (int x = 0; x < 9; x++)
                        for (int k = 0; k < 3; k++) pg[((y0 + y) * PW + c - 4 + x) * 3 + k] += en[y][x][k];
                }
            }
            int a0, a1;
            PoM m = po_mot_image(&f[F12], po_noms[lang][l], 1, 0, &a0, &a1);
            po_met(ma, m, 29, 129 + 43 * l - (a0 + a1 - 1) / 2);
            free(m.d);
            po_ecrit(pg, ma, 228, 223, 188, 2, 2, 1.1f, .8f);
        }
        po_met(ma, T, (PW - T.w) / 2, (int)(55.5f - cy));
        po_ecrit(pg, ma, 246, 242, 202, 4, 4, 1.3f, .85f);
        free(T.d);
        /* both options menus, with the new button in place of the old resolution choice */
        PoM E = po_grand(&f[F19], ti, 3, 11, 12.7f, 380, 0, &cy);
        for (int m = 0; m < 2; m++) {
            float *o = I[m];
            float y = m ? 0x7a + 12.5f : 0x82 + 12.5f;
            po_rect(mb, 186, 122, 456, 164, 2);
            for (int i = 0; i < PN; i++)
                for (int k = 0; k < 3; k++) o[i * 3 + k] = o[i * 3 + k] * (1 - mb[i]) + cl[i * 3 + k] * mb[i];
            po_met(ma, E, (int)(319.5f - E.w / 2.f), (int)(y - cy - .5f));
            po_ecrit(o, ma, 230, 225, 190, 2, 2, 1.2f, .75f);
        }
        /* the same button under the mouse: the paper takes the shades of the "sound" button */
        float br[25 * 407 * 3];
        for (int k = 0; k < 3; k++) {
            double sx = 0, sy = 0, xx = 0, xy = 0, c = 0;
            for (int y = 3; y < 22; y++)
                for (int x = 4; x < 403; x++)
                    if (x < 60 || x >= 347) {
                        double u = cl[((0xf8 + y) * PW + 0x76 + x) * 3 + k], v = b[(y * 407 + x) * 3 + k];
                        sx += u;
                        sy += v;
                        xx += u * u;
                        xy += u * v;
                        c++;
                    }
            double p = (c * xy - sx * sy) / (c * xx - sx * sx), q = (sy - p * sx) / c;
            for (int y = 0; y < 25; y++)
                for (int x = 0; x < 407; x++) {
                    int bo = y < 3 || y >= 22 || x < 4 || x >= 403;
                    int X = bo && (y < 3 || y >= 22) && x >= 60 && x < 347 ? 350 : x;
                    br[(y * 407 + x) * 3 + k] = bo ? b[(y * 407 + X) * 3 + k] : (float)(q + p * cl[((0x82 + y) * PW + 0x76 + x) * 3 + k]);
                }
        }
        static const float nb[3] = {17, 26, 18};
        int ex = (int)(201.5f - E.w / 2.f), ey = (int)(13 - cy);
        for (int y = 0; y < E.h; y++)
            for (int x = 0; x < E.w; x++)
                if (ey + y >= 0 && ey + y < 25 && ex + x >= 0 && ex + x < 407)
                    for (int k = 0; k < 3; k++) {
                        float a = E.d[y * E.w + x], *p = &br[((ey + y) * 407 + ex + x) * 3 + k];
                        *p = *p * (1 - a) + nb[k] * a;
                    }
        free(E.d);
        s[ns++] = po_sortie("Options", I[0], PW, PH, po_pal(t[OPT], n[OPT], "Options"));
        s[ns++] = po_sortie("OptionsInGame", I[1], PW, PH, po_pal(t[OPT], n[OPT], "OptionsInGame"));
        s[ns++] = po_sortie("VIDEOOPTS", pg, PW, PH, po_pal(t[SON], n[SON], "SOUNDOPTS"));
        s[ns++] = po_sortie("video", br, 407, 25, po_pal(t[OPT], n[OPT], "SOUNDO"));
        for (int q = 0; q < 2; q++)
            for (int i = 0; i < n[q]; i++)
                if ((q ? t[q][i].w < 100 : t[q][i].w != PW) && ns < 40) {
                    PoS *z = &s[ns++];
                    memset(z, 0, sizeof *z);
                    strcpy(z->nom, t[q][i].nom);
                    z->d = (po8 *)t[q][i].d;
                    z->n = t[q][i].n;
                    z->pal = t[q][i].pal;
                    z->w = t[q][i].w;
                    z->h = t[q][i].h;
                }
        bon = po_ecrit_grl(fn, s, ns, mq);
        if (!bon) PO_LOG("%s: cannot write\n", fn);
        for (int i = 0; i < ns; i++)
            if (s[i].a_moi) free(s[i].d);
        free(cl);
        free(pg);
        free(ma);
        free(mb);
    }
    for (int i = 0; i < 9; i++) free(I[i]);
    free(b);
    for (int i = 0; i < NF; i++) free(f[i].d);
    return bon;
}

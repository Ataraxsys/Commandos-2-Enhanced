/* ================= loading and saving picture =================
 * Quick save and quick load keep the resolution of the mission: their 640x480 picture was drawn as it is in the middle of the screen. It is
 * shown over the whole height, like at 640x480, with the drawing of the pause menu */
static int pr_; /* the picture being shown is this one */
static u32 __attribute__((thiscall)) pr_montre(u32 e, u32 n)
{
    pr_ = W > 640 && H > 480;
    u32 r = cs(0x422220, e, n);
    pr_ = 0;
    return r;
}
static void pr_dessine(void)
{
    int a0 = pa_a[0], a1 = pa_a[1];
    GLuint b = pa_t[2];
    pa_alloue();
    u16 *s = front + (H - 480) / 2 * W + (W - 640) / 2;
    for (int y = 0; y < 480; y++)
        for (int k = 0; k < 2; k++) memcpy(pa_p[1][k] + y * 640, s + y * W, 1280);
    pa_a[0] = pa_t[2] = 0; /* black on both sides */
    pa_a[1] = pa_neuf[1] = 1;
    pa_dessine();
    pa_a[0] = a0;
    pa_a[1] = a1;
    pa_t[2] = b;
    pa_neuf[1] = 1;
}
static void pr_pose(void)
{
    static const u32 t[3] = {0x4e1015, 0x4e12b3, 0x4e1ab6};
    for (int f = 0; f < 2; f++)
        for (int i = 0; i < 3; i++)
            if (!ci_app(t[i], 0x422220, pr_montre, f)) {
                L("saving picture: unexpected code at %x, left as is\n", t[i]);
                return;
            }
}

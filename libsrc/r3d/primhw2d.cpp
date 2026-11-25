#include <math.h>
#include <r3ds.h>
#include <g2.h>
#include <lgd3d.h>
#include <wd3dhw2d.h>

extern "C" {
#include <prim.h>
#include <primconv.h>
#include <primfunc.h>
#include <primcon_.h>
#include <primtab_.h>
}

extern float g_fMaxZ;
extern "C" texture_manager *r3d_tmgr;

extern "C" {
DWORD r3d_hw2d_alpha = 255;
BOOL r3d_hw2d_blend = TRUE;
grs_bitmap *hw2d_bm;
BOOL r3d_hw2d_palette = TRUE;
double r3d_hw2d_znear = 0.25;
double r3d_hw2d_zfar = 256.0;
double r3d_hw2d_z1 = 1024.0 / 1023.0;
double r3d_hw2d_z2 = 256.0 / 1023.0;
double r3d_hw2d_zbias;

void r3d_hw2d_set_znearfar(double z_near, double z_far)
{
   r3d_hw2d_znear = z_near;
   r3d_hw2d_zfar = z_far;
   r3d_hw2d_z1 = z_far / (z_far - z_near);
   r3d_hw2d_z2 = z_near * z_far / (z_far - z_near);
}
}

static sHW2DVertex hw2d_verts[HW2D_MAX_POLY_VERTS];
static double hw2d_zbias_stack[8];
static DWORD hw2d_zbias_depth;
static int (*hw2d_poly_func)(int n, r3s_phandle *vp);

static inline uint hw2d_flags(void)
{
    return r3d_hw2d_blend ? FILL_BLEND : gr_get_fill_type();
}

#define HW2D_SET_XYZ(pv, p)                                          \
{                                                                    \
    r3s_point *pt = (p);                                             \
    fix x = pt->grp.sx + 0x8000;                                     \
    fix y = pt->grp.sy + 0x8000;                                     \
    float z;                                                         \
    if (x > grd_fix_clip.right)                                      \
        x = grd_fix_clip.right;                                      \
    if (x < grd_fix_clip.left)                                       \
        x = grd_fix_clip.left;                                       \
    if (y > grd_fix_clip.bot)                                        \
        y = grd_fix_clip.bot;                                        \
    if (y < grd_fix_clip.top)                                        \
        y = grd_fix_clip.top;                                        \
    (pv)->x = x * (1.0 / 65536.0);                                   \
    (pv)->y = y * (1.0 / 65536.0);                                   \
    z = (float)(r3d_hw2d_z1 - pt->grp.w * r3d_hw2d_z2);             \
    (pv)->z = z;                                                     \
    if (z >= 1.0)                                                    \
        (pv)->z = g_fMaxZ;                                           \
    else if (z < 0.0)                                                \
        (pv)->z = 0.0;                                               \
    (pv)->rhw = pt->grp.w;                                          \
}

static D3DCOLOR hw2d_get_color(void)
{
    if (r3d_hw2d_palette) {
        int c = gr_get_fcolor() & 0xff;
        switch (gr_get_fill_type()) {
        case FILL_CLUT:
            c = ((uchar *)gr_get_fill_parm())[c];
            break;
        case FILL_SOLID:
            c = gr_get_fill_parm();
            break;
        }
        c *= 3;
        return (((((r3d_hw2d_alpha << 8) | grd_pal[c]) << 8) | grd_pal[c + 1]) << 8) | grd_pal[c + 2];
    }
    switch (gr_get_fill_type()) {
    case FILL_NORM:
        return (gr_get_fcolor() & 0xffffff) | (r3d_hw2d_alpha << 24);
    case FILL_SOLID:
        return (gr_get_fill_parm() & 0xffffff) | (r3d_hw2d_alpha << 24);
    }
    return (r3d_hw2d_alpha << 24) | 0xff00ff;
}

static D3DCOLOR hw2d_get_color16(void)
{
    ulong c;

    if (gr_get_fill_type() == FILL_CLUT) {
        ushort fc = (ushort)gr_get_fcolor();
        ushort *clut = (ushort *)gr_get_fill_parm();
        c = (ushort)(clut[256 + (fc >> 8)] + clut[fc & 0xff]);
    } else
        c = gr_get_fcolor();
    return 0xff000000 | ((c & 0xf800) << 8) | ((c & 0xe000) << 3) | ((c & 0x7e0) << 5) | ((c & 0x600) >> 1)
           | ((c & 0x1f) << 3) | ((c & 0x1c) >> 2);
}

extern "C" int hw2d_flat_poly(int n, r3s_phandle *vp)
{
    D3DCOLOR color = hw2d_get_color();
    int i;

    for (i = 0; i < n; ++i) {
        sHW2DVertex *pv = &hw2d_verts[i];
        HW2D_SET_XYZ(pv, vp[i]);
        pv->color = color;
    }
    g_pHW2D->DrawPoly(NULL, hw2d_verts, n, hw2d_flags());
    return 0;
}

static int hw2d_gouraud_poly(int n, r3s_phandle *vp)
{
    D3DCOLOR color = hw2d_get_color();
    int i;

    for (i = 0; i < n; ++i) {
        sHW2DVertex *pv = &hw2d_verts[i];
        float s;
        HW2D_SET_XYZ(pv, vp[i]);
        s = ((g2s_point *)&vp[i]->grp)->i;
        if (s > 1.0)
            s = 1.0;
        pv->color = ((((uint)(((color >> 16) & 0xff) * s) << 8) + (uint)(((color >> 8) & 0xff) * s)) << 8)
                              + (uint)(s * (color & 0xff)) + (color & 0xff000000);
    }
    g_pHW2D->DrawPoly(NULL, hw2d_verts, n, hw2d_flags());
    return 0;
}

static int hw2d_rgb_poly(int n, r3s_phandle *vp)
{
    D3DCOLOR color = hw2d_get_color();
    float r = (color >> 16) & 0xff;
    float g = (color >> 8) & 0xff;
    float b = color & 0xff;
    int i;

    for (i = 0; i < n; ++i) {
        sHW2DVertex *pv = &hw2d_verts[i];
        g2s_point *p;
        uint cr, cg, cb;
        HW2D_SET_XYZ(pv, vp[i]);
        p = (g2s_point *)&vp[i]->grp;
        cr = (uint)(p->r * r);
        if (cr > 255)
            cr = 255;
        cg = (uint)(p->g * g);
        if (cg > 255)
            cg = 255;
        cb = (uint)(p->b * b);
        if (cb > 255)
            cb = 255;
        pv->color = (r3d_hw2d_alpha << 24) | (cr << 16) | (cg << 8) | cb;
    }
    g_pHW2D->DrawPoly(NULL, hw2d_verts, n, hw2d_flags());
    return 0;
}

static int hw2d_rgba_poly(int n, r3s_phandle *vp)
{
    D3DCOLOR color = hw2d_get_color();
    float r = (color >> 16) & 0xff;
    float g = (color >> 8) & 0xff;
    float b = color & 0xff;
    float a = r3d_hw2d_alpha;
    int i;

    for (i = 0; i < n; ++i) {
        sHW2DVertex *pv = &hw2d_verts[i];
        g2s_point *p;
        uint cr, cg, cb, ca;
        HW2D_SET_XYZ(pv, vp[i]);
        p = (g2s_point *)&vp[i]->grp;
        cr = (uint)(p->r * r);
        if (cr > 255)
            cr = 255;
        cg = (uint)(p->g * g);
        if (cg > 255)
            cg = 255;
        cb = (uint)(p->b * b);
        if (cb > 255)
            cb = 255;
        ca = (uint)(p->a * a);
        if (ca > 255)
            ca = 255;
        pv->color = (ca << 24) | (cr << 16) | (cg << 8) | cb;
    }
    g_pHW2D->DrawPoly(NULL, hw2d_verts, n, hw2d_flags());
    return 0;
}

extern "C" int hw2d_tmap_poly(int n, r3s_phandle *vp)
{
    D3DCOLOR color = (r3d_hw2d_alpha << 24) | 0xffffff;
    int i;

    for (i = 0; i < n; ++i) {
        sHW2DVertex *pv = &hw2d_verts[i];
        HW2D_SET_XYZ(pv, vp[i]);
        pv->color = color;
        pv->u = ((g2s_point *)&vp[i]->grp)->u;
        pv->v = ((g2s_point *)&vp[i]->grp)->v;
    }
    g_pHW2D->DrawPoly(hw2d_bm, hw2d_verts, n, hw2d_flags() | kHW2DWrap);
    return 0;
}

static int hw2d_lit_tmap_poly(int n, r3s_phandle *vp)
{
    int i;

    for (i = 0; i < n; ++i) {
        sHW2DVertex *pv = &hw2d_verts[i];
        uint c;
        HW2D_SET_XYZ(pv, vp[i]);
        c = (uint)(((g2s_point *)&vp[i]->grp)->i * 255.0);
        if (c > 255)
            c = 255;
        pv->color = (r3d_hw2d_alpha << 24) | (c << 16) | (c << 8) | c;
        pv->u = ((g2s_point *)&vp[i]->grp)->u;
        pv->v = ((g2s_point *)&vp[i]->grp)->v;
    }
    g_pHW2D->DrawPoly(hw2d_bm, hw2d_verts, n, hw2d_flags() | kHW2DWrap);
    return 0;
}

static int hw2d_rgb_tmap_poly(int n, r3s_phandle *vp)
{
    int i;

    for (i = 0; i < n; ++i) {
        sHW2DVertex *pv = &hw2d_verts[i];
        g2s_point *p;
        uint cr, cg, cb;
        HW2D_SET_XYZ(pv, vp[i]);
        p = (g2s_point *)&vp[i]->grp;
        cr = (uint)(p->r * 255.0);
        if (cr > 255)
            cr = 255;
        cg = (uint)(p->g * 255.0);
        if (cg > 255)
            cg = 255;
        cb = (uint)(p->b * 255.0);
        if (cb > 255)
            cb = 255;
        pv->color = (r3d_hw2d_alpha << 24) | (cr << 16) | (cg << 8) | cb;
        pv->u = ((g2s_point *)&vp[i]->grp)->u;
        pv->v = ((g2s_point *)&vp[i]->grp)->v;
    }
    g_pHW2D->DrawPoly(hw2d_bm, hw2d_verts, n, hw2d_flags() | kHW2DWrap);
    return 0;
}

static int hw2d_rgba_tmap_poly(int n, r3s_phandle *vp)
{
    int i;

    for (i = 0; i < n; ++i) {
        sHW2DVertex *pv = &hw2d_verts[i];
        g2s_point *p;
        uint cr, cg, cb, ca;
        HW2D_SET_XYZ(pv, vp[i]);
        p = (g2s_point *)&vp[i]->grp;
        cr = (uint)(p->r * 255.0);
        if (cr > 255)
            cr = 255;
        cg = (uint)(p->g * 255.0);
        if (cg > 255)
            cg = 255;
        cb = (uint)(p->b * 255.0);
        if (cb > 255)
            cb = 255;
        ca = (uint)(p->a * 255.0);
        if (ca > 255)
            ca = 255;
        pv->color = (ca << 24) | (cr << 16) | (cg << 8) | cb;
        pv->u = ((g2s_point *)&vp[i]->grp)->u;
        pv->v = ((g2s_point *)&vp[i]->grp)->v;
    }
    g_pHW2D->DrawPoly(hw2d_bm, hw2d_verts, n, hw2d_flags() | kHW2DWrap);
    return 0;
}

static void hw2d_flat_setup(r3s_texture tm)
{
    hw2d_poly_func = hw2d_flat_poly;
}

static void hw2d_gouraud_setup(r3s_texture tm)
{
    hw2d_poly_func = hw2d_gouraud_poly;
}

static void hw2d_rgb_setup(r3s_texture tm)
{
    hw2d_poly_func = hw2d_rgb_poly;
}

static void hw2d_rgba_setup(r3s_texture tm)
{
    hw2d_poly_func = hw2d_rgba_poly;
}

static void hw2d_tmap_setup(r3s_texture tm)
{
    hw2d_bm = tm;
    hw2d_poly_func = hw2d_tmap_poly;
}

static void hw2d_lit_tmap_setup(r3s_texture tm)
{
    hw2d_bm = tm;
    hw2d_poly_func = hw2d_lit_tmap_poly;
}

static void hw2d_rgb_tmap_setup(r3s_texture tm)
{
    hw2d_bm = tm;
    hw2d_poly_func = hw2d_rgb_tmap_poly;
}

static void hw2d_rgba_tmap_setup(r3s_texture tm)
{
    hw2d_bm = tm;
    hw2d_poly_func = hw2d_rgba_tmap_poly;
}

static poly_setup_func poly_hw2d_setup_funcs[] =
{
   // 0
   hw2d_flat_setup,          //      solid unlit
   hw2d_flat_setup,          //      solid unlit clipped
   hw2d_gouraud_setup,       //      solid gouraud
   hw2d_gouraud_setup,       //      solid gouraud clipped
   hw2d_rgb_setup,           //      solid rgb gouraud
   hw2d_rgb_setup,           //      solid rgb gouraud clipped
   hw2d_rgba_setup,          //      solid rgba gouraud
   hw2d_rgba_setup,          //      solid rgba gouraud clipped
   hw2d_rgba_setup,          //      solid rgba fog gouraud
   hw2d_rgba_setup,          //      solid rgba fog gouraud clipped
   hw2d_rgba_setup,          //      solid diffuse specular
   hw2d_rgba_setup,          //      solid diffuse specular clipped

   // 12
   hw2d_flat_setup,          //      transluc unlit
   hw2d_flat_setup,          //      transluc unlit clipped
   hw2d_flat_setup,          //      transluc gouraud
   hw2d_flat_setup,          //      transluc gouraud clipped
   hw2d_flat_setup,          //      transluc rgb gouraud
   hw2d_flat_setup,          //      transluc rgb gouraud clipped
   hw2d_flat_setup,          //      transluc rgba gouraud
   hw2d_flat_setup,          //      transluc rgba gouraud clipped
   hw2d_flat_setup,          //      transluc rgba fog gouraud
   hw2d_flat_setup,          //      transluc rgba fog gouraud clipped
   hw2d_flat_setup,          //      transluc diffuse specular
   hw2d_flat_setup,          //      transluc diffuse specular clipped

   // 24
   hw2d_tmap_setup,          //      texture unlit
   hw2d_tmap_setup,          //      texture unlit clipped
   hw2d_lit_tmap_setup,      //      texture gouraud
   hw2d_lit_tmap_setup,      //      texture gouraud clipped
   hw2d_rgb_tmap_setup,      //      texture rgb gouraud
   hw2d_rgb_tmap_setup,      //      texture rgb gouraud clipped
   hw2d_rgba_tmap_setup,     //      texture rgba gouraud
   hw2d_rgba_tmap_setup,     //      texture rgba gouraud clipped
   hw2d_rgba_tmap_setup,     //      texture rgba fog gouraud
   hw2d_rgba_tmap_setup,     //      texture rgba fog gouraud clipped
   hw2d_rgba_tmap_setup,     //      texture diffuse specular
   hw2d_rgba_tmap_setup,     //      texture diffuse specular clipped

   // 36
   hw2d_tmap_setup,          //      linear unlit
   hw2d_tmap_setup,          //      linear unlit clipped
   hw2d_lit_tmap_setup,      //      linear gouraud
   hw2d_lit_tmap_setup,      //      linear gouraud clipped
   hw2d_rgb_tmap_setup,      //      linear rgb gouraud
   hw2d_rgb_tmap_setup,      //      linear rgb gouraud clipped
   hw2d_rgba_tmap_setup,     //      linear rgba gouraud
   hw2d_rgba_tmap_setup,     //      linear rgba gouraud clipped
   hw2d_rgba_tmap_setup,     //      linear rgba fog gouraud
   hw2d_rgba_tmap_setup,     //      linear rgba fog gouraud clipped
   hw2d_rgba_tmap_setup,     //      linear diffuse specular
   hw2d_rgba_tmap_setup      //      linear diffuse specular clipped
};

static int hw2d_convert(int n, r3s_phandle *vp)
{
    uchar *hacked_bits;
    int ret;

    if ((r3d_poly_flags & R3_PL_TEXTURE_MASK) && r3d_bm) {
        hacked_bits = r3d_bm->bits;
        if ((r3d_tmgr != NULL) && (r3d_bm->flags & BMF_LOADED))
            r3d_tmgr->restore_bits(r3d_bm);
    }

    if (r3d_do_setup) {
        r3_2d_poly_setup_func(r3d_bm);
        r3d_do_setup = FALSE;
    }
    ret = hw2d_poly_func(n, vp);

    if ((r3d_poly_flags & R3_PL_TEXTURE_MASK) && r3d_bm)
        r3d_bm->bits = hacked_bits;

    return ret;
}

static int hw2d_convert_indexed(int n, r3s_phandle *vp, struct r3ixs_info *info)
{
    return hw2d_convert(n, vp);
}

static int do_hw2d_line(r3s_phandle p0, r3s_phandle p1)
{
    sHW2DVertex v[4];
    D3DCOLOR color = hw2d_get_color16();
    fix left = grd_fix_clip.left;
    fix right = grd_fix_clip.right;
    fix top = grd_fix_clip.top;
    fix bot = grd_fix_clip.bot;
    fix dx, dy, x;
    float x0, y0, x1, y1;

    if (bot - top < 0x10000 || right - left < 0x10000)
        return CLIP_ALL;

    dx = p1->grp.sx - p0->grp.sx;
    dy = p1->grp.sy - p0->grp.sy;
    if (dx < 0)
        dx = -dx;
    if (dy < 0)
        dy = -dy;
    if (dx < dy) {
        right -= 0x8000;
        left += 0x8000;
        if (p0->grp.sy > p1->grp.sy) {
            r3s_phandle t = p0;
            p0 = p1;
            p1 = t;
        }
    } else {
        bot -= 0x8000;
        top += 0x8000;
        if (p0->grp.sx > p1->grp.sx) {
            r3s_phandle t = p0;
            p0 = p1;
            p1 = t;
        }
    }

    x = p0->grp.sx + 0x8000;
    if (x < left) x = left; else if (x > right) x = right;
    x0 = x * (1.0 / 65536.0);
    x = p0->grp.sy + 0x8000;
    if (x < top) x = top; else if (x > bot) x = bot;
    y0 = x * (1.0 / 65536.0);
    x = p1->grp.sx + 0x8000;
    if (x < left) x = left; else if (x > right) x = right;
    x1 = x * (1.0 / 65536.0);
    x = p1->grp.sy + 0x8000;
    if (x < top) x = top; else if (x > bot) x = bot;
    y1 = x * (1.0 / 65536.0);

    if (dx < dy) {
        v[0].z = (float)(r3d_hw2d_z1 - p0->grp.w * r3d_hw2d_z2);
        if (v[0].z >= 1.0)
            v[0].z = g_fMaxZ;
        else if (v[0].z < 0.0)
            v[0].z = 0.0;
        v[0].rhw = p0->grp.w;
        v[1].z = v[0].z;
        v[1].rhw = v[0].rhw;
        v[2].z = (float)(r3d_hw2d_z1 - p1->grp.w * r3d_hw2d_z2);
        if (v[2].z >= 1.0)
            v[2].z = g_fMaxZ;
        else if (v[2].z < 0.0)
            v[2].z = 0.0;
        v[2].rhw = p1->grp.w;
        v[3].z = v[2].z;
        v[3].rhw = v[2].rhw;
        v[0].x = x0 - 0.5; v[0].y = y0;
        v[1].x = x0 + 0.5; v[1].y = y0;
        v[2].x = x1 + 0.5; v[2].y = y1;
        v[3].x = x1 - 0.5; v[3].y = y1;
    } else {
        v[0].z = (float)(r3d_hw2d_z1 - p0->grp.w * r3d_hw2d_z2);
        if (v[0].z >= 1.0)
            v[0].z = g_fMaxZ;
        else if (v[0].z < 0.0)
            v[0].z = 0.0;
        v[0].rhw = p0->grp.w;
        v[1].z = v[0].z;
        v[1].rhw = v[0].rhw;
        v[2].z = (float)(r3d_hw2d_z1 - p1->grp.w * r3d_hw2d_z2);
        if (v[2].z >= 1.0)
            v[2].z = g_fMaxZ;
        else if (v[2].z < 0.0)
            v[2].z = 0.0;
        v[2].rhw = p1->grp.w;
        v[3].z = v[2].z;
        v[3].rhw = v[2].rhw;
        v[0].x = x0; v[0].y = y0 + 0.5;
        v[1].x = x0; v[1].y = y0 - 0.5;
        v[2].x = x1; v[2].y = y1 - 0.5;
        v[3].x = x1; v[3].y = y1 + 0.5;
    }
    v[0].color = v[1].color = v[2].color = v[3].color = color;
    g_pHW2D->DrawPoly(NULL, v, 4, hw2d_flags());
    return 0;
}

extern "C" int r3_hw2d_line(grs_point *p0, grs_point *p1)
{
    r3s_point a, b;
    a.p.z = 1.0;
    a.grp.sx = p0->sx;
    a.grp.sy = p0->sy;
    a.grp.w = 1.0;
    b.p.z = 1.0;
    b.grp.sx = p1->sx;
    b.grp.sy = p1->sy;
    b.grp.w = 1.0;
    return do_hw2d_line(&a, &b);
}

extern "C" int do_hw2d_point(r3s_phandle p)
{
    sHW2DVertex v;
    fix x, y;
    float z;
    D3DCOLOR color = hw2d_get_color16();
    double z1 = r3d_hw2d_z1;

    r3d_hw2d_z1 += r3d_hw2d_zbias;
    x = p->grp.sx + 0x8000;
    y = p->grp.sy + 0x8000;
    if (x > grd_fix_clip.right)
        x = grd_fix_clip.right;
    if (x < grd_fix_clip.left)
        x = grd_fix_clip.left;
    if (y > grd_fix_clip.bot)
        y = grd_fix_clip.bot;
    if (y < grd_fix_clip.top)
        y = grd_fix_clip.top;
    v.x = x * (1.0 / 65536.0);
    v.y = y * (1.0 / 65536.0);
    v.z = (float)(r3d_hw2d_z1 - p->grp.w * r3d_hw2d_z2);
    if (v.z >= 1.0)
        v.z = g_fMaxZ;
    else if (v.z < 0.0)
        v.z = 0.0;
    v.rhw = p->grp.w;
    v.color = color;
    r3d_hw2d_z1 = z1;
    g_pHW2D->DrawPoly(NULL, &v, 1, hw2d_flags());
    return 0;
}

#define HW2D_LIGHT_Z(pv, p)                                          \
{                                                                    \
    float z = (float)(r3d_hw2d_z1 - (p)->grp.w * r3d_hw2d_z2);       \
    (pv)->z = z;                                                     \
    if (z >= 1.0)                                                    \
        (pv)->z = g_fMaxZ;                                           \
    else if (z < 0.0)                                                \
        (pv)->z = 0.0;                                               \
    (pv)->rhw = (p)->grp.w;                                          \
}

extern "C" int r3_hw2d_mt_poly(int n, r3s_phandle *vp, LGD3D_tex_coord *uvs, grs_bitmap *bm, grs_bitmap *bm2, uint mtOp)
{
    sHW2DVertex2 *verts = (sHW2DVertex2 *)hw2d_verts;
    grs_canvas *canvas = grd_canvas;
    D3DCOLOR color = (r3d_hw2d_alpha << 24) | 0xffffff;
    float *uv = (float *)uvs;
    int i;

    for (i = 0; i < n; i++) {
        sHW2DVertex2 *pv = &verts[i];
        r3s_point *pt = vp[i];
        fix x = pt->grp.sx + 0x8000;
        fix y = pt->grp.sy + 0x8000;
        float z;
        if (x > canvas->gc.clip.f.right)
            x = canvas->gc.clip.f.right;
        if (x < canvas->gc.clip.f.left)
            x = canvas->gc.clip.f.left;
        if (y > canvas->gc.clip.f.bot)
            y = canvas->gc.clip.f.bot;
        if (y < canvas->gc.clip.f.top)
            y = canvas->gc.clip.f.top;
        pv->x = x * (1.0 / 65536.0);
        pv->y = y * (1.0 / 65536.0);
        z = (float)(r3d_hw2d_z1 - pt->grp.w * r3d_hw2d_z2);
        pv->z = z;
        if (z >= 1.0)
            pv->z = g_fMaxZ;
        else if (z < 0.0)
            pv->z = 0.0;
        pv->rhw = pt->grp.w;
        pv->color = color;
        pv->u0 = vp[i]->grp.u;
        pv->v0 = vp[i]->grp.v;
        pv->u1 = *uv++;
        pv->v1 = *uv++;
    }
    g_pHW2D->DrawPolyMT(bm, bm2, verts, n, mtOp, (r3d_hw2d_blend ? FILL_BLEND : canvas->gc.fill_type) | kHW2DWrap);
    return 0;
}

extern "C" void r3_hw2d_hack_light(r3s_point *p, float r, int alpha, grs_bitmap *bm, float angle)
{
    float clip_left = fix_float(grd_canvas->gc.clip.f.left);
    float clip_right = fix_float(grd_canvas->gc.clip.f.right);
    float clip_top = fix_float(grd_canvas->gc.clip.f.top);
    float clip_bot = fix_float(grd_canvas->gc.clip.f.bot);
    float x = fix_float(p->grp.sx);
    float y = fix_float(p->grp.sy);
    float x_right, x_left, y_top, y_bot;
    float u0, v0, u1, v1, u2, v2, u3, v3;
    sHW2DVertex vl[4];
    D3DCOLOR c;

    if ((x + r < clip_left) || (x - r > clip_right) || (y + r < clip_top) || (y - r > clip_bot))
        return;

    c = (hw2d_get_color() & 0xffffff) | (alpha << 24);

    x_right = x + r;
    x_left = x - r;
    y_bot = y + r;
    y_top = y - r;

    float u_left = 0, u_right = 1.0;
    float v_top = 0, v_bot = 1.0;

    if (angle == 0.0) {
        if (x_left < clip_left) {
            u_left = (clip_left - x_left) / (2 * r);
            x_left = clip_left;
        }
        if (x_right > clip_right) {
            u_right = u_left + (1.0 - u_left) * (clip_right - x_left) / (x_right - x_left);
            x_right = clip_right;
        }
        if (y_top < clip_top) {
            v_top = (clip_top - y_top) / (2 * r);
            y_top = clip_top;
        }
        if (y_bot > clip_bot) {
            v_bot = v_top + (1.0 - v_top) * (clip_bot - y_top) / (y_bot - y_top);
            y_bot = clip_bot;
        }
        u0 = u_left;  v0 = v_top;
        u1 = u_right; v1 = v_top;
        u2 = u_right; v2 = v_bot;
        u3 = u_left;  v3 = v_bot;
    } else {
        float s = sin((double)angle);
        float co = cos((double)angle);
        float h = 0.5;
        float m = 0 - h;
        float t;

        u0 = co * m - s * m + h;
        v0 = s * m + co * m + h;
        u1 = co * h - s * m + h;
        v1 = s * h + co * m + h;
        u2 = co * h - s * h + h;
        v2 = s * h + co * h + h;
        u3 = co * m - s * h + h;
        v3 = s * m + co * h + h;

        if (x_left < clip_left) {
            t = (clip_left - x_left) / (r + r);
            u0 = u0 + t * (u1 - u0);
            v0 = v0 + t * (v1 - v0);
            u3 = u3 + t * (u2 - u3);
            v3 = v3 + t * (v2 - v3);
            x_left = clip_left;
        }
        if (x_right > clip_right) {
            t = (clip_right - x_left) / (x_right - x_left);
            u1 = u0 + t * (u1 - u0);
            v1 = v0 + t * (v1 - v0);
            u2 = u3 + t * (u2 - u3);
            v2 = v3 + t * (v2 - v3);
            x_right = clip_right;
        }
        if (y_top < clip_top) {
            t = (clip_top - y_top) / (r + r);
            u0 = u0 + t * (u3 - u0);
            v0 = v0 + t * (v3 - v0);
            u1 = u1 + t * (u2 - u1);
            v1 = v1 + t * (v2 - v1);
            y_top = clip_top;
        }
        if (y_bot > clip_bot) {
            t = (clip_bot - y_top) / (y_bot - y_top);
            u3 = u0 + t * (u3 - u0);
            v3 = v0 + t * (v3 - v0);
            u2 = u1 + t * (u2 - u1);
            v2 = v1 + t * (v2 - v1);
            y_bot = clip_bot;
        }
    }

    vl[0].x = x_left;
    vl[0].y = y_top;
    HW2D_LIGHT_Z(&vl[0], p);
    vl[0].color = c;
    vl[0].u = u0;
    vl[0].v = v0;
    vl[1].x = x_right;
    vl[1].y = y_top;
    HW2D_LIGHT_Z(&vl[1], p);
    vl[1].color = c;
    vl[1].u = u1;
    vl[1].v = v1;
    vl[2].x = x_right;
    vl[2].y = y_bot;
    HW2D_LIGHT_Z(&vl[2], p);
    vl[2].color = c;
    vl[2].u = u2;
    vl[2].v = v2;
    vl[3].x = x_left;
    vl[3].y = y_bot;
    HW2D_LIGHT_Z(&vl[3], p);
    vl[3].color = c;
    vl[3].u = u3;
    vl[3].v = v3;

    g_pHW2D->DrawPoly(bm, vl, 4, FILL_BLEND);
}

extern "C" float r3_hw2d_get_alpha(void)
{
    return (r3d_hw2d_alpha >= 255) ? 1.0 : (float)r3d_hw2d_alpha / 255.0;
}

extern "C" void r3_hw2d_update_alpha(void)
{
    if ((int)r3d_hw2d_alpha < 0)
        r3d_hw2d_alpha = 0;
    r3d_hw2d_blend = r3d_hw2d_alpha < 255;
}

extern "C" void r3_hw2d_set_alpha(float alpha)
{
    r3d_hw2d_alpha = alpha * 255.0;
    if ((int)r3d_hw2d_alpha > 255)
        r3d_hw2d_alpha = 255;
    else if ((int)r3d_hw2d_alpha < 0)
        r3d_hw2d_alpha = 0;
    r3d_hw2d_blend = r3d_hw2d_alpha < 255;
}

extern "C" void r3_hw2d_reset_alpha(void)
{
    r3d_hw2d_alpha = 255;
    r3d_hw2d_blend = FALSE;
}

extern "C" void r3_hw2d_push_zbias_i(int nZBias)
{
    if (hw2d_zbias_depth < 8) {
        r3d_hw2d_zbias = nZBias * -128.0 / 16777215.0;
        hw2d_zbias_stack[hw2d_zbias_depth++] = g_pHW2D->SetZBias(r3d_hw2d_zbias);
    }
}

extern "C" void r3_hw2d_pop_zbias(void)
{
    if (hw2d_zbias_depth > 0) {
        r3d_hw2d_zbias = hw2d_zbias_stack[--hw2d_zbias_depth];
        g_pHW2D->SetZBias(r3d_hw2d_zbias);
    }
}

extern "C" void r3_use_hw2d(void)
{
    r3_setup_prim_funcs(poly_hw2d_setup_funcs, hw2d_convert,
        hw2d_convert_indexed,
        do_hw2d_line, do_hw2d_point);
    r3d_using_lgd3d = FALSE;
    r3d_using_g2 = TRUE;
    r3_set_prim();
}

#include <lgd3d.h>
#include <md.h>

extern "C"
{

extern void (*g_fp_md_set_alpha_data)(int, float);
extern void (*g_fp_md_unset_alpha_data)(void);
extern void (*g_fp_md_set_mdf_pgon_cback)(void);
extern void (*g_fp_md_begin_alpha)(void);
extern void (*g_fp_md_end_alpha)(void);
extern mdf_pgon_cback pgon_callback;

extern void r3_hw2d_set_alpha(float alpha);
extern float r3_hw2d_get_alpha(void);
extern void r3_hw2d_reset_alpha(void);

static float fBaseAlpha = 1.0;
static int bAlphaWasOn;
static int nBlendWasOn;

static void md_lgd3d_set_alpha_data(int on, float alpha);
static void md_lgd3d_unset_alpha_data(void);
static void md_lgd3d_set_mdf_pgon_cback(void);
static void md_lgd3d_begin_alpha(void);
static void md_lgd3d_end_alpha(void);

static void md_hw2d_set_alpha_data(int on, float alpha);
static void md_hw2d_unset_alpha_data(void);
static void md_hw2d_begin_alpha(void);
static void md_hw2d_end_alpha(void);

void md_use_lgd3d(void)
{
    g_fp_md_set_alpha_data = md_lgd3d_set_alpha_data;
    g_fp_md_unset_alpha_data = md_lgd3d_unset_alpha_data;
    g_fp_md_set_mdf_pgon_cback = md_lgd3d_set_mdf_pgon_cback;
    g_fp_md_begin_alpha = md_lgd3d_begin_alpha;
    g_fp_md_end_alpha = md_lgd3d_end_alpha;
}

void md_use_hw2d(void)
{
    g_fp_md_set_alpha_data = md_hw2d_set_alpha_data;
    g_fp_md_unset_alpha_data = md_hw2d_unset_alpha_data;
    g_fp_md_set_mdf_pgon_cback = md_lgd3d_set_mdf_pgon_cback;
    g_fp_md_begin_alpha = md_hw2d_begin_alpha;
    g_fp_md_end_alpha = md_hw2d_end_alpha;
}

static void md_lgd3d_begin_alpha(void)
{
    nBlendWasOn = lgd3d_is_alpha_blending_on();
    fBaseAlpha = lgd3d_get_alpha();
}

static void md_lgd3d_end_alpha(void)
{
    lgd3d_set_alpha(1.0f);
    lgd3d_set_blend(nBlendWasOn);
    bAlphaWasOn = FALSE;
}

static void md_lgd3d_set_alpha_data(int on, float alpha)
{
    if (on)
    {
        bAlphaWasOn = TRUE;
        lgd3d_set_alpha(fBaseAlpha * alpha);
        lgd3d_set_blend(TRUE);
    }
    else if (bAlphaWasOn)
    {
        bAlphaWasOn = FALSE;
        lgd3d_set_alpha(fBaseAlpha);
        lgd3d_set_blend(nBlendWasOn);
    }
}

static void md_lgd3d_unset_alpha_data(void)
{
    if (bAlphaWasOn)
    {
        lgd3d_set_alpha(fBaseAlpha);
        lgd3d_set_blend(nBlendWasOn);
    }
}

static void md_hw2d_begin_alpha(void)
{
    fBaseAlpha = r3_hw2d_get_alpha();
}

static void md_hw2d_end_alpha(void)
{
    r3_hw2d_reset_alpha();
    bAlphaWasOn = FALSE;
}

static void md_hw2d_set_alpha_data(int on, float alpha)
{
    if (on)
    {
        bAlphaWasOn = on;
        r3_hw2d_set_alpha(fBaseAlpha * alpha);
    }
    else if (bAlphaWasOn)
    {
        bAlphaWasOn = FALSE;
        r3_hw2d_set_alpha(fBaseAlpha);
    }
}

static void md_hw2d_unset_alpha_data(void)
{
    if (bAlphaWasOn)
        r3_hw2d_set_alpha(fBaseAlpha);
}

static void md_lgd3d_set_mdf_pgon_cback(void)
{
    pgon_callback = md_render_pgon;
}

}

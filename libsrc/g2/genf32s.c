#include <tmapd.h>
#include <ilfunc.h>
#include <scale.h>
#include <scshell.h>

extern void gen_flat32_il(int x, int xf, fix u, fix v);

int gen_flat32_scale(grs_bitmap *bm, int x, int y, int w, int h)
{
   g2s_poly_params p;

   p.bm = bm;
   p.y = 0;
   p.dy = 1;
   p.pix_func = gd_upix32_expose(0, 0, 0);
   p.inner_loop = gen_flat32_il;

   return scale_cshell(x, y, w, h, &p);
}

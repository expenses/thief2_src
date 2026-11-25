#ifndef __HW2DPIX_H
#define __HW2DPIX_H

#ifdef __cplusplus
extern "C" {
#endif

extern void hw2d_norm_upix32();
extern void hw2d_clut_upix32();
extern void hw2d_solid_upix32();
extern void hw2d_upix32_expose();
extern void hw2d_upix32();
extern void hw2d_ugpix16();
extern void hw2d_norm_upix16();
extern void hw2d_clut_upix16();
extern void hw2d_ugpix16_expose();
extern void hw2d_upix16_expose();
extern void hw2d_upix16();
extern void hw2d_ugpix8();
extern void hw2d_norm_upix8();
extern void hw2d_clut_upix8();
extern void hw2d_solid_upix8();
extern void hw2d_ugpix8_expose();
extern void hw2d_upix8_expose();
extern void hw2d_upix8();
extern void hw2d_norm_uhline();
extern void hw2d_clut_uhline();
extern void hw2d_solid_uhline();
extern void hw2d_norm_uvline();
extern void hw2d_clut_uvline();
extern void hw2d_solid_uvline();
extern void hw2d_uhline_expose();
extern void hw2d_uvline_expose();
extern void hw2d_uhline();
extern void hw2d_uvline();
extern void hw2d_ubitmap();
extern void hw2d_ubitmap_expose();
extern void hw2d_font_ubitmap();

#ifdef __cplusplus
};
#endif
#endif

/*
 * $Source: x:/prj/tech/libsrc/dev2d/RCS/mode.c $
 * $Revision: 1.3 $
 * $Author: TOML $
 * $Date: 1996/11/18 12:38:24 $
 *
 * Mode information tables.
 *
 * This file is part of the 2d library.
 *
 */

#include <windows.h>
#include <grs.h>
#include <mode.h>
#include <config.h>
#include <lglog.h>
#include <stdio.h>
#include <math.h>
#include <fix.h>

grs_mode_info grd_mode_info[GRD_MODES] = {
   { GRM_320x200x8,   0x13,  320,  200,  8, 1, 0 },
   { GRM_320x200x8X,    -1,  320,  200,  8, 1, 0 },
   { GRM_320x400x8,     -1,  320,  400,  8, 1, 0 },
   { GRM_320x240x8,     -1,  320,  240,  8, 1, 0 },
   { GRM_320x480x8,     -1,  320,  480,  8, 1, 0 },

// Next come the variable vesa modes.  We do not know in advance what
// the mode numbers are going to be.

   { GRM_640x350x4,    0x0,  640,  350,  4, 0, 0 },
   { GRM_640x400x4,    0x0,  640,  400,  4, 0, 0 },
   { GRM_640x480x4,    0x0,  640,  480,  4, 0, 0 },
   { GRM_800x600x4,    0x0,  800,  600,  4, 0, 0 },
   { GRM_1024x768x4,   0x0, 1024,  768,  4, 0, 0 },
   { GRM_1280x1024x4,  0x0, 1280, 1024,  4, 0, 0 },
   { GRM_1600x1200x4,  0x0, 1600, 1200,  4, 0, 0 },

   { GRM_320x200x8S,   0x0,  320,  200,  8, 1, 0 },
   { GRM_320x240x8S,   0x0,  320,  240,  8, 1, 0 },
   { GRM_320x400x8S,   0x0,  320,  400,  8, 1, 0 },
   { GRM_360x200x8,    0x0,  360,  200,  8, 1, 0 },
   { GRM_360x240x8,    0x0,  360,  240,  8, 1, 0 },
   { GRM_360x400x8,    0x0,  360,  400,  8, 1, 0 },
   { GRM_640x350x8,    0x0,  640,  350,  8, 1, 0 },
   { GRM_640x400x8,    0x0,  640,  400,  8, 1, 0 },
   { GRM_640x480x8,    0x0,  640,  480,  8, 1, 0 },
   { GRM_800x600x8,    0x0,  800,  600,  8, 1, 0 },
   { GRM_1024x768x8,   0x0, 1024,  768,  8, 1, 0 },
   { GRM_1280x1024x8,  0x0, 1280, 1024,  8, 1, 0 },
   { GRM_1600x1200x8,  0x0, 1600, 1200,  8, 1, 0 },

   { GRM_320x200x15,   0x0,  320,  200, 15, 1, 0 },
   { GRM_320x240x15,   0x0,  320,  240, 15, 1, 0 },
   { GRM_320x400x15,   0x0,  320,  400, 15, 1, 0 },
   { GRM_360x200x15,   0x0,  360,  200, 15, 1, 0 },
   { GRM_360x240x15,   0x0,  360,  240, 15, 1, 0 },
   { GRM_360x400x15,   0x0,  360,  400, 15, 1, 0 },
   { GRM_640x350x15,   0x0,  640,  350, 15, 1, 0 },
   { GRM_640x400x15,   0x0,  640,  400, 15, 1, 0 },
   { GRM_640x480x15,   0x0,  640,  480, 15, 1, 0 },
   { GRM_800x600x15,   0x0,  800,  600, 15, 1, 0 },
   { GRM_1024x768x15,  0x0, 1024,  768, 15, 1, 0 },
   { GRM_1280x1024x15, 0x0, 1280, 1024, 15, 1, 0 },
   { GRM_1600x1200x15, 0x0, 1600, 1200, 15, 1, 0 },

   { GRM_320x200x16,   0x0,  320,  200, 16, 1, 0 },
   { GRM_320x240x16,   0x0,  320,  240, 16, 1, 0 },
   { GRM_320x400x16,   0x0,  320,  400, 16, 1, 0 },
   { GRM_360x200x16,   0x0,  360,  200, 16, 1, 0 },
   { GRM_360x240x16,   0x0,  360,  240, 16, 1, 0 },
   { GRM_360x400x16,   0x0,  360,  400, 16, 1, 0 },
   { GRM_640x350x16,   0x0,  640,  350, 16, 1, 0 },
   { GRM_640x400x16,   0x0,  640,  400, 16, 1, 0 },
   { GRM_640x480x16,   0x0,  640,  480, 16, 1, 0 },
   { GRM_800x600x16,   0x0,  800,  600, 16, 1, 0 },
   { GRM_1024x768x16,  0x0, 1024,  768, 16, 1, 0 },
   { GRM_1280x1024x16, 0x0, 1280, 1024, 16, 1, 0 },
   { GRM_1600x1200x16, 0x0, 1600, 1200, 16, 1, 0 },

   { GRM_320x200x24,   0x0,  320,  200, 24, 0, 0 },
   { GRM_320x240x24,   0x0,  320,  240, 24, 0, 0 },
   { GRM_320x400x24,   0x0,  320,  400, 24, 0, 0 },
   { GRM_360x200x24,   0x0,  360,  200, 24, 0, 0 },
   { GRM_360x240x24,   0x0,  360,  240, 24, 0, 0 },
   { GRM_360x400x24,   0x0,  360,  400, 24, 0, 0 },
   { GRM_640x350x24,   0x0,  640,  350, 24, 0, 0 },
   { GRM_640x400x24,   0x0,  640,  400, 24, 0, 0 },
   { GRM_640x480x24,   0x0,  640,  480, 24, 0, 0 },
   { GRM_800x600x24,   0x0,  800,  600, 24, 0, 0 },
   { GRM_1024x768x24,  0x0, 1024,  768, 24, 0, 0 },
   { GRM_1280x1024x24, 0x0, 1280, 1024, 24, 0, 0 },
   { GRM_1600x1200x24, 0x0, 1600, 1200, 24, 0, 0 },

   { GRM_320x200x32,   0x0,  320,  200, 32, 0, 0 },
   { GRM_320x240x32,   0x0,  320,  240, 32, 0, 0 },
   { GRM_320x400x32,   0x0,  320,  400, 32, 0, 0 },
   { GRM_360x200x32,   0x0,  360,  200, 32, 0, 0 },
   { GRM_360x240x32,   0x0,  360,  240, 32, 0, 0 },
   { GRM_360x400x32,   0x0,  360,  400, 32, 0, 0 },
   { GRM_640x350x32,   0x0,  640,  350, 32, 0, 0 },
   { GRM_640x400x32,   0x0,  640,  400, 32, 0, 0 },
   { GRM_640x480x32,   0x0,  640,  480, 32, 0, 0 },
   { GRM_800x600x32,   0x0,  800,  600, 32, 0, 0 },
   { GRM_1024x768x32,  0x0, 1024,  768, 32, 0, 0 },
   { GRM_1280x1024x32, 0x0, 1280, 1024, 32, 0, 0 },
   { GRM_1600x1200x32, 0x0, 1600, 1200, 32, 0, 0 },

   { GRM_400x300x8,    0x0,  400,  300,  8, 1, 0 },
   { GRM_512x384x8,    0x0,  512,  384,  8, 1, 0 },
   { GRM_400x300x15,   0x0,  400,  300, 15, 1, 0 },
   { GRM_512x384x15,   0x0,  512,  384, 15, 1, 0 },
   { GRM_400x300x16,   0x0,  400,  300, 16, 1, 0 },
   { GRM_512x384x16,   0x0,  512,  384, 16, 1, 0 },
   { GRM_400x300x24,   0x0,  400,  300, 24, 0, 0 },
   { GRM_512x384x24,   0x0,  512,  384, 24, 0, 0 },
   { GRM_400x300x32,   0x0,  400,  300, 32, 0, 0 },
   { GRM_512x384x32,   0x0,  512,  384, 32, 0, 0 },
   { GRM_720x480x16, 0x0, 720, 480, 16, 1, 0 },
   { GRM_848x480x16, 0x0, 848, 480, 16, GRM_IS_WIDE|1, 0 },
   { GRM_720x576x16, 0x0, 720, 576, 16, 1, 0 },
   { GRM_1024x576x16, 0x0, 1024, 576, 16, GRM_IS_WIDE|1, 0 },
   { GRM_1024x600x16, 0x0, 1024, 600, 16, GRM_IS_WIDE|1, 0 },
   { GRM_1152x864x16, 0x0, 1152, 864, 16, 1, 0 },
   { GRM_1280x720x16, 0x0, 1280, 720, 16, GRM_IS_WIDE|1, 0 },
   { GRM_1280x768x16, 0x0, 1280, 768, 16, GRM_IS_WIDE|1, 1 },
   { GRM_1280x800x16, 0x0, 1280, 800, 16, GRM_IS_WIDE|1, 2 },
   { GRM_1280x960x16, 0x0, 1280, 960, 16, 1, 0 },
   { GRM_1360x768x16, 0x0, 1360, 768, 16, GRM_IS_WIDE|1, 0 },
   { GRM_1366x768x16, 0x0, 1366, 768, 16, GRM_IS_WIDE|1, 0 },
   { GRM_1360x1024x16, 0x0, 1360, 1024, 16, 1, 0 },
   { GRM_1400x1050x16, 0x0, 1400, 1050, 16, 1, 0 },
   { GRM_1440x900x16, 0x0, 1440, 900, 16, GRM_IS_WIDE|1, 2 },
   { GRM_1600x900x16, 0x0, 1600, 900, 16, GRM_IS_WIDE|1, 0 },
   { GRM_1680x1050x16, 0x0, 1680, 1050, 16, GRM_IS_WIDE|1, 2 },
   { GRM_1440x1080x16, 0x0, 1440, 1080, 16, 1, 0 },
   { GRM_1920x1080x16, 0x0, 1920, 1080, 16, GRM_IS_WIDE|1, 0 },
   { GRM_1920x1200x16, 0x0, 1920, 1200, 16, GRM_IS_WIDE|1, 2 },
   { GRM_2048x1152x16, 0x0, 2048, 1152, 16, GRM_IS_WIDE|1, 0 },
   { GRM_1792x1344x16, 0x0, 1792, 1344, 16, 1, 0 },
   { GRM_1856x1392x16, 0x0, 1856, 1392, 16, 1, 0 },
   { GRM_1920x1440x16, 0x0, 1920, 1440, 16, 1, 0 },
   { GRM_2560x1440x16, 0x0, 2560, 1440, 16, GRM_IS_WIDE|1, 0 },
   { GRM_2048x1536x16, 0x0, 2048, 1536, 16, 1, 0 },
   { GRM_2560x1600x16, 0x0, 2560, 1600, 16, GRM_IS_WIDE|1, 2 },
   { GRM_2560x1920x16, 0x0, 2560, 1920, 16, 1, 0 },
   { GRM_2560x2048x16, 0x0, 2560, 2048, 16, 1, 0 },
   { GRM_2560x2100x16, 0x0, 2560, 2100, 16, 1, 0 },
   { GRM_3840x2160x16, 0x0, 3840, 2160, 16, GRM_IS_WIDE|1, 0 },
   { GRM_4096x2304x16, 0x0, 4096, 2304, 16, GRM_IS_WIDE|1, 0 },
   { GRM_3200x2400x16, 0x0, 3200, 2400, 16, 1, 0 },
   { GRM_3840x2400x16, 0x0, 3840, 2400, 16, GRM_IS_WIDE|1, 2 },
   { GRM_4096x3072x16, 0x0, 4096, 3072, 16, 1, 0 },
   { GRM_5120x3200x16, 0x0, 5120, 3200, 16, GRM_IS_WIDE|1, 2 },
   { GRM_720x480x32, 0x0, 720, 480, 32, 1, 0 },
   { GRM_848x480x32, 0x0, 848, 480, 32, GRM_IS_WIDE|1, 0 },
   { GRM_720x576x32, 0x0, 720, 576, 32, 1, 0 },
   { GRM_1024x576x32, 0x0, 1024, 576, 32, GRM_IS_WIDE|1, 0 },
   { GRM_1024x600x32, 0x0, 1024, 600, 32, GRM_IS_WIDE|1, 0 },
   { GRM_1152x864x32, 0x0, 1152, 864, 32, 1, 0 },
   { GRM_1280x720x32, 0x0, 1280, 720, 32, GRM_IS_WIDE|1, 0 },
   { GRM_1280x768x32, 0x0, 1280, 768, 32, GRM_IS_WIDE|1, 1 },
   { GRM_1280x800x32, 0x0, 1280, 800, 32, GRM_IS_WIDE|1, 2 },
   { GRM_1280x960x32, 0x0, 1280, 960, 32, 1, 0 },
   { GRM_1360x768x32, 0x0, 1360, 768, 32, GRM_IS_WIDE|1, 0 },
   { GRM_1366x768x32, 0x0, 1366, 768, 32, GRM_IS_WIDE|1, 0 },
   { GRM_1360x1024x32, 0x0, 1360, 1024, 32, 1, 0 },
   { GRM_1400x1050x32, 0x0, 1400, 1050, 32, 1, 0 },
   { GRM_1440x900x32, 0x0, 1440, 900, 32, GRM_IS_WIDE|1, 2 },
   { GRM_1600x900x32, 0x0, 1600, 900, 32, GRM_IS_WIDE|1, 0 },
   { GRM_1680x1050x32, 0x0, 1680, 1050, 32, GRM_IS_WIDE|1, 2 },
   { GRM_1440x1080x32, 0x0, 1440, 1080, 32, 1, 0 },
   { GRM_1920x1080x32, 0x0, 1920, 1080, 32, GRM_IS_WIDE|1, 0 },
   { GRM_1920x1200x32, 0x0, 1920, 1200, 32, GRM_IS_WIDE|1, 2 },
   { GRM_2048x1152x32, 0x0, 2048, 1152, 32, GRM_IS_WIDE|1, 0 },
   { GRM_1792x1344x32, 0x0, 1792, 1344, 32, 1, 0 },
   { GRM_1856x1392x32, 0x0, 1856, 1392, 32, 1, 0 },
   { GRM_1920x1440x32, 0x0, 1920, 1440, 32, 1, 0 },
   { GRM_2560x1440x32, 0x0, 2560, 1440, 32, GRM_IS_WIDE|1, 0 },
   { GRM_2048x1536x32, 0x0, 2048, 1536, 32, 1, 0 },
   { GRM_2560x1600x32, 0x0, 2560, 1600, 32, GRM_IS_WIDE|1, 2 },
   { GRM_2560x1920x32, 0x0, 2560, 1920, 32, 1, 0 },
   { GRM_2560x2048x32, 0x0, 2560, 2048, 32, 1, 0 },
   { GRM_2560x2100x32, 0x0, 2560, 2100, 32, 1, 0 },
   { GRM_3840x2160x32, 0x0, 3840, 2160, 32, GRM_IS_WIDE|1, 0 },
   { GRM_4096x2304x32, 0x0, 4096, 2304, 32, GRM_IS_WIDE|1, 0 },
   { GRM_3200x2400x32, 0x0, 3200, 2400, 32, 1, 0 },
   { GRM_3840x2400x32, 0x0, 3840, 2400, 32, GRM_IS_WIDE|1, 2 },
   { GRM_4096x3072x32, 0x0, 4096, 3072, 32, 1, 0 },
   { GRM_5120x3200x32, 0x0, 5120, 3200, 32, GRM_IS_WIDE|1, 2 },
   { GRM_USER_0, 0x0, 0, 0, 0, 0, 0 },
   { GRM_USER_1, 0x0, 0, 0, 0, 0, 0 },
   { GRM_USER_2, 0x0, 0, 0, 0, 0, 0 },
   { GRM_USER_3, 0x0, 0, 0, 0, 0, 0 },
   { GRM_USER_4, 0x0, 0, 0, 0, 0, 0 },
   { GRM_USER_5, 0x0, 0, 0, 0, 0, 0 },
   { GRM_USER_6, 0x0, 0, 0, 0, 0, 0 },
   { GRM_USER_7, 0x0, 0, 0, 0, 0, 0 },
};

const char * grd_mode_names[GRD_MODES] = {
   "320x200x8",
   "320x200x8X",
   "320x400x8",
   "320x240x8",
   "320x480x8",
   "640x350x4",
   "640x400x4",
   "640x480x4",
   "800x600x4",
   "1024x768x4",
   "1280x1024x4",
   "1600x1200x4",
   "320x200x8S",
   "320x240x8S",
   "320x400x8S",
   "360x200x8",
   "360x240x8",
   "360x400x8",
   "640x350x8",
   "640x400x8",
   "640x480x8",
   "800x600x8",
   "1024x768x8",
   "1280x1024x8",
   "1600x1200x8",
   "320x200x15",
   "320x240x15",
   "320x400x15",
   "360x200x15",
   "360x240x15",
   "360x400x15",
   "640x350x15",
   "640x400x15",
   "640x480x15",
   "800x600x15",
   "1024x768x15",
   "1280x1024x15",
   "1600x1200x15",
   "320x200x16",
   "320x240x16",
   "320x400x16",
   "360x200x16",
   "360x240x16",
   "360x400x16",
   "640x350x16",
   "640x400x16",
   "640x480x16",
   "800x600x16",
   "1024x768x16",
   "1280x1024x16",
   "1600x1200x16",
   "320x200x24",
   "320x240x24",
   "320x400x24",
   "360x200x24",
   "360x240x24",
   "360x400x24",
   "640x350x24",
   "640x400x24",
   "640x480x24",
   "800x600x24",
   "1024x768x24",
   "1280x1024x24",
   "1600x1200x24",
   "320x200x32",
   "320x240x32",
   "320x400x32",
   "360x200x32",
   "360x240x32",
   "360x400x32",
   "640x350x32",
   "640x400x32",
   "640x480x32",
   "800x600x32",
   "1024x768x32",
   "1280x1024x32",
   "1600x1200x32",
   "400x300x8",
   "512x384x8",
   "400x300x15",
   "512x384x15",
   "400x300x16",
   "512x384x16",
   "400x300x24",
   "512x384x24",
   "400x300x32",
   "512x384x32",
   "720x480x16",
   "848x480x16",
   "720x576x16",
   "1024x576x16",
   "1024x600x16",
   "1152x864x16",
   "1280x720x16",
   "1280x768x16",
   "1280x800x16",
   "1280x960x16",
   "1360x768x16",
   "1366x768x16",
   "1360x1024x16",
   "1400x1050x16",
   "1440x900x16",
   "1600x900x16",
   "1680x1050x16",
   "1440x1080x16",
   "1920x1080x16",
   "1920x1200x16",
   "2048x1152x16",
   "1792x1344x16",
   "1856x1392x16",
   "1920x1440x16",
   "2560x1440x16",
   "2048x1536x16",
   "2560x1600x16",
   "2560x1920x16",
   "2560x2048x16",
   "2560x2100x16",
   "3840x2160x16",
   "4096x2304x16",
   "3200x2400x16",
   "3840x2400x16",
   "4096x3072x16",
   "5120x3200x16",
   "720x480x32",
   "848x480x32",
   "720x576x32",
   "1024x576x32",
   "1024x600x32",
   "1152x864x32",
   "1280x720x32",
   "1280x768x32",
   "1280x800x32",
   "1280x960x32",
   "1360x768x32",
   "1366x768x32",
   "1360x1024x32",
   "1400x1050x32",
   "1440x900x32",
   "1600x900x32",
   "1680x1050x32",
   "1440x1080x32",
   "1920x1080x32",
   "1920x1200x32",
   "2048x1152x32",
   "1792x1344x32",
   "1856x1392x32",
   "1920x1440x32",
   "2560x1440x32",
   "2048x1536x32",
   "2560x1600x32",
   "2560x1920x32",
   "2560x2048x32",
   "2560x2100x32",
   "3840x2160x32",
   "4096x2304x32",
   "3200x2400x32",
   "3840x2400x32",
   "4096x3072x32",
   "5120x3200x32",
   "0x0x0",
   "0x0x0",
   "0x0x0",
   "0x0x0",
   "0x0x0",
   "0x0x0",
   "0x0x0",
   "0x0x0",
};


// Finds the first 2d mode with w,h, and bitdepth. Differs
// from gr_find_mode() in that it doesn't care whether the
// mode is really supported by the current hardware
int gr_mode_from_info(int w, int h, int bitDepth)
{
   int i;
   grs_mode_info *info;

   if (config_is_defined("force_windowed"))
   {
      int desk_w = GetSystemMetrics(SM_CXVIRTUALSCREEN);
      int desk_h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
      if (!desk_w)
         desk_w = GetSystemMetrics(SM_CXSCREEN);
      if (!desk_h)
         desk_h = GetSystemMetrics(SM_CYSCREEN);
      if (w > desk_w || h > desk_h)
      {
         LogMsg5("unsupported windowed mode %d x %d x %d (does not fit on %d x %d desktop)", w, h, bitDepth, desk_w, desk_h);
         return -1;
      }
   }

   for (i = 0, info = grd_mode_info; i < GRD_MODES; i++, info++) {
      if (info->w==w && info->h==h && info->bitDepth==bitDepth)
         return i;
   }
   LogMsg3("unsupported mode %d x %d x %d (not in mode table)", w, h, bitDepth);
   return -1;
}

// Get a human-readable form of the mode name
const char * gr_mode_name(int mode)
{
   if (mode < GRD_MODES)
      return grd_mode_names[mode];
   return "Unknown";
}

enum
{
   GR_ASPECT_16_9,
   GR_ASPECT_15_9,
   GR_ASPECT_16_10,
   GR_ASPECT_185_1,
   GR_ASPECT_239_1,
};

#define GR_ASPECT_CUSTOM        7
#define GR_MAX_CUSTOM_ASPECTS   16
#define GR_NUM_USER_MODES       (GRD_MODES - GRM_USER_0)
#define GR_ASPECT_EPSILON       0.025
#define GR_USER_MODE_MAX_H      4800

typedef struct grs_custom_aspect {
   double aspect;
   fix inv_aspect;
} grs_custom_aspect;

static char gr_user_mode_names[GR_NUM_USER_MODES][16];
static char gr_aspect_name_buf[16];
static grs_custom_aspect gr_custom_aspects[GR_MAX_CUSTOM_ASPECTS];
static uint gr_num_custom_aspects;
static uint gr_num_user_modes;

double gr_mode_aspect(int mode)
{
   if (mode < GRD_MODES && (grd_mode_info[mode].flags & GRM_IS_WIDE))
   {
      switch (grd_mode_info[mode].bankShift)
      {
         case GR_ASPECT_16_9:  return 16.0 / 9.0;
         case GR_ASPECT_15_9:  return 15.0 / 9.0;
         case GR_ASPECT_16_10: return 1.6;
         case GR_ASPECT_185_1: return 1.85;
         case GR_ASPECT_239_1: return 2.39;
      }
      return gr_custom_aspects[grd_mode_info[mode].bankShift - GR_ASPECT_CUSTOM].aspect;
   }
   return 4.0 / 3.0;
}

const char *gr_mode_aspect_name(int mode)
{
   double aspect;
   if (mode < GRD_MODES)
   {
      if (!(grd_mode_info[mode].flags & GRM_IS_WIDE))
         return "4:3";
      switch (grd_mode_info[mode].bankShift)
      {
         case GR_ASPECT_16_9:  return "16:9";
         case GR_ASPECT_15_9:  return "15:9";
         case GR_ASPECT_16_10: return "16:10";
         case GR_ASPECT_185_1: return "1.85:1";
         case GR_ASPECT_239_1: return "2.39:1";
      }
      aspect = gr_mode_aspect(mode);
      if (aspect == 0.75)
         return "3:4";
      if (aspect == 0.5625)
         return "9:16";
      if (aspect == 0.625)
         return "10:16";
      if (aspect == 0.6)
         return "9:15";
      sprintf(gr_aspect_name_buf, "%.2f:1", aspect);
      return gr_aspect_name_buf;
   }
   return "Unknown";
}

fix gr_mode_aspect_fix(int mode)
{
   if (mode < GRD_MODES && (grd_mode_info[mode].flags & GRM_IS_WIDE))
   {
      switch (grd_mode_info[mode].bankShift)
      {
         case GR_ASPECT_16_9:  return fix_make(0, 0x9000);
         case GR_ASPECT_15_9:  return fix_make(0, 0x999a);
         case GR_ASPECT_16_10: return fix_make(0, 0xa000);
         case GR_ASPECT_185_1: return fix_make(0, 0x8a61);
         case GR_ASPECT_239_1: return fix_make(0, 0x6b1d);
      }
      return gr_custom_aspects[grd_mode_info[mode].bankShift - GR_ASPECT_CUSTOM].inv_aspect;
   }
   return fix_make(0, 0xc000);
}

static void gr_add_custom_aspect(grs_mode_info *info, double aspect)
{
   uint i;
   for (i = 0; i < gr_num_custom_aspects; i++)
   {
      if (gr_custom_aspects[i].aspect == aspect)
      {
         info->flags |= GRM_IS_WIDE;
         info->bankShift = i + GR_ASPECT_CUSTOM;
         return;
      }
   }
   gr_custom_aspects[gr_num_custom_aspects].aspect = aspect;
   gr_custom_aspects[gr_num_custom_aspects].inv_aspect = fix_from_float(1.0 / aspect);
   info->flags |= GRM_IS_WIDE;
   info->bankShift = gr_num_custom_aspects++ + GR_ASPECT_CUSTOM;
}

static void gr_set_mode_aspect(grs_mode_info *info)
{
   double aspect = (double)info->w / (double)info->h;
   if (fabs(aspect - 4.0 / 3.0) < GR_ASPECT_EPSILON)
      return;
   if (fabs(aspect - 16.0 / 9.0) < GR_ASPECT_EPSILON)
   {
      info->flags |= GRM_IS_WIDE;
      info->bankShift = GR_ASPECT_16_9;
      return;
   }
   if (fabs(aspect - 15.0 / 9.0) < GR_ASPECT_EPSILON)
   {
      info->flags |= GRM_IS_WIDE;
      info->bankShift = GR_ASPECT_15_9;
      return;
   }
   if (fabs(aspect - 1.6) < GR_ASPECT_EPSILON)
   {
      info->flags |= GRM_IS_WIDE;
      info->bankShift = GR_ASPECT_16_10;
      return;
   }
   if (fabs(aspect - 1.85) < GR_ASPECT_EPSILON)
   {
      info->flags |= GRM_IS_WIDE;
      info->bankShift = GR_ASPECT_185_1;
      return;
   }
   if (fabs(aspect - 2.39) < GR_ASPECT_EPSILON)
   {
      info->flags |= GRM_IS_WIDE;
      info->bankShift = GR_ASPECT_239_1;
      return;
   }
   gr_add_custom_aspect(info, aspect);
}

void gr_init_user_modes(void)
{
   int i = 0;
   BOOL bAdded = FALSE;
   int vals[5];
   float fvals[5];
   char var[32];
   int cnt;

   while (gr_num_user_modes < GR_NUM_USER_MODES)
   {
      grs_mode_info *info = &grd_mode_info[GRM_USER_0 + gr_num_user_modes];
      info->w = 0;
      info->h = 0;
      info->bitDepth = 0;
      info->flags = 0;
      info->bankShift = 0;
      sprintf(var, "user_mode%d", i + 1);
      cnt = 5;
      if (!config_get_value(var, CONFIG_INT_TYPE, (config_valptr)vals, &cnt) || cnt < 2)
      {
         if (i >= GR_NUM_USER_MODES)
         {
            if (gr_num_user_modes < GR_NUM_USER_MODES)
            {
               int w = GetSystemMetrics(SM_CXSCREEN);
               int h = GetSystemMetrics(SM_CYSCREEN);
               int bpp = GetDeviceCaps(NULL, BITSPIXEL) == 16 ? 16 : 32;
               if (w >= 640 && h >= 480 && h <= GR_USER_MODE_MAX_H && gr_mode_from_info(w, h, bpp) == -1)
               {
                  uint n = gr_num_user_modes;
                  info->bankShift = 0;
                  info->h = h;
                  info->w = w;
                  info->bitDepth = bpp;
                  info->flags = GRM_IS_SUPPORTED;
                  sprintf_s(gr_user_mode_names[n], sizeof(gr_user_mode_names[n]), "%dx%dx%d", (short)w, (short)h, bpp);
                  n = gr_num_user_modes;
                  grd_mode_names[GRM_USER_0 + n] = gr_user_mode_names[n];
                  gr_set_mode_aspect(&grd_mode_info[GRM_USER_0 + n]);
                  gr_num_user_modes = n + 1;
               }
            }
            break;
         }
      }
      else
      {
         int bpp;
         if (vals[1] > GR_USER_MODE_MAX_H)
            vals[1] = GR_USER_MODE_MAX_H;
         info->w = vals[0];
         info->h = vals[1];
         bpp = vals[2];
         if (cnt <= 2)
            bpp = 32;
         info->bitDepth = bpp;
         if (info->w < 640 || info->h < 480 || (vals[0] & 1) || (vals[1] & 1)
             || (info->bitDepth != 8 && info->bitDepth != 16 && info->bitDepth != 32))
         {
            info->w = 0;
            info->h = 0;
            info->bitDepth = 0;
         }
         else
         {
            int mode;
            info->flags |= GRM_IS_SUPPORTED;
            _snprintf_s(gr_user_mode_names[gr_num_user_modes], sizeof(gr_user_mode_names[0]), _TRUNCATE, "%dx%dx%d",
                        info->w, info->h, info->bitDepth);
            grd_mode_names[GRM_USER_0 + gr_num_user_modes] = gr_user_mode_names[gr_num_user_modes];
            cnt = 5;
            if (config_get_value(var, CONFIG_FLOAT_TYPE, (config_valptr)fvals, &cnt) && cnt >= 5
                && fvals[3] > 0.0 && fvals[4] > 0.0)
            {
               double ratio = fvals[3] / fvals[4];
               if (!(ratio > 1.0 / 32.0 && ratio < 32.0))
                  gr_set_mode_aspect(info);
               else if (fvals[3] == 4.0f && fvals[4] == 3.0f)
                  ;
               else if (fvals[3] == 16.0f && fvals[4] == 9.0f)
               {
                  info->flags |= GRM_IS_WIDE;
                  info->bankShift = GR_ASPECT_16_9;
               }
               else if (fvals[3] == 15.0f && fvals[4] == 9.0f)
               {
                  info->flags |= GRM_IS_WIDE;
                  info->bankShift = GR_ASPECT_15_9;
               }
               else if (fvals[3] == 16.0f && fvals[4] == 10.0f)
               {
                  info->flags |= GRM_IS_WIDE;
                  info->bankShift = GR_ASPECT_16_10;
               }
               else if (fvals[3] == 1.85 && fvals[4] == 1.0f)
               {
                  info->flags |= GRM_IS_WIDE;
                  info->bankShift = GR_ASPECT_185_1;
               }
               else if (fvals[3] == 2.39 && fvals[4] == 1.0f)
               {
                  info->flags |= GRM_IS_WIDE;
                  info->bankShift = GR_ASPECT_239_1;
               }
               else
                  gr_add_custom_aspect(info, ratio);
            }
            else
               gr_set_mode_aspect(info);
            LogMsg4("added %s: %d x %d x %d", var, info->w, info->h, info->bitDepth);
            bAdded = TRUE;
            mode = gr_mode_from_info(info->w, info->h, info->bitDepth);
            if (mode >= 2 && mode < GRM_USER_0)
            {
               grd_mode_info[mode] = *info;
               memset(info, 0, sizeof(*info));
            }
            else
               gr_num_user_modes++;
         }
      }
      i++;
   }
   if (bAdded)
      LogMsg("-----------------------------------------------------------");
}

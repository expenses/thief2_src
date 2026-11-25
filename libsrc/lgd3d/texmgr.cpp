// $Header: x:/prj/tech/libsrc/lgd3d/RCS/tmgr.c 1.33 1998/06/30 18:36:56 buzzard Exp $
#include <string.h>
#include <stdlib.h>
#include <windows.h>
#include <d8dx6.h>

#include <dbg.h>
#include <dev2d.h>
#include <lgassert.h>
#include <memall.h>
#include <r3ds.h>
#include <ctxts.h>
#include <d6check.h>
#include <mprintf.h>
extern int bSpewOn;
#ifndef SHIP
#define mono_printf(x) \
do {              \
   if (bSpewOn)      \
      mprintf x ; \
} while (0)
#else
#define mono_printf(x)
#endif

#include <tmgr.h>
#include <tdrv.h>
#include <d6states.h>
#include <comtools.h>
#include <dispapi.h>
#include <gshelapi.h>
#include <wdisp.h>
#include <wdspprov.h>
#include <wdspmode.h>
#include <wdispd3d.h>
#include <wd3dmode.h>

#ifdef MONO_SPEW
#define put_mono(c) \
do { \
   uchar *p_mono = (uchar *)0xb0082; \
   *p_mono = c;                      \
} while (0)
#else
#define put_mono(c)
#endif

static int tmgr_init(r3s_texture bm, int max_textures, int *texture_size_list_param, int num_texture_sizes, int flags);
static void tmgr_shutdown(void);
static void tmgr_start_frame(int f);
static void tmgr_end_frame(void);
static void tmgr_load_texture(r3s_texture bm);
static void tmgr_unload_texture(r3s_texture bm);
static void tmgr_reload_texture(r3s_texture bm);
static void tmgr_set_texture(r3s_texture bm);
static void tmgr_set_texture_callback(void);
static void tmgr_stats(void);
static uint tmgr_bytes_loaded(void);
static BOOL tmgr_get_utilization(float *utilization);
static uchar *tmgr_set_clut(uchar *);
static void tmgr_restore_bits(grs_bitmap *bm);

static cD6States *g_driver;
static texture_manager tmgr;


#define BMF_HACK 0x80
#define TMGR_UNLOADED (-1)

typedef struct tmgr_texture_info tmgr_texture_info;

struct tmgr_texture_info {
   grs_bitmap *bitmap; // back ptr to bitmap
   uchar *bits;        // bits ptr from bitmap
   int frame;          // frame last used
   uchar *clut;        // ptr to clut used when loaded
   int next;           // index of next texture of this size
   int size_index;
   ulong cookie;       // cookie from tmgr. Can reload when these match!
};
static void dump_all_textures(void);
static void release_texture(int i);
static int do_load(tdrv_texture_info *info);
static void init_bitmap_list(void);
static void do_set_texture(r3s_texture bm);


// Look! it's our one and only export!
texture_manager *get_dopey_texture_manager(void *driver)
{
   g_driver = (cD6States *)driver;
   tmgr.init = tmgr_init;
   tmgr.shutdown = tmgr_shutdown;
   tmgr.start_frame = tmgr_start_frame;
   tmgr.end_frame = tmgr_end_frame;
   tmgr.load_texture = tmgr_load_texture;
   tmgr.unload_texture = tmgr_unload_texture;
   tmgr.set_texture = tmgr_set_texture;
   tmgr.set_texture_callback = tmgr_set_texture_callback;
   tmgr.stats = tmgr_stats;
   tmgr.bytes_loaded = tmgr_bytes_loaded;
   tmgr.get_utilization = tmgr_get_utilization;
   tmgr.set_clut = tmgr_set_clut;
   tmgr.restore_bits = tmgr_restore_bits;
   tmgr.reload_texture = tmgr_reload_texture;
   return &tmgr;
}

typedef struct tmap_chain {
   int head;
} tmap_chain;

texture_manager *g_tmgr = NULL;
static tmgr_texture_info *texinfo = NULL;
static tmap_chain *chain_list = NULL;
static int *texture_size_list = NULL;
static int num_texture_sizes = 0;

static uchar *tmgr_texture_clut;
static r3s_texture tmgr_default_bm;
static r3s_texture callback_bm;

static int cur_frame;
static int max_textures;
static int next_id = 1;
static uint bytes_loaded; // bytes loaded this frame
static uint texmem_used;
static uint texmem_loaded;

static BOOL swapout = FALSE;
static BOOL dumped = FALSE;
static BOOL overloaded = FALSE;
static BOOL in_frame = FALSE;


// returns old clut
static uchar *tmgr_set_clut(uchar *clut)
{
   uchar *retval = tmgr_texture_clut;
   tmgr_texture_clut = clut;
   return retval;
}

// return amount of texture memory loaded this frame
static uint tmgr_bytes_loaded(void)
{
   return bytes_loaded;
}

static BOOL tmgr_get_utilization(float *utilization)
{
   if (overloaded) { // we're really overutilized
      *utilization = 1.0;
      return TRUE;
   }

   if (!swapout)
      // we're not loaded to capacity yet; stats wouldn't be valid
      return FALSE;

   *utilization = ((float )texmem_used)/texmem_loaded;
   return TRUE;
}

const char *bad_bm_string = "Bitmap data out of synch.";

#define is_valid(bm) \
   ((bm != NULL) && \
    ((uint )bm->bits < (uint )max_textures) && \
    (bm == texinfo[(uint )bm->bits].bitmap))

#define validate_bm(bm) AssertMsg(is_valid(bm), bad_bm_string)





static void do_unload(grs_bitmap *bm);

static void tmgr_restore_bits(grs_bitmap *bm)
{
   if ((bm == NULL)||((bm->flags&BMF_LOADED)==0))
      return;
#line 180
   validate_bm(bm);
   bm->bits = texinfo[(uint )bm->bits].bits;
}

// eliminate bitmap pointer from list, mark
// vidmem as ready to be released.
static void do_unload(grs_bitmap *bm)
{
   int i;
   tmgr_texture_info *info;

   validate_bm(bm);

   i = (int )bm->bits;
   info = &texinfo[i];

   bm->flags &= ~BMF_LOADED;
   bm->bits = info->bits;
   info->bitmap = NULL;
   info->frame = TMGR_UNLOADED;

   // tell driver to disconnect bitmap from texture
   g_driver->unload_texture(i);
}


// really for sure get rid of this texture
static void release_texture(int i)
{
   tmgr_texture_info *info = &texinfo[i];
   grs_bitmap *bm = info->bitmap;
   int bpp = 2;
   if (bm!=NULL) {
      bpp = bm->bpp;
      do_unload(bm);
   }
   info->frame = 0;
   if (info->bits!=NULL) {
      g_driver->release_texture(i);
      info->bits = NULL;
      if (bpp <= 1)
         bpp = 2;
      texmem_loaded -= texture_size_list[info->size_index] * bpp;
   }
}

#define TMGR_SUCCESS 0
static int do_load(tdrv_texture_info *info)
{
   grs_bitmap *bm = info->bm;
   tmgr_texture_info *tmgr_info = &texinfo[info->id];

   AssertMsg((!swapout)||(tmgr_info->size_index == info->size_index), "do_load(): size mismatch.");

   if (tmgr_info->bits != NULL) {

      AssertMsg(info->cookie == tmgr_info->cookie,
         "do_load(): cookie doesn't match original.");

      g_driver->reload_texture(info);
   } else {
      if (g_driver->load_texture(info) == TDRV_FAILURE) 
         return TMGR_FAILURE;
      texmem_loaded += texture_size_list[info->size_index] * (bm->bpp <= 1 ? 2 : bm->bpp);
   }
   bytes_loaded += texture_size_list[info->size_index] * (bm->bpp <= 1 ? 2 : bm->bpp);
   tmgr_info->clut = tmgr_texture_clut;
   tmgr_info->bits = bm->bits;
   tmgr_info->bitmap = bm;
   tmgr_info->cookie = info->cookie;
   tmgr_info->size_index = info->size_index;
   bm->bits = (uchar *)info->id;
   bm->flags |= BMF_LOADED;

   return TMGR_SUCCESS;
}

static void do_set_texture(r3s_texture bm)
{
   int i;
   tmgr_texture_info *info;

   while (bm->flags & BMF_HACK) {
      if (!(tmgr_default_bm->flags & BMF_LOADED))
         tmgr_load_texture(tmgr_default_bm);
      bm = tmgr_default_bm;
   }

   if (!(bm->flags & BMF_LOADED))
      return;

   i = (int )bm->bits;
   info = &texinfo[i];
   if ((uint )i >= (uint )max_textures || !info->bitmap) {
      for (i = 0, info = texinfo; i < max_textures; i++, info++) {
         bm = info->bitmap;
         if (bm)
            goto found;
      }
      return;
   }

found:
   if (info->frame != cur_frame) {
      texmem_used += texture_size_list[info->size_index] * (bm->bpp <= 1 ? 2 : bm->bpp);
      info->frame = cur_frame;
   }
   g_driver->set_texture_id(i);
   if (r3d_state.cur_con && !g_driver->GetTextureLevel())
      r3d_state.cur_con->prim.bm = bm;
}

static void dump_all_textures(void)
{
   int i;
   BOOL end_and_start = in_frame;
   BOOL was_swapout = swapout;

   swapout = FALSE;
   dumped = TRUE;
   next_id = 0;
   if (end_and_start)
      g_driver->end_frame();

   g_driver->synchronize();

   for (i=0; i<max_textures; i++)
      release_texture(i);

   if (end_and_start)
      g_driver->start_frame(cur_frame);

   overloaded = TRUE;

   // reset all the size chains
   for (i=0; i<num_texture_sizes; i++)
      chain_list[i].head=-1;

   if (was_swapout && g_pD3DModeOps)
      g_pD3DModeOps->Flush2DCache();
}



void swapout_bitmap(tdrv_texture_info *info, tmap_chain *chain)
{
   tmgr_texture_info *tmgr_info;
   int i,n=-1;
   int min_frame=cur_frame-1;
   BOOL reload = FALSE;

   for (i = chain->head; i>=0; i=tmgr_info->next) {
      int frame;
      tmgr_info = &texinfo[i];

#line 328
      AssertMsg(info->size_index == texinfo[i].size_index, "wrong size!");
      // old enough?
      frame = tmgr_info->frame;

      if (frame >= cur_frame-1)
         continue;
      
      if (reload && (info->cookie != tmgr_info->cookie))
         continue;

      if ((!reload) && (info->cookie == tmgr_info->cookie))
         reload = TRUE;
      else if (frame >= min_frame)
         continue;

      min_frame = frame;
      n = i;
      if (reload && (min_frame==TMGR_UNLOADED))
         // can't do better than this!
         break;
   }

   // if we're not in swapout mode, we only want to reload unloaded textures
   if ((!swapout) && ((!reload) || (min_frame != TMGR_UNLOADED))) {
      info->id = next_id;
      return;
   }

   if (n==-1) { // can't find suitable swapout; dump everything!
      mono_printf(("Can't find suitable swapout candidate; dumping all textures!\n"));

      dump_all_textures();
      info->id = next_id;
   } else {
      if (!reload)
         release_texture(n);
      else if (texinfo[n].bitmap != NULL)
         do_unload(texinfo[n].bitmap);

      info->id = n;
   }
}



static void tmgr_unload_texture(r3s_texture bm)
{
   put_mono('e');
   if ((bm->flags&BMF_LOADED)==0) {
      put_mono('.');
      return;
   }

   if (is_valid(bm)) {
      // synch now in case we want to swap out this texture later this frame...
      g_driver->synchronize();
      do_unload(bm);
   } else
      Warning(("bad bitmap pointer for unload!\n"));

   put_mono('.');
}

static void tmgr_reload_texture(grs_bitmap *bm)
{
   tdrv_texture_info info;

   if ((bm == NULL)||((bm->flags&BMF_LOADED)==0)) {
      Warning(("tmgr_reload_texture(): NULL bitmap or bitmap not loaded.\n"));
   } else {
#line 399
      validate_bm(bm);
      info.bm = bm;
      info.id = (int)bm->bits;
      info.bits = texinfo[info.id].bits;

      g_driver->cook_info(&info);
      AssertMsg(info.cookie == texinfo[info.id].cookie,
         "tmgr_reload_texture(): cookie doesn't match original.");

      g_driver->reload_texture(&info);
   }
}

static void tmgr_load_texture(r3s_texture bm)
{
   tdrv_texture_info info = {0};
   tmap_chain *chain;

   put_mono('d');

   if ((bm->flags & BMF_LOADED) != 0) {
      tmgr_reload_texture(bm);
   } else {
      info.bm = bm;
      info.bits = bm->bits;

      g_driver->cook_info(&info);

      if (info.size_index < 0) {
         bm->flags |= BMF_HACK;
      } else {
         chain = &chain_list[info.size_index];

         swapout_bitmap(&info, chain);

         while (do_load(&info) == -1) {
            if (dumped)
               return;
            if (swapout) {
               put_mono('2');
               mono_printf(("swapout _really_ failed; dumping all textures!"));
               dump_all_textures();
               info.id = next_id;
            } else {
               put_mono('3');
               mono_printf(("Out of texture memory; entring swapout mode.\n"));
               swapout = TRUE;
               swapout_bitmap(&info, chain);
            }
         }

         put_mono('4');
         if ((!swapout) && (info.id == next_id)) {
            texinfo[next_id].next = chain->head;
            chain->head = next_id;

            next_id++;
            if (next_id == max_textures) {
               mono_printf(("Out of texture handles; entering swapout mode.\n"));
               swapout = TRUE;
            }
         }
      }
   }
}
static void tmgr_set_texture(r3s_texture bm)
{
   put_mono('f');
   if (bm==NULL) {
      g_driver->set_texture_id(TDRV_ID_SOLID);
      return;
   }
   if (bm->flags & BMF_LOADED) {
      validate_bm(bm);
      if (tmgr_texture_clut == texinfo[(int)bm->bits].clut) {
         do_set_texture(bm);
         return;
      }
      mono_printf(("unloading to resynch with new texture clut!\n"));
      tmgr_unload_texture(bm);
   }
   callback_bm = bm;
   g_driver->set_texture_id(TDRV_ID_CALLBACK);
}

static void tmgr_set_texture_callback(void)
{
   put_mono('g');



   AssertMsg(callback_bm!=NULL, "can't load NULL bitmap!\n");
   tmgr_load_texture(callback_bm);
   put_mono('g');
   do_set_texture(callback_bm);
   put_mono('.');
}

static void tmgr_start_frame(int frame)
{
   static uint abl = 0;
   put_mono('c');
   if (frame != cur_frame) {
      cur_frame = frame;
      overloaded = FALSE;
      dumped = FALSE;
      abl = (abl*7 + bytes_loaded)/8;
      if ((frame & 0xf) == 0)
         mono_printf(("avg bytes downloaded per frame: %i        \n", abl));
      bytes_loaded = 0;
      texmem_used = 0;
   }
   in_frame = TRUE;
   put_mono('.');
}

static void tmgr_end_frame(void)
{
   in_frame = FALSE;
}

static int tmgr_init(r3s_texture bm, int num_textures, int *texture_size_list_param, int num_texture_sizes_param, int flags)
{
   int i;

   if (texinfo!=NULL)
      tmgr_shutdown();

   put_mono('a');
   bytes_loaded = 0;
   texmem_loaded = 0;
   max_textures = num_textures;
   texinfo = (tmgr_texture_info *)Malloc(num_textures * sizeof(*texinfo));
   init_bitmap_list();

   texture_size_list = texture_size_list_param;
   num_texture_sizes = num_texture_sizes_param;
   chain_list = (tmap_chain *)Malloc(num_texture_sizes * sizeof(tmap_chain));
   for (i=0; i<num_texture_sizes; i++)
      chain_list[i].head = -1;

   tmgr_default_bm = bm;
   swapout = FALSE;
   dumped = FALSE;
   overloaded = FALSE;
   in_frame = FALSE;
   tmgr_texture_clut = NULL;
   next_id = 0;
   put_mono('.');
   return TMGR_SUCCESS;
}

static void init_bitmap_list(void)
{
   int i;
   tmgr_texture_info *tmgr_info = texinfo;

   for (i=0; i<max_textures; i++) {
      tmgr_info->bitmap = NULL;
      tmgr_info->bits = NULL;
      tmgr_info->frame = 0;
      tmgr_info->size_index = 0;
      tmgr_info->clut = NULL;
      tmgr_info++;
   }
}

static void tmgr_shutdown(void)
{
   if (texinfo == NULL)
      return;

   put_mono('b');
   dump_all_textures();

   Free(texinfo);
   texinfo = NULL;

   if (chain_list != NULL) {
      Free(chain_list);
      chain_list = NULL;
   }

   put_mono('.');
}



#ifndef SHIP
static void tmgr_stats(void)
{
   int i, current_total=0, global_total=0;

   mono_setxy(0,0);

   mprint("Texture Manager Stats:       \n");
   mprintf("texmem_loaded: %i  texmem_used: %i  swapout: %i      \n",
      texmem_loaded, texmem_used, swapout);
   for (i = 0; i<num_texture_sizes; i++)
   {
      int size = texture_size_list[i];
      int current=0;
      int index = chain_list[i].head;
      int total=0;

      while (index >= 0)
      {
#line 603
         AssertMsg(i == texinfo[index].size_index, "wrong size!");
         if (texinfo[index].bits != NULL) {
            total++;
            if (texinfo[index].frame == cur_frame)
               current++;
         }
         index = texinfo[index].next;
      }
      if (total > 0) {
         mprintf("size %i: this frame: %i total: %i            \n",
            size, current, total);
         current_total += current*size;
         global_total += total*size;
      }
   }
   mprintf("checksum:       \n");
   mprintf("texmem_loaded: %i  texmem_used: %i               \n",
      global_total, current_total);
#line 621
   AssertMsg(global_total==texmem_loaded, "stats incorrect!");
}
#else
static void tmgr_stats(void) {}
#endif

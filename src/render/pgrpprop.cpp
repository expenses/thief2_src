/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

////////////////////////////////////////////////////////////////////////////////
// $Header: r:/t2repos/thief2/src/render/pgrpprop.cpp,v 1.27 2000/02/20 11:57:19 adurant Exp $
//
//  particle group property
//

//#define PROFILE_ON

#include <comtools.h>
#include <appagg.h>
#include <autolink.h>
#include <config.h>
#include <timings.h>
#include <wrtype.h>
#include <dynarray.h>

#include <property.h>
#include <propert_.h>
#include <prophash.h>
#include <dataops.h>
#include <dataops_.h>
#include <bintrait.h>
#include <traitman.h>
#include <contain.h>

#include <iobjsys.h>
#include <osysbase.h>
#include <objnotif.h>
#include <objsys.h>
#include <objpos.h>
#include <posprop.h>
#include <dmgmodel.h>

#include <traitman.h>
#include <trait.h>
#include <traitbas.h>

#include <relation.h>
#include <linkbase.h>
#include <lnkquery.h>

#include <sdesc.h>
#include <sdesbase.h>

#include <rendprop.h>
#include <creature.h>
#include <creatapi.h>
#include <crjoint.h>
#include <pgroup.h>
#include <pgrpprop.h>
#include <objedit.h>
#include <physapi.h>
#include <litprop.h>
#include <dev2d.h>
#include <r3d.h>
#include <objshape.h>
#include <math.h>

#include <simtime.h>
#include <mprintf.h>

// Must be last header
#include <dbmem.h>

static IParticleGroupProperty *particle_group_prop = NULL;
static IPGroupLaunchInfoProperty *particle_launch_info_prop = NULL;

static ITrait *attach_inv_trait = NULL;
static IRelation *particle_attach_rel=NULL;
static IRelation *attach_inv_rel = NULL; 
static ITrait *detail_attach_inv_trait = NULL;
IRelation *detail_attach_rel = NULL;
static IRelation *detail_attach_inv_rel = NULL;

ulong detail_attach_objs[kDetailAttachBitsetSize];
ulong detail_decal_objs[kDetailAttachBitsetSize];

extern IBoolProperty *RefProp;

static void DetailAttachInit(void);
static void DetailAttachTerm(void);

////////////////////////////////////////////////////////////////////////////////

struct sOpsParticleGroup : public ParticleGroup
{
   const sOpsParticleGroup& operator = (const sOpsParticleGroup& that)
   {
      if (this == &that)
         return *this;

      memcpy(this, &that, sizeof(*this));

      pl.location = NULL;
      pl.velocity = NULL;
      pl.time_info = NULL;
      pl.nd_data4 = NULL;
      pl.nd_data1 = NULL;

      return *this;
   }

   sOpsParticleGroup(const sOpsParticleGroup& that)
   {
      operator =(that);
   }

   sOpsParticleGroup()
   {
      pl.location = NULL;
      pl.velocity = NULL;
      pl.time_info = NULL;
      pl.nd_data4 = NULL;
      pl.nd_data1 = NULL;

   }
};

EXTERN BOOL g_bDark1;
EXTERN BOOL g_bLegacyForceMatchUnrefs;

class cParticleGroupOps : public cClassDataOps<sOpsParticleGroup> 
{ 
public:
   STDMETHOD_(int, Version)() { return 1008; };
};

class cParticleGroupStore : public cHashPropertyStore<cParticleGroupOps>
{ 
   STDMETHOD(ReadObj) (ObjID obj, IDataOpsFile* file, int version)
   {
      sDatum dat = Create(obj);

      if (!dat.value)
         dat.value = mOps.New();

      ParticleGroup *pg = (ParticleGroup *)dat.value;

      file->Read(&pg->pc, sizeof(ParticleClass));
      file->Read(&pg->obj, sizeof(ObjID));

      file->Read(&pg->render_type, sizeof(enum ParticleRenderTypes));
      file->Read(&pg->motion_type, sizeof(enum ParticleGroupMotionType));
      file->Read(&pg->anim_type, sizeof(enum ParticleAnimationType));
      file->Read(&pg->d, sizeof(int));
      file->Read(&pg->e, sizeof(int));

      file->Read(&pg->n, sizeof(int));
      if (version >= 1007)
         file->Read(&pg->pl, sizeof(ParticleList));
      else
         file->Read(&pg->pl, offsetof(ParticleList, nd_data4));
      file->Read(&pg->velocity, sizeof(mxs_vector));
      file->Read(&pg->gravity, sizeof(mxs_vector));

      file->Read(&pg->cr, sizeof(uchar));
      file->Read(&pg->cg, sizeof(uchar));
      file->Read(&pg->cb, sizeof(uchar));
      file->Read(&pg->ca, sizeof(uchar));
      if (version < 1003) pg->cg = pg->cb = 0;

      file->Read(&pg->always_simulate, sizeof(bool));
      file->Read(&pg->always_simulate_group, sizeof(bool));
      file->Read(&pg->cell_sort, sizeof(bool));
      file->Read(&pg->zsort, sizeof(bool));
   
      file->Read(&pg->terrain_collide, sizeof(bool));
      file->Read(&pg->accelerate_cell, sizeof(bool));
      file->Read(&pg->ignore_attach_refs, sizeof(bool));
      file->Read(&pg->pad2, sizeof(bool));

      if (version < 1000)
      {
         ParticleLaunchInfo *launch_info;

         if (!particle_launch_info_prop->Get(obj, &launch_info))
         {
            particle_launch_info_prop->Create(obj);
            particle_launch_info_prop->Get(obj, &launch_info);
         }

         file->Read(launch_info->start_loc_bbox, sizeof(fix) * 6);
         file->Read(launch_info->start_vel_bbox, sizeof(fix) * 6);
         file->Read(launch_info->time_range, sizeof(fix) * 2);

         launch_info->type = 0;

         for (int i=0; i<3; i++)
         {
            launch_info->loc_min.el[i] = ((float)(launch_info->start_loc_bbox[0][i])) / 65536.0;
            launch_info->loc_max.el[i] = ((float)(launch_info->start_loc_bbox[1][i])) / 65536.0;

            launch_info->vel_min.el[i] = ((float)(launch_info->start_vel_bbox[0][i])) / 65536.0;
            launch_info->vel_max.el[i] = ((float)(launch_info->start_vel_bbox[1][i])) / 65536.0;
         }
         
         launch_info->min_time = ((float)(launch_info->time_range[0])) / 65536.0;
         launch_info->max_time = ((float)(launch_info->time_range[1])) / 65536.0;

         launch_info->min_radius = 0;
         launch_info->max_radius = 0;

         launch_info->vel_unrotated = pg->ignore_attach_refs;
         launch_info->loc_unrotated = pg->pad2;

         particle_launch_info_prop->Set(obj, launch_info);
      }
      else
      {
         // read in launch pointer
         ParticleLaunchInfo *dummy;
         file->Read(&dummy, sizeof(ParticleLaunchInfo *));
      }

      if (version < 1005)
         pg->ignore_attach_refs = FALSE;

      file->Read(&pg->spin, sizeof(mxs_vector));
      file->Read(&pg->pulse_period, sizeof(int));
      file->Read(&pg->pulse_percentage, sizeof(float));
      file->Read(&pg->fixed_scale, sizeof(float));

      file->Read(&pg->pre_launch, sizeof(bool));
      file->Read(&pg->spin_group, sizeof(bool));
      file->Read(&pg->tiny_alpha, sizeof(bool));
      file->Read(&pg->tiny_dropout, sizeof(bool));

      file->Read(&pg->shared_list, sizeof(bool));
      file->Read(&pg->worldspace, sizeof(bool));
      file->Read(&pg->launching, sizeof(bool));

      file->Read(&pg->active, sizeof(bool));
      if (version < 1001)
         pg->active = TRUE;

      file->Read(&pg->ms_offset, sizeof(int));
      file->Read(&pg->size, sizeof(float));
      file->Read(&pg->reserved, sizeof(int));
      file->Read(&pg->reserved2, sizeof(int));

      file->Read(&pg->prev_loc, sizeof(mxs_vector));
      file->Read(&pg->scale_vel, sizeof(float));

      file->Read(&pg->render_datum, sizeof(int));
      file->Read(&pg->bmin, sizeof(mxs_vector));
      file->Read(&pg->bmax, sizeof(mxs_vector));
      file->Read(&pg->radius, sizeof(float));

      file->Read(&pg->cur_scale, sizeof(float));
      file->Read(&pg->points, sizeof(r3s_point *));
      file->Read(&pg->sort_lists, sizeof(int **));

      file->Read(&pg->locs_worldspace, sizeof(bool));
      file->Read(&pg->free_locs, sizeof(bool));
      file->Read(&pg->seen, sizeof(bool));
      file->Read(&pg->need_flags, sizeof(unsigned char));

      file->Read(&pg->list_length, sizeof(int));
      file->Read(&pg->delete_count, sizeof(int));
      file->Read(&pg->next_launch, sizeof(fix));
      file->Read(&pg->launch_period, sizeof(fix));
      
      file->Read(&pg->modelname, sizeof(char) * 16);
      file->Read(&pg->modelnum, sizeof(int));
      file->Read(&pg->fade_time, sizeof(fix));
      
      file->Read(&pg->obj_rot_mat, sizeof(mxs_matrix));
      if (version >= 1002) {
         file->Read(&pg->last_sim_time, sizeof(int));
      } else {
         pg->last_sim_time = 0;
      }

      if (version >= 1004) {
         file->Read(&pg->attach_obj, sizeof(ObjID));
      } else {
         LinkID linkID = particle_attach_rel->GetSingleLink(obj, LINKOBJ_WILDCARD);

         if (linkID != 0)
         {
            sLink link;
            particle_attach_rel->Get(linkID, &link);
            pg->attach_obj = link.dest;
         }
         else
            pg->attach_obj = OBJ_NULL;
      }


	  if (version >= 1006)
		  file->Read(&pg->force_match_unrefs, sizeof(BOOL));
	  else
		  pg->force_match_unrefs = g_bDark1 ? g_bLegacyForceMatchUnrefs : FALSE;

      if (version >= 1007)
      {
         file->Read(&pg->bm_rot, sizeof(mxs_vector));
         file->Read(&pg->bm_ani_frame_time, sizeof(fix));
         file->Read(&pg->bm_flags, sizeof(uint));
         file->Read(&pg->bm_birth_time, sizeof(fix));
         file->Read(&pg->bm_grow_speed, sizeof(float));
         file->Read(&pg->bm_reserved, sizeof(int));
         if (version >= 1008)
         {
            file->Read(&pg->bm_rgb[0], sizeof(ulong));
            file->Read(&pg->bm_rgb[1], sizeof(ulong));
            file->Read(&pg->bm_rgb[2], sizeof(ulong));
         }
      }

      // clear out any stale, saved pointers and state
      pg->pl.location = NULL;
      pg->pl.velocity = NULL;
      pg->pl.time_info = NULL;
      pg->pl.cell = NULL;
      pg->free_locs = FALSE;
      pg->sort_lists = NULL;
      pg->pl.nd_data4 = NULL;
      pg->pl.nd_data1 = NULL;

      Set(obj,dat);

      return S_OK;
   };
};

class cParticleGroupProperty : public cSpecificProperty<IParticleGroupProperty,
   &IID_IParticleGroupProperty, ParticleGroup *, cParticleGroupStore>
{
  typedef cSpecificProperty<IParticleGroupProperty, &IID_IParticleGroupProperty,
       ParticleGroup*, cParticleGroupStore> cParent; 

public:
   cParticleGroupProperty(const sPropertyDesc* desc) 
      : cParent(desc)
   {
   }

   // use the standard DescribeType method. 
   STANDARD_DESCRIBE_TYPE(ParticleGroup); 

   STDMETHOD_(void, Notify) (THIS_ ePropertyNotifyMsg msg, PropNotifyData data)
   {
      // make sure we delete all groups on reset
      if (NOTIFY_MSG(msg) == kObjNotifyReset)
      {
         sPropertyObjIter iter;
         ObjID obj;

         IterStart(&iter);
         while (IterNext(&iter, &obj))
         {
            if (OBJ_IS_CONCRETE(obj))
               particle_group_delete(obj);
         }
         IterStop(&iter);
      }

      cParent::Notify(msg, data);
   };

   void OnListenMsg(ePropertyListenMsg msg, ObjID obj,
                      uPropListenerValue val)
   {
      cParent::OnListenMsg(msg, obj, val);

      if (msg & (kListenPropModify | kListenPropSet))
      {
         ParticleGroup *pg = ObjGetParticleGroup(obj);

         if (pg)
            pg->launch = ObjGetParticleGroupLaunchInfo(obj);

         if (OBJ_IS_CONCRETE(obj))
            particle_group_update(obj);
      }

      if (msg & kListenPropUnset)
         particle_group_delete(obj);
   };
};

///////////////////////////////////

static sPropertyConstraint particle_group_constraints[] = 
{
   { kPropertyRequires, PROP_PARTICLE_LAUNCH_INFO_NAME },
   { kPropertyNullConstraint }
};

static sPropertyDesc particle_group_desc = 
{ 
   PROP_PARTICLE_GROUP_NAME, 
   kPropertyInstantiate | kPropertyNoInherit,
   particle_group_constraints,
   0, 0,
   { "SFX", "Particles" }, 
};

////////////////////////////////////////////////////////////////////////////////

static char *prend_type_strings[] =
{
   "Single-colored pixels",
   "Multi-colored pixels",
   "Single-colored squares",
   "Multi-colored squares",
   "Single-colored disk",
   "Scaled bitmap",
};

char *motion_type_strings[] =
{
   "Immobile",
   "Move with velocity",
   "Move with vel&gravity",
   "Trailing object",
   "Attached to object",
   "Fire and forget",
};

char *anim_type_strings[] =
{
   "Launched one-shot",
   "Launched continually",
   "Rotating hollow sphere",
   "Rotating sphere",
   "Rotating hollow cube",
   "Rotating cube",
   "Rotating disk",
   "Rotating circle",
   "Rotating pyramid",
   "Rotating line",
};

// macro to make the sdesc field descriptors fit on one line
#define FL(a)  FieldLocation(ParticleGroup, a)

static char *bm_disk_flag_names[] =
{
   "Use Lighting",
   "Fade-in at Birth",
   "Grow-in at Birth",
   "Random Start Frame",
   "Play Ani Once",
   "Use RGB Colors",
   "Fade RGB->2nd",
   "Fade RGB->2nd->3rd",
};

static sFieldDesc particle_group_fields [] =
{
   { "Active", kFieldTypeBool, FL(active), },

   { "Particle Render Type",  kFieldTypeEnum, FL(render_type), 0,
      0, PRT_NUM_USER_EDITTABLE, PRT_NUM_USER_EDITTABLE, prend_type_strings },
   { "Particle Animation",    kFieldTypeEnum, FL(anim_type), 0,
      0, PAT_NUM_USER_EDITTABLE, PAT_NUM_USER_EDITTABLE, anim_type_strings },
   { "Particle Group Motion", kFieldTypeEnum, FL(motion_type), 0,
      0, PGMT_NUM_USER_EDITTABLE, PGMT_NUM_USER_EDITTABLE,motion_type_strings},

   { "number of particles",      kFieldTypeInt,    FL(n)        },
   { "size of particle",         kFieldTypeFloat,  FL(size)     },
   { "bitmap name",              kFieldTypeString, FL(modelname) },
   { "velocity",                 kFieldTypeVector, FL(velocity) },
   { "gravity vector",           kFieldTypeVector, FL(gravity)  },
   { "color (palettized)",       kFieldTypeInt,    FL(cr), kFieldFlagUnsigned },
// { "blue",                     kFieldTypeInt,    FL(cg), kFieldFlagUnsigned },
// { "green",                    kFieldTypeInt,    FL(cb), kFieldFlagUnsigned },
   { "2nd color",                kFieldTypeInt,    FL(cg), kFieldFlagUnsigned },
   { "3rd color",                kFieldTypeInt,    FL(cb), kFieldFlagUnsigned },
   { "alpha",                    kFieldTypeInt,    FL(ca), kFieldFlagUnsigned },
   { "fixed-group radius",       kFieldTypeFloat,  FL(fixed_scale) },
   { "spin / pulse group",       kFieldTypeBool,   FL(spin_group)  },
   { "spin speed",               kFieldTypeVector, FL(spin) },
   { "pulse magnitude",          kFieldTypeFloat,  FL(pulse_percentage) },
   { "pulse cycle time ms",      kFieldTypeInt,    FL(pulse_period) },
#if 0
   { "launch velocity min", kFieldTypeFixVec,FL(launch.start_vel_bbox[0]) },
   { "launch velocity max", kFieldTypeFixVec,FL(launch.start_vel_bbox[1]) },
   { "launch location min", kFieldTypeFixVec,FL(launch.start_loc_bbox[0]) },
   { "launch location max", kFieldTypeFixVec,FL(launch.start_loc_bbox[1]) },
   { "launch vel unrotated",     kFieldTypeBool,   FL(launch_vel_unrotated) },
   { "launch loc unrotated",     kFieldTypeBool,   FL(launch_loc_unrotated) },
   { "min particle time",        kFieldTypeFix,    FL(launch.time_range[0]) },
   { "max particle time",        kFieldTypeFix,    FL(launch.time_range[1]) },
#endif
   { "particle fade time",       kFieldTypeFix,    FL(fade_time) },
   { "launch period",            kFieldTypeFix,    FL(launch_period) },
   { "animation offset ms",      kFieldTypeInt,    FL(ms_offset) },
   { "Group-scale velocity",     kFieldTypeFloat,  FL(scale_vel) },

   { "bm-disk flags",            kFieldTypeBits,   FL(bm_flags), kFieldFlagUnsigned, 0, 8, 8, bm_disk_flag_names },
   { "bm-disk birth time",       kFieldTypeFix,    FL(bm_birth_time) },
   { "bm-disk rot (vel, offs, rand)", kFieldTypeVector, FL(bm_rot) },
   { "bm-disk ani frame time",   kFieldTypeFix,    FL(bm_ani_frame_time) },
   { "bm-disk grow speed",       kFieldTypeFloat,  FL(bm_grow_speed) },
   { "bm-disk rgb",              kFieldTypeRGBA,   FL(bm_rgb[0]) },
   { "bm-disk 2nd rgb",          kFieldTypeRGBA,   FL(bm_rgb[1]) },
   { "bm-disk 3rd rgb",          kFieldTypeRGBA,   FL(bm_rgb[2]) },

   { "always simulate (slow)",     kFieldTypeBool, FL(always_simulate) },
   { "always simulate group",      kFieldTypeBool, FL(always_simulate_group) },
// { "terrain sort (slow)",        kFieldTypeBool, FL(cell_sort) },
   { "sort particles (slow)",      kFieldTypeBool, FL(zsort), kFieldFlagNotEdit },
// { "collide with terrain (slow)",kFieldTypeBool, FL(terrain_collide) },
// { "precompute static emitter",  kFieldTypeBool, FL(accelerate_cell) },
   { "particles start launched",   kFieldTypeBool, FL(pre_launch) },
   { "alpha subpixel particles",   kFieldTypeBool, FL(tiny_alpha) },
   { "skip subpixel particles",    kFieldTypeBool, FL(tiny_dropout) },
   { "ignore attachment refs",     kFieldTypeBool, FL(ignore_attach_refs) },
   { "force matching unrefs",      kFieldTypeBool, FL(force_match_unrefs) },
};

#undef FL

static sStructDesc particle_group_struct
   = StructDescBuild(ParticleGroup, kStructFlagNone, particle_group_fields);

////////////////////////////////////////////////////////////////////////////////

class cPGroupLaunchInfoOps: public cClassDataOps<ParticleLaunchInfo>
{
public:
   STDMETHOD_(int, Version)() { return 1000; };

   STDMETHOD(Read)(sDatum *pdat, IDataOpsFile *file, int verison);
};

STDMETHODIMP cPGroupLaunchInfoOps::Read(sDatum *pdat, IDataOpsFile *file, int verison)
{
   if (!pdat->value)
      pdat->value = New();

   ParticleLaunchInfo *launch_info = (ParticleLaunchInfo *)pdat->value;

   file->Read(&launch_info->type, sizeof(int));
   
   file->Read(&launch_info->loc_min, sizeof(mxs_vector));
   file->Read(&launch_info->loc_max, sizeof(mxs_vector));

   file->Read(&launch_info->vel_min, sizeof(mxs_vector));
   file->Read(&launch_info->vel_max, sizeof(mxs_vector));

   file->Read(&launch_info->min_radius, sizeof(mxs_real));
   file->Read(&launch_info->max_radius, sizeof(mxs_real));

   file->Read(&launch_info->min_time, sizeof(mxs_real));
   file->Read(&launch_info->max_time, sizeof(mxs_real));

   file->Read(&launch_info->vel_unrotated, sizeof(BOOL));
   file->Read(&launch_info->loc_unrotated, sizeof(BOOL));

   file->Read(launch_info->start_loc_bbox, sizeof(fix) * 2 * 3);
   file->Read(launch_info->start_vel_bbox, sizeof(fix) * 2 * 3);
   file->Read(launch_info->radius, sizeof(fix) * 2);
   file->Read(launch_info->time_range, sizeof(fix) * 2);

   return S_OK;
};

class cPGroupLaunchInfoStore: public cHashPropertyStore<cPGroupLaunchInfoOps>
{ };

typedef cSpecificProperty<IPGroupLaunchInfoProperty, 
   &IID_IPGroupLaunchInfoProperty, ParticleLaunchInfo *, 
   cPGroupLaunchInfoStore> cPGroupLaunchInfoPropertyBase;

class cPGroupLaunchInfoProperty : public cPGroupLaunchInfoPropertyBase
{
public:
   cPGroupLaunchInfoProperty(const sPropertyDesc *desc)
      : cPGroupLaunchInfoPropertyBase(desc)
   {
   }

   STANDARD_DESCRIBE_TYPE(ParticleLaunchInfo);

   #define float_to_fix(x)  ((fix)(x * 65536))

   void OnListenMsg(ePropertyListenMsg msg, ObjID obj, uPropListenerValue val)
   {
      if (msg & (kListenPropModify | kListenPropSet))
      {
         ParticleLaunchInfo *launch_info = (ParticleLaunchInfo *)val.ptrval;

         // Don't allow times to be zero
         if (launch_info->min_time == 0)
            launch_info->min_time = 0.001;
         if (launch_info->max_time == 0)
            launch_info->max_time = 0.001;

         // Convert our vectors to fixed
         for (int i=0; i<3; i++)
         {
            launch_info->start_loc_bbox[0][i] = float_to_fix(launch_info->loc_min.el[i]);
            launch_info->start_loc_bbox[1][i] = float_to_fix(launch_info->loc_max.el[i]);

            launch_info->start_vel_bbox[0][i] = float_to_fix(launch_info->vel_min.el[i]);
            launch_info->start_vel_bbox[1][i] = float_to_fix(launch_info->vel_max.el[i]);
         }

         launch_info->time_range[0] = float_to_fix(launch_info->min_time);
         launch_info->time_range[1] = float_to_fix(launch_info->max_time);

         launch_info->radius[0] = float_to_fix(launch_info->min_radius);
         launch_info->radius[1] = float_to_fix(launch_info->max_radius);

         // Point our particle group at us, just in case the pointer has gone stale
         ParticleGroup *pgroup = NULL;

         if (particle_group_prop && (particle_group_prop->Get(obj, &pgroup)))
         {
            pgroup->launch = launch_info;
            //            particle_group_prop->Set(obj, pgroup);
         }
      }

      cPGroupLaunchInfoPropertyBase::OnListenMsg(msg, obj, val);
   }
};

////////////////////////////////////////

static sPropertyDesc particle_launch_info_desc = 
{
   PROP_PARTICLE_LAUNCH_INFO_NAME,
   kPropertyInstantiate | kPropertyNoInherit,
   NULL, 0, 0,
   { "SFX", "Particle Launch Info" },
   kPropertyChangeLocally,
};

////////////////////////////////////////////////////////////////////////////////

char *launch_type[] = 
{
   "Bounding Box",
   "Sphere",
   "Cylinder",
};

static sFieldDesc particle_launch_info_fields[] = 
{
   { "Launch Type", kFieldTypeEnum, FieldLocation(ParticleLaunchInfo, type), kFieldFlagNone, 0, 3, 3, launch_type },
   
   { "Box Min", kFieldTypeVector, FieldLocation(ParticleLaunchInfo, loc_min), kFieldFlagNone },
   { "Box Max", kFieldTypeVector, FieldLocation(ParticleLaunchInfo, loc_max), kFieldFlagNone },

   { "Min Radius", kFieldTypeFloat, FieldLocation(ParticleLaunchInfo, min_radius), kFieldFlagNone },
   { "Max Radius", kFieldTypeFloat, FieldLocation(ParticleLaunchInfo, max_radius), kFieldFlagNone },

   { "Loc unrotated?", kFieldTypeBool, FieldLocation(ParticleLaunchInfo, loc_unrotated), kFieldFlagNone },

   { "Velocity Min", kFieldTypeVector, FieldLocation(ParticleLaunchInfo, vel_min), kFieldFlagNone },
   { "Velocity Max", kFieldTypeVector, FieldLocation(ParticleLaunchInfo, vel_max), kFieldFlagNone },

   { "Vel unrotated?", kFieldTypeBool, FieldLocation(ParticleLaunchInfo, vel_unrotated), kFieldFlagNone },

   { "Min time", kFieldTypeFloat, FieldLocation(ParticleLaunchInfo, min_time), kFieldFlagNone },
   { "Max time", kFieldTypeFloat, FieldLocation(ParticleLaunchInfo, max_time), kFieldFlagNone },
};

static sStructDesc particle_launch_info_struct =        
          StructDescBuild(ParticleLaunchInfo, kStructFlagNone, particle_launch_info_fields);

////////////////////////////////////////////////////////////////////////////////

const char *attach_type[] =
{
   "Object", 
   "Vhot",
   "Joint",
   "Submodel"
};

static sRelationDesc attach_desc =
{
   LINK_PARTICLE_ATTACHMENT_NAME,
   0,
};

static sRelationDataDesc attach_ddesc = LINK_DATA_DESC_FLAGS(sParticleAttachLinkData, kRelationDataAutoCreate);

static sFieldDesc particle_attach_data_fields[] =
{
   {"Type",     kFieldTypeEnum, FieldLocation(sParticleAttachLinkData, type),     kFieldFlagNone, 0, 4, 4, attach_type},
   {"vhot #",   kFieldTypeInt,  FieldLocation(sParticleAttachLinkData, vhot),     kFieldFlagNone},
   {"joint",    kFieldTypeEnum, FieldLocation(sParticleAttachLinkData, joint),    kFieldFlagNone, 0, 22, 22, g_pJointNames},
   {"submod #", kFieldTypeInt,  FieldLocation(sParticleAttachLinkData, submodel), kFieldFlagNone}
};

static sStructDesc particle_attach_sdesc = StructDescBuild(sParticleAttachLinkData, kStructFlagNone, particle_attach_data_fields);

const char *detail_attach_type[] =
{
   "Object",
   "Vhot",
   "Joint",
   "Submodel",
   "Subobject",
   "Transparent Decal"
};

const char *detail_attach_flag_names[] =
{
   "No Auto-Delete",
   "No Joint Rot"
};

static sRelationDesc detail_attach_desc =
{
   LINK_DETAIL_ATTACHMENT_NAME,
   0,
};

static sRelationDataDesc detail_attach_ddesc = LINK_DATA_DESC_FLAGS(sDetailAttachLinkData, kRelationDataAutoCreate);

static sFieldDesc detail_attach_data_fields[] =
{
   {"Type",             kFieldTypeEnum,   FieldLocation(sDetailAttachLinkData, type),              kFieldFlagUnsigned, 0, 6, 6, detail_attach_type},
   {"vhot/sub #",       kFieldTypeInt,    FieldLocation(sDetailAttachLinkData, vhot_or_sub),       kFieldFlagUnsigned},
   {"joint",            kFieldTypeEnum,   FieldLocation(sDetailAttachLinkData, joint),             kFieldFlagUnsigned, 0, 22, 22, g_pJointNames},
   {"rel pos",          kFieldTypeVector, FieldLocation(sDetailAttachLinkData, rel_pos),           kFieldFlagNone},
   {"rel rot",          kFieldTypeAngVec, FieldLocation(sDetailAttachLinkData, rel_rot),           kFieldFlagNone},
   {"decal plane norm", kFieldTypeInt,    FieldLocation(sDetailAttachLinkData, decal_plane_norm),  kFieldFlagUnsigned | kFieldFlagHex | kFieldFlagRGB},
   {"decal plane dist", kFieldTypeFloat,  FieldLocation(sDetailAttachLinkData, decal_plane_dist),  kFieldFlagNone},
   {"Flags",            kFieldTypeBits,   FieldLocation(sDetailAttachLinkData, flags),             kFieldFlagNone, 0, 2, 2, detail_attach_flag_names}
};

static sStructDesc detail_attach_sdesc = StructDescBuild(sDetailAttachLinkData, kStructFlagNone, detail_attach_data_fields);

#define ATTACH_QUERY_CASES  (kQCaseSetSourceKnown|kQCaseSetDestKnown)

////////////////////////////////////////////////////////////////////////////////

static BOOL has_linker(ObjID obj, void *data)
{
   ILinkQuery *query = ((IRelation *) data)->Query(LINKOBJ_WILDCARD, obj);
   BOOL result = !(query->Done());
   SafeRelease(query);
   return result;
}

void object_listen_func(ObjID obj, eObjNotifyMsg msg, void* data)
{
   if (msg != kObjNotifyCreate)
      return;
   if (!OBJ_IS_CONCRETE(obj))
      return;

   // instantiate all the objects dangling off this archetype
   ILinkQuery *query = QueryInheritedLinksSingle(attach_inv_trait, attach_inv_rel, obj, LINKOBJ_WILDCARD);
   ObjID result = OBJ_NULL;

   for(; !query->Done(); query->Next()) {
      sLink link;
      query->Link(&link);
      // instantiate a copy of link.src
      // 
      if (OBJ_IS_CONCRETE(link.dest)) {
         Warning(("ParticleGroup attached to archetype is concrete!\n"));
      } else {
         ObjID newobj = BeginObjectCreate(link.dest, kObjectConcrete);
         particle_attach_rel->AddFull(newobj, obj, query->Data());
         EndObjectCreate(newobj);
      }
   }
   SafeRelease(query);
}

static void LGAPI pgroup_listener(sPropertyListenMsg *msg, PropListenerData data)
{
   cAutoLinkQuery query(particle_attach_rel, msg->obj, LINKOBJ_WILDCARD);

   for (; !query->Done(); query->Next())
   {
      ParticleGroup *pg = ObjGetParticleGroup(msg->obj);

      if (pg)
         pg->attach_obj = query.GetDest();
   }
}

static BOOL getLinkAttachmentLocation(ObjID obj2, sParticleAttachLinkData *data, Location *loc);

static void LGAPI link_listener(sRelationListenMsg *msg, RelationListenerData dummy)
{
   if (msg->type & kListenLinkDeath)
   {
      if (OBJ_IS_CONCRETE(msg->link.source))
      {
         AutoAppIPtr(ObjectSystem);
         ParticleGroupShutdown(msg->link.source);
         // we may be deleting this link because the source obj is being deleted...
         if (pObjectSystem->Exists(msg->link.source))
            pObjectSystem->Destroy(msg->link.source);
      }

      ParticleGroup *pg = ObjGetParticleGroup(msg->link.source);
      if (pg)
         pg->attach_obj = OBJ_NULL;
   }

   if (msg->type & kListenLinkBirth)
   {
      if (OBJ_IS_CONCRETE(msg->link.source) && OBJ_IS_CONCRETE(msg->link.dest))
      {
         sParticleAttachLinkData *pData = (sParticleAttachLinkData *)(particle_attach_rel->GetData(msg->id));
         if (pData && (pData->type == kPAT_joint) && !CreatureGetMotorInterface(msg->link.dest))
            pData->type = kPAT_object;

         ObjPos *pos = ObjPosGet(msg->link.dest);
         if (pos)
         {
            Location loc;
            if (pData && pData->type != kPAT_object && ObjGetParticleGroup(msg->link.source)
                && getLinkAttachmentLocation(msg->link.dest, pData, &loc))
               ObjPosUpdate(msg->link.source, &loc.vec, &pos->fac);
            else
               ObjPosUpdate(msg->link.source, &pos->loc.vec, &pos->fac);
         }
      }
   }

   if (msg->type & (kListenLinkBirth | kListenLinkModify))
   {
      ParticleGroup *pg = ObjGetParticleGroup(msg->link.source);
      if (pg)
      {
         pg->attach_obj = msg->link.dest;
         if ((msg->type & kListenLinkModify) && OBJ_IS_CONCRETE(msg->link.source) && OBJ_IS_CONCRETE(msg->link.dest))
         {
            ObjPos *pos = ObjPosGet(msg->link.dest);
            if (pos)
            {
               sParticleAttachLinkData *pData = (sParticleAttachLinkData *)(particle_attach_rel->GetData(msg->id));
               Location loc;
               BOOL bLoc = FALSE;
               if (pData)
               {
                  if ((pData->type == kPAT_joint) && !CreatureGetMotorInterface(msg->link.dest))
                     pData->type = kPAT_object;
                  bLoc = getLinkAttachmentLocation(msg->link.dest, pData, &loc);
               }
               if (bLoc)
                  ObjPosUpdate(msg->link.source, &loc.vec, &pos->fac);
               else
                  ObjPosUpdate(msg->link.source, &pos->loc.vec, &pos->fac);
            }
         }
      }
   }
}

static sObjListenerDesc attach_listen_desc =
{
   object_listen_func, NULL
};

#ifdef EDITOR
void ParticleGroupRefreshLinks()
{
   // Iterate over all concrete objects, checking if they have particle-
   // attachement links up the hierarchy

   AutoAppIPtr_(TraitManager, pTraitMan);
   AutoAppIPtr_(ContainSys, pContainSys);
   ObjID objID;

   int num_updated_links = 0;
   int num_created_links = 0;

   mprintf("Refreshing Particle Attachment links...\n");

   for (objID = 1; objID < gMaxObjID; objID++)
   {
      ILinkQuery *arch_query = QueryInheritedLinksSingle(attach_inv_trait, attach_inv_rel, objID, LINKOBJ_WILDCARD);

      BOOL has_links = FALSE;

      for (; !arch_query->Done(); arch_query->Next())
      {
         has_links = TRUE;

         sLink arch_link;
         arch_query->Link(&arch_link);

         // Skip concretes in our archetype query; they're in our concrete query
         if (OBJ_IS_CONCRETE(arch_link.dest))
            continue;

         ILinkQuery *conc_query = particle_attach_rel->Query(LINKOBJ_WILDCARD, objID);

         // See we already have an instantiation of our current archetype link
         for (; !conc_query->Done(); conc_query->Next())
         {
            sLink conc_link;
            conc_query->Link(&conc_link);

            ObjID source_arch = pTraitMan->GetArchetype(conc_link.source);

            if ((source_arch == arch_link.dest) && 
                (memcmp(conc_query->Data(), arch_query->Data(), sizeof(sParticleAttachLinkData)) == 0))
            {
               // We've found an obj-obj match, so blow away link (it will get rebiult)
               particle_attach_rel->Remove(conc_query->ID());

               num_updated_links++;
            }
         }

         SafeRelease(conc_query);

         // Create the particle group object and link 
         #ifndef SHIP
         if (config_is_defined("ParticleRefreshSpew"))
            mprintf("  Creating particle attachement of %s on %s\n", ObjWarnName(arch_link.dest), ObjWarnName(objID));
         #endif

         num_created_links++;

         ObjID newobj = BeginObjectCreate(arch_link.dest, kObjectConcrete);
         particle_attach_rel->AddFull(newobj, objID, arch_query->Data());
         EndObjectCreate(newobj);

         // Deactivate it if its attachment is contained
         ParticleGroup *pg = ObjGetParticleGroup(newobj);
         if (pg->attach_obj && pContainSys->IsHeld(LINKOBJ_WILDCARD, pg->attach_obj) != ECONTAIN_NULL)
            ObjParticleSetActive(newobj, FALSE);
      }

      SafeRelease(arch_query);

      if (has_links)
         ObjPosUpdate(objID, &ObjPosGet(objID)->loc.vec, &ObjPosGet(objID)->fac);
   }

   mprintf(" Updated links: %d\n", num_updated_links);
   mprintf(" Created links: %d\n", num_created_links);
}        
#endif
////////////////////////////////////////////////////////////////////////////////

EXTERN void FindVhotLocation(mxs_vector *offset, ObjID obj, int vhot);

static BOOL getLinkAttachmentLocation(ObjID obj2, sParticleAttachLinkData *data, Location *loc)
{
   switch (data->type)
   {
      case kPAT_object:
      {
use_object:
         ObjPos *pos2 = ObjPosGet(obj2);
         if (pos2 == NULL) return FALSE;
         *loc = pos2->loc;
         break;
      }

      case kPAT_vhot:
      {
         if (grd_canvas == NULL || r3d_state.cur_con != NULL)
         {
            mxs_trans trans;

            if (!ObjGetVhotTrans(&trans, obj2, data->vhot, TRUE))
               goto use_object;
            loc->vec = trans.vec;
         }
         else
         {
            loc->vec.x = loc->vec.y = loc->vec.z = 0;
            FindVhotLocation(&loc->vec, obj2, data->vhot);
         }
         UpdateChangedLocation(loc);
         break;
      }

      case kPAT_joint:
      {
         loc->vec = GetCreatureJointPos(obj2, data->joint);
         UpdateChangedLocation(loc);
         break;
      }

      case kPAT_submodel:
      {
         PhysGetSubModLocation(obj2, data->submodel, &loc->vec);
         UpdateChangedLocation(loc);
         break;
      }

      default:
      {
         Warning(("Unkown particle group attachment type: %d\n", data->type));
         return FALSE;
      }
   }
   return TRUE;
}

static __forceinline BOOL getAttachmentLocation(Location *loc, ParticleGroup *pg)
{
   if (pg == NULL)
   {
      mx_zero_vec(&loc->vec);
      return FALSE;
   }

   sParticleAttachLinkData *data;
   ObjID obj2;

   ObjGetParticleAttachment(pg->obj, &obj2, &data);

   if (obj2 == OBJ_NULL) return FALSE;

   return getLinkAttachmentLocation(obj2, data, loc);
}

static void PosPropListener(ObjID obj, const ObjPos *pos, void *data)
{
   if (OBJ_IS_ABSTRACT(obj))
      return;

   // see if this object has attached particle groups
   cAutoLinkQuery query(particle_attach_rel, LINKOBJ_WILDCARD, obj);
   Location loc;
   ObjID    source;

   for (; !query->Done(); query->Next())
   {
      source = query.GetSource();

      if (getAttachmentLocation(&loc, ObjGetParticleGroup(source)))
         ObjPosUpdate(source, &loc.vec, &pos->fac);
   }
}

////////////////////////////////////////////////////////////////////////////////

void ParticleGroupPropInit(void)
{
   DetailAttachInit();
   ITraitManager *trm = AppGetObj(ITraitManager);
   IObjectSystem *obs = AppGetObj(IObjectSystem);
   AutoAppIPtr_(PropertyManager, pPropMan);
   AutoAppIPtr_(StructDescTools,pTools);
   pTools->Register(&particle_group_struct);
   pTools->Register(&particle_launch_info_struct);
   pTools->Register(&particle_attach_sdesc);

   particle_group_prop = new cParticleGroupProperty(&particle_group_desc); 
   particle_launch_info_prop = new cPGroupLaunchInfoProperty(&particle_launch_info_desc);

   particle_attach_rel = CreateStandardRelation(&attach_desc,
                              &attach_ddesc, ATTACH_QUERY_CASES);

   attach_inv_rel = particle_attach_rel->Inverse(); 
   attach_inv_trait = MakeTraitFromRelation(attach_inv_rel);

   particle_group_prop->Listen(kListenPropSet | kListenPropModify, pgroup_listener, NULL);
   
   particle_attach_rel->Listen(kListenLinkDeath | kListenLinkBirth | kListenLinkModify,
           link_listener, NULL);
   obs->Listen(&attach_listen_desc);
   SafeRelease(trm);
   SafeRelease(obs);

   ObjPosListen(PosPropListener, NULL);
}

static void ParticleAttachTerm(void)
{
   SafeRelease(particle_attach_rel);
   SafeRelease(attach_inv_trait); 
   SafeRelease(attach_inv_rel); 
}

void ParticleGroupPropTerm(void)
{
   DetailAttachTerm();
   SafeRelease(particle_group_prop);
   SafeRelease(particle_attach_rel);
   SafeRelease(attach_inv_trait); 
   SafeRelease(attach_inv_rel); 
}

ParticleGroup *ObjGetParticleGroup(ObjID obj)
{
   ParticleGroup *res;
   if (particle_group_prop->Get(obj, &res))
      return res;
   return NULL;
}

ParticleLaunchInfo *ObjGetParticleGroupLaunchInfo(ObjID obj)
{
   ParticleLaunchInfo *res;
   if (particle_launch_info_prop->Get(obj, &res))
      return res;
   return NULL;
}

BOOL ObjIsParticleGroup(ObjID obj)
{
   return particle_group_prop->IsRelevant(obj);
}

BOOL ObjParticleIsActive(ObjID obj)
{
   ParticleGroup *pg;

   return (particle_group_prop->Get(obj, &pg) && pg->active);
}

void ObjParticleSetActive(ObjID obj, BOOL active)
{
   ParticleGroup *pg;

   if (particle_group_prop->Get(obj, &pg))
   {
      if (active && !pg->active)
      {
         pg->active = active;
         if (pg->anim_type == PAT_LAUNCH_CONTINUOUS)
            pg->delete_count = 0;
      }
      else
         pg->active = active;
      particle_group_prop->Set(obj, pg);
   }
   else
      Warning(("obj %s is not a particle group, can't set active.\n", ObjWarnName(obj)));
}

void ObjGetParticleAttachment(ObjID obj, ObjID *attach_obj, sParticleAttachLinkData **data)
{
   ILinkQuery *query = particle_attach_rel->Query(obj, LINKOBJ_WILDCARD);
   sParticleAttachLinkData *result_data = NULL;
   *attach_obj = OBJ_NULL;

   for(; !query->Done(); query->Next()) {
      sLink link;
      query->Link(&link);
      if (obj == link.source)
      {
         *attach_obj = link.dest;
         *data = (sParticleAttachLinkData *)query->Data();
         break;
      }
   }
   SafeRelease(query);
}

void DetailAttachObjListen(ObjID obj, eObjNotifyMsg msg, void *data)
{
   if (msg != kObjNotifyCreate)
      return;
   if (!OBJ_IS_CONCRETE(obj))
      return;

   ILinkQuery *query = QueryInheritedLinksSingle(detail_attach_inv_trait, detail_attach_inv_rel, obj, LINKOBJ_WILDCARD);

   for (; !query->Done(); query->Next()) {
      sLink link;
      query->Link(&link);
      if (OBJ_IS_CONCRETE(link.dest)) {
         Warning(("Detail attached to archetype is concrete!\n"));
      } else {
         ObjID newobj = BeginObjectCreate(link.dest, kObjectConcrete);
         detail_attach_rel->AddFull(newobj, obj, query->Data());
         EndObjectCreate(newobj);
      }
   }
   SafeRelease(query);
}

static sObjListenerDesc detail_attach_listen_desc =
{
   DetailAttachObjListen, NULL
};

LinkID ObjGetDetailAttachment(ObjID obj, ObjID *attach_obj, sDetailAttachLinkData **data)
{
   ILinkQuery *query = detail_attach_rel->Query(obj, LINKOBJ_WILDCARD);
   *attach_obj = OBJ_NULL;

   for (; !query->Done(); query->Next())
   {
      sLink link;
      query->Link(&link);
      if (obj == link.source)
      {
         *attach_obj = link.dest;
         if (data)
            *data = (sDetailAttachLinkData *)query->Data();
         LinkID id = query->ID();
         SafeRelease(query);
         return id;
      }
   }
   SafeRelease(query);
   return 0;
}

static void ObjPosToTrans(mxs_trans *trans, const ObjPos *pos)
{
   mx_ang2mat(&trans->mat, &pos->fac);
   trans->vec = pos->loc.vec;
}

static BOOL getDetailAttachLocation(BOOL dynamic_only, const ObjPos *parent_pos, Location *loc, mxs_angvec *fac, ObjID obj)
{
   ObjID parent;
   sDetailAttachLinkData *data;
   mxs_trans parent_trans, rel, world;

   ObjGetDetailAttachment(obj, &parent, &data);
   if (parent == OBJ_NULL)
      return FALSE;

   switch (data->type)
   {
      case kDAT_vhot:
         if (!ObjGetVhotTrans(&parent_trans, parent, data->vhot_or_sub, TRUE))
            goto use_object;
         break;

      case kDAT_joint:
         if (dynamic_only)
            return FALSE;
         if (data->flags & kDAF_NoJointRot)
         {
            GetCreatureJointPosC(parent, data->joint, &parent_trans.vec);
            mx_identity_mat(&parent_trans.mat);
         }
         else
            GetCreatureJointPosAndOrient(parent, data->joint, &parent_trans.vec, &parent_trans.mat);
         break;

      case kDAT_submodel:
      {
         mxs_angvec ang;
         if (dynamic_only)
            return FALSE;
         PhysGetSubModLocAndRot(parent, data->vhot_or_sub, &parent_trans.vec, &ang);
         mx_ang2mat(&parent_trans.mat, &ang);
         break;
      }

      case kDAT_subobject:
         if (!ObjGetSubobjTrans(&parent_trans, parent, data->vhot_or_sub, TRUE))
            goto use_object;
         break;

      case kDAT_object:
      case kDAT_transparent_decal:
use_object:
         if (dynamic_only)
            return FALSE;
         ObjPosToTrans(&parent_trans, parent_pos);
         break;

      default:
         return FALSE;
   }

   mx_ang2mat(&rel.mat, &data->rel_rot);
   rel.vec = data->rel_pos;
   mx_mul_trans(&world, &parent_trans, &rel);
   loc->vec = world.vec;
   UpdateChangedLocation(loc);
   mx_mat2ang(fac, &world.mat);
   return TRUE;
}

static void LGAPI detail_link_listener(sRelationListenMsg *msg, RelationListenerData dummy)
{
   if (msg->type & kListenLinkDeath)
   {
      if (msg->link.dest > 0)
      {
         detail_attach_objs[msg->link.dest / 32] &= ~(1 << (msg->link.dest & 31));
         detail_decal_objs[msg->link.dest / 32] &= ~(1 << (msg->link.dest & 31));
      }
      if (msg->link.source > 0)
      {
         sDetailAttachLinkData *pData = (sDetailAttachLinkData *)(detail_attach_rel->GetData(msg->id));
         if (pData->flags & kDAF_NoAutoDelete)
         {
            if (pData->type == kDAT_transparent_decal)
               RefProp->Delete(msg->link.source);
         }
         else
         {
            AutoAppIPtr(ObjectSystem);
            if (pObjectSystem->Exists(msg->link.source))
               pObjectSystem->Destroy(msg->link.source);
         }
      }
   }
   else if (msg->type & kListenLinkBirth)
   {
      if (msg->link.source > 0 && msg->link.dest > 0)
      {
         detail_attach_objs[msg->link.dest / 32] |= 1 << (msg->link.dest & 31);

         sDetailAttachLinkData *pData = (sDetailAttachLinkData *)(detail_attach_rel->GetData(msg->id));
         if ((pData->type == kDAT_joint) && !CreatureGetMotorInterface(msg->link.dest))
            pData->type = kDAT_object;
         else if (pData->type == kDAT_transparent_decal)
            detail_decal_objs[msg->link.dest / 32] |= 1 << (msg->link.dest & 31);

         Location loc;
         mxs_angvec fac;
         if (getDetailAttachLocation(FALSE, ObjPosGet(msg->link.dest), &loc, &fac, msg->link.source))
            ObjPosUpdate(msg->link.source, &loc.vec, &fac);
      }
   }
   else if (msg->type & kListenLinkModify)
   {
      if (msg->link.source > 0 && msg->link.dest > 0)
      {
         Location loc;
         mxs_angvec fac;
         if (getDetailAttachLocation(FALSE, ObjPosGet(msg->link.dest), &loc, &fac, msg->link.source))
            ObjPosUpdate(msg->link.source, &loc.vec, &fac);

         sDetailAttachLinkData *pData = (sDetailAttachLinkData *)(detail_attach_rel->GetData(msg->id));
         if (pData->type == kDAT_transparent_decal)
            detail_decal_objs[msg->link.dest / 32] |= 1 << (msg->link.dest & 31);
         else
            detail_decal_objs[msg->link.dest / 32] &= ~(1 << (msg->link.dest & 31));
      }
   }
}

static void DetailAttachUpdate(ObjID obj, const ObjPos *pos, BOOL dynamic_only)
{
   cAutoLinkQuery query(detail_attach_rel, LINKOBJ_WILDCARD, obj);
   Location loc;
   mxs_angvec fac;

   for (; !query->Done(); query->Next())
   {
      ObjID source = query.GetSource();
      if (source > 0 && getDetailAttachLocation(dynamic_only, pos, &loc, &fac, source))
         ObjPosUpdate(source, &loc.vec, &fac);
   }
}

static void DetailPosPropListener(ObjID obj, const ObjPos *pos, void *data)
{
   if (OBJ_IS_ABSTRACT(obj))
      return;
   DetailAttachUpdate(obj, pos, FALSE);
}

void DetailAttachRebuildBitsets(void)
{
   cAutoLinkQuery query(detail_attach_rel, LINKOBJ_WILDCARD, LINKOBJ_WILDCARD);

   for (; !query->Done(); query->Next())
   {
      ObjID dest = query.GetDest();
      if (dest > 0)
      {
         detail_attach_objs[dest / 32] |= 1 << (dest & 31);
         if (((sDetailAttachLinkData *)query->Data())->type == kDAT_transparent_decal)
            detail_decal_objs[dest / 32] |= 1 << (dest & 31);
      }
   }
}

static void DetailAttachInit(void)
{
   ITraitManager *trm = AppGetObj(ITraitManager);
   IObjectSystem *obs = AppGetObj(IObjectSystem);
   AutoAppIPtr_(PropertyManager, pPropMan);
   AutoAppIPtr_(StructDescTools, pTools);
   pTools->Register(&detail_attach_sdesc);

   detail_attach_rel = CreateStandardRelation(&detail_attach_desc,
                              &detail_attach_ddesc, ATTACH_QUERY_CASES);

   detail_attach_inv_rel = detail_attach_rel->Inverse();
   detail_attach_inv_trait = MakeTraitFromRelation(detail_attach_inv_rel);

   detail_attach_rel->Listen(kListenLinkDeath | kListenLinkBirth | kListenLinkModify,
           detail_link_listener, NULL);
   obs->Listen(&detail_attach_listen_desc);
   SafeRelease(trm);
   SafeRelease(obs);

   ObjPosListen(DetailPosPropListener, NULL);
}

static void DetailAttachTerm(void)
{
   SafeRelease(detail_attach_rel);
   SafeRelease(detail_attach_inv_trait);
   SafeRelease(detail_attach_inv_rel);
}

void ObjGetAttachedParticleGroups(ObjID obj, ObjID *objs, int *count)
{
   if (obj > 0 && !(detail_attach_objs[obj / 32] & (1 << (obj & 31))))
   {
      *objs = OBJ_NULL;
      *count = 0;
      return;
   }

   ILinkQuery *query = detail_attach_rel->Query(LINKOBJ_WILDCARD, obj);
   int max = *count;
   *objs = OBJ_NULL;
   *count = 0;

   for (; !query->Done(); query->Next())
   {
      sLink link;
      query->Link(&link);
      if (obj == link.dest)
      {
         *objs++ = link.source;
         if ((*count)++ >= max)
            break;
      }
   }
   SafeRelease(query);
}

void ObjGetParticleAttachedGroups(ObjID obj, ObjID *objs, int *count)
{
   sParticleAttachLinkData **datas = NULL;
   ILinkQuery *query = particle_attach_rel->Query(LINKOBJ_WILDCARD, obj);
   int max = *count;
   *objs = OBJ_NULL;
   *count = 0;

   for (; !query->Done(); query->Next())
   {
      sLink link;
      query->Link(&link);
      if (obj == link.dest)
      {
         *objs++ = link.source;
         if (datas)
            *datas++ = (sParticleAttachLinkData *)query->Data();
         if ((*count)++ >= max)
            break;
      }
   }
   SafeRelease(query);
}

void ObjGetDetailAttachments(ObjID obj, ObjID *objs, sDetailAttachLinkData **datas, int *count)
{
   if (obj > 0 && !(detail_decal_objs[obj / 32] & (1 << (obj & 31))))
   {
      *objs = OBJ_NULL;
      *count = 0;
      return;
   }

   ILinkQuery *query = detail_attach_rel->Query(LINKOBJ_WILDCARD, obj);
   int max = *count;
   *objs = OBJ_NULL;
   *count = 0;

   for (; !query->Done(); query->Next())
   {
      sLink link;
      query->Link(&link);
      if (obj == link.dest)
      {
         sDetailAttachLinkData *data = (sDetailAttachLinkData *)query->Data();
         if (data->type == kDAT_transparent_decal)
         {
            BOOL has_refs = TRUE;
            RefProp->Get(link.source, &has_refs);
            if (!has_refs)
            {
               *objs++ = link.source;
               *datas++ = data;
               if ((*count)++ >= max)
                  break;
            }
         }
      }
   }
   SafeRelease(query);
}

void ObjUpdateDetailAttachments(ObjID obj)
{
   if (obj > 0 && (detail_attach_objs[obj / 32] & (1 << (obj & 31))))
   {
      ObjPos *pos = ObjPosGet(obj);
      if (pos)
         DetailAttachUpdate(obj, pos, TRUE);
   }
}

void ObjSetParticleGroup(ObjID obj, ParticleGroup *val)
{
   particle_group_prop->Set(obj,val); 
   return;
}

static ulong pack_decal_norm_elem(double v)
{
   if (v == 0)
      return 0;
   int i = v * 256.0;
   if (i > 511)
      i = 511;
   else if (i < -512)
      i = -512;
   return (ushort)i;
}

static ulong pack_decal_norm(const mxs_vector *norm)
{
   ulong x = pack_decal_norm_elem(norm->x);
   ulong y = pack_decal_norm_elem(norm->y);
   ulong z = pack_decal_norm_elem(norm->z);
   return ((((x << 10) | y) << 10) | z) << 2;
}

BOOL DetailAttachCalcRelTransform(ObjID child, ObjID parent, sDetailAttachLinkData *data)
{
   mx_zero_vec(&data->rel_pos);
   mx_mk_angvec(&data->rel_rot, 0, 0, 0);

   ObjPos *child_pos = ObjPosGet(child);
   ObjPos *parent_pos = ObjPosGet(parent);
   if (!child_pos || !parent_pos)
      return FALSE;

   mxs_trans parent_trans, child_trans, inv_parent, rel;
   mxs_trans sub_trans, inv_sub;

   mx_ang2mat(&parent_trans.mat, &parent_pos->fac);
   parent_trans.vec = parent_pos->loc.vec;
   mx_ang2mat(&child_trans.mat, &child_pos->fac);
   child_trans.vec = child_pos->loc.vec;
   mx_transpose_trans(&inv_parent, &parent_trans);

   switch (data->type)
   {
      case kDAT_object:
      case kDAT_transparent_decal:
         data->vhot_or_sub = 0;
         data->joint = 0;
         break;

      case kDAT_vhot:
         data->joint = 0;
         if (ObjGetVhotTrans(&sub_trans, parent, data->vhot_or_sub, FALSE))
         {
            mx_transpose_trans(&inv_sub, &sub_trans);
            mx_mul_trans(&sub_trans, &inv_parent, &child_trans);
            mx_mul_trans(&rel, &inv_sub, &sub_trans);
            data->rel_pos = rel.vec;
            mx_mat2ang(&data->rel_rot, &rel.mat);
            return TRUE;
         }
         break;

      case kDAT_joint:
         data->vhot_or_sub = 0;
         if (data->flags & kDAF_NoJointRot)
         {
            GetCreatureJointPosC(parent, data->joint, &parent_trans.vec);
            mx_identity_mat(&parent_trans.mat);
            mx_transpose_trans(&inv_parent, &parent_trans);
         }
         else
         {
            GetCreatureJointPosAndOrient(parent, data->joint, &parent_trans.vec, &parent_trans.mat);
            mx_transpose_trans(&inv_parent, &parent_trans);
         }
         break;

      case kDAT_submodel:
      {
         mxs_angvec ang;
         data->joint = 0;
         PhysGetSubModLocAndRot(parent, data->vhot_or_sub, &parent_trans.vec, &ang);
         mx_ang2mat(&parent_trans.mat, &ang);
         mx_transpose_trans(&inv_parent, &parent_trans);
         break;
      }

      case kDAT_subobject:
         data->joint = 0;
         if (ObjGetSubobjTrans(&sub_trans, parent, data->vhot_or_sub, FALSE))
         {
            mx_transpose_trans(&inv_sub, &sub_trans);
            mx_mul_trans(&sub_trans, &inv_parent, &child_trans);
            mx_mul_trans(&rel, &inv_sub, &sub_trans);
            data->rel_pos = rel.vec;
            mx_mat2ang(&data->rel_rot, &rel.mat);
            return TRUE;
         }
         break;

      default:
         return FALSE;
   }

   mx_mul_trans(&rel, &inv_parent, &child_trans);
   data->rel_pos = rel.vec;
   mx_mat2ang(&data->rel_rot, &rel.mat);

   if (data->type != kDAT_transparent_decal || data->decal_plane_norm != 0)
      return TRUE;

   mxs_vector bmin, bmax;
   if (ObjGetObjRelBBox(parent, &bmin, &bmax))
   {
      double dmin = fabs(data->rel_pos.x - bmax.x);
      double d;
      int best = 0;

      d = fabs(data->rel_pos.y - bmax.y);
      if (d < dmin)
      {
         dmin = d;
         best = 1;
      }
      d = fabs(data->rel_pos.z - bmax.z);
      if (d < dmin)
      {
         dmin = d;
         best = 2;
      }
      d = fabs(-data->rel_pos.x - bmin.x);
      if (d < dmin)
      {
         dmin = d;
         best = 3;
      }
      d = fabs(-data->rel_pos.y - bmin.y);
      if (d < dmin)
      {
         dmin = d;
         best = 4;
      }
      d = fabs(-data->rel_pos.z - bmin.z);
      if (d < dmin)
         best = 5;

      mxs_vector norm;
      mx_zero_vec(&norm);
      if (best < 3)
      {
         norm.el[best] = 1.0;
         data->decal_plane_norm = pack_decal_norm(&norm);
         data->decal_plane_dist = (data->rel_pos.el[best] > bmax.el[best]) ? bmax.el[best] : data->rel_pos.el[best];
      }
      else
      {
         int axis = best - 3;
         norm.el[axis] = -1.0;
         data->decal_plane_norm = pack_decal_norm(&norm);
         data->decal_plane_dist = (data->rel_pos.el[axis] < bmin.el[axis]) ? bmin.el[axis] : data->rel_pos.el[axis];
      }
   }
   ObjSetHasRefs(child, FALSE);
   return TRUE;
}

EXTERN void UpdateBitmapAnimations(int time);
EXTERN void pgroup_show_counts(void);

#define LAUNCHING(x)  \
               ((x) == PAT_LAUNCH_ONE_SHOT || (x) == PAT_LAUNCH_CONTINUOUS)


DECLARE_TIMER(PGRP_Total, Average);
EXTERN void ParticleGroupUpdate(void)
{
   AUTO_TIMER(PGRP_Total);

   AutoAppIPtr_(DamageModel, pDmgModel);
   AutoAppIPtr_(ObjectSystem, pObjSys);

   cDynArray<ObjID> deferredSlayList;

   sPropertyObjIter iter;
   ObjID obj;

   particle_group_prop->IterStart(&iter);
   while (particle_group_prop->IterNext(&iter, &obj)) {
      if (OBJ_IS_CONCRETE(obj)) {
         
         ParticleGroup *pg = ObjGetParticleGroup(obj);

         if (LAUNCHING(pg->anim_type) || pg->active) {
            if (ParticleGroupSim(obj)) {
               deferredSlayList.Append(obj);
               continue;
            }
         }

         BOOL force_unreffed = FALSE;

		 if (!pg->force_match_unrefs)
		 {
			 if (pg->attach_obj != OBJ_NULL)
				 if (!ObjHasRefs(pg->attach_obj))
				 {
					 if (ObjHasRefs(obj))
						 ObjSetHasRefs(obj, FALSE);
					 force_unreffed = TRUE;
				 }
		 }

         if (!pg->ignore_attach_refs)
         {
            if ((pg->motion_type == PGMT_OBJECT_TRAILING) ||
                (pg->motion_type == PGMT_OBJECT_ATTACHED))
            {
               if (pg->attach_obj != OBJ_NULL)
               {
                  if (!ObjHasRefs(pg->attach_obj))
                  {
                     if (ObjHasRefs(obj))
                        ObjSetHasRefs(obj, FALSE);
                     force_unreffed = TRUE;
                  }
               }
            }
         }

         if (!force_unreffed)
         {
            if (LAUNCHING(pg->anim_type)) {
               if (ObjHasRefs(obj)) {
                  if (!pg->active && pg->pl.n == 0)
                     ObjSetHasRefs(obj, FALSE);
               } else {
                  if (pg->active || pg->pl.n != 0)
                     ObjSetHasRefs(obj, TRUE);
               }
            } else {
               if (ObjHasRefs(obj)) {
                  if (!pg->active)
                     ObjSetHasRefs(obj, FALSE);
               } else {
                  if (pg->active)
                     ObjSetHasRefs(obj, TRUE);
               }
            }
         }
      }
   }

   // technically, we should call Set on the property since
   // we probably updated it, but unfortunately, if we did,
   // we'd get a modify message on the property, which would
   // make us think we'd editted it, because we're fools
   particle_group_prop->IterStop(&iter);

   pObjSys->Lock();
   for (int i=0; i<deferredSlayList.Size(); i++)
      pDmgModel->SlayObject(deferredSlayList[i], OBJ_NULL);
   pObjSys->Unlock();
   
   deferredSlayList.SetSize(0);

   // umm, this is a hack
   UpdateBitmapAnimations(GetSimFrameTime());

#ifndef SHIP
   pgroup_show_counts();
#endif
}

#ifndef SHIP
EXTERN void ParticleGroupCountSim(void)
{
   int n;
   sPropertyObjIter iter;
   ObjID obj;

   mprintf("ALWAYS SIM PARTICLE GROUP ANALYSIS\n");
   particle_group_prop->IterStart(&iter);
   while (particle_group_prop->IterNext(&iter, &obj)) {
      if (!OBJ_IS_CONCRETE(obj)) {
         ParticleGroup *pg = ObjGetParticleGroup(obj);
         if (pg->always_simulate)
            mprintf("ObjID %d is set to always sim %d particles\n", obj, pg->n);
      }
   }
   particle_group_prop->IterStop(&iter);

   n = 0;
   particle_group_prop->IterStart(&iter);
   while (particle_group_prop->IterNext(&iter, &obj)) {
      if (OBJ_IS_CONCRETE(obj)) {
         ParticleGroup *pg = ObjGetParticleGroup(obj);
         if (pg->attach_obj == OBJ_NULL && pg->always_simulate)
            mprintf("ObjID %d is set to always sim %d particles\n", obj, pg->n);
         if (pg->always_simulate)
            n += pg->n;
      }
   }
   particle_group_prop->IterStop(&iter);
   mprintf("Total of %d concrete always-sim particles\n", n);
}
#endif


EXTERN void ParticleGroupEnterMode(void)
{
   sPropertyObjIter iter;
   ObjID obj;

   ParticleGroupUpdateModeStart();
   particle_group_prop->IterStart(&iter);
   while (particle_group_prop->IterNext(&iter, &obj))
      if (OBJ_IS_CONCRETE(obj))
         ParticleGroupUpdateMode(obj);
   particle_group_prop->IterStop(&iter);
}

EXTERN void ParticleGroupExitMode(void)
{
   ParticleGroupUpdateModeFinish(); 
}

///////////////////////////////////////////////

EXTERN void ParticleGroupCreateFromArchetype(ObjID archetypeID, ObjID ownerID)
{
   ILinkQuery *pQuery = QueryInheritedLinksSingle(attach_inv_trait, attach_inv_rel, archetypeID, LINKOBJ_WILDCARD);

   while (!pQuery->Done())
   {
      sLink link;
      pQuery->Link(&link);
      // instantiate a copy of link.src
      if (OBJ_IS_CONCRETE(link.dest)) 
         Warning(("ParticleGroup attached to archetype is concrete!\n"));
      else 
      {
         AutoAppIPtr(ObjectSystem);
         ObjID newobj = pObjectSystem->BeginCreate(link.dest, kObjectConcrete);
         particle_attach_rel->AddFull(newobj, ownerID, pQuery->Data());
         pObjectSystem->EndCreate(newobj);
      }
      pQuery->Next();
   }
   SafeRelease(pQuery);

}

///////////////////////////////////////////////

EXTERN void ParticleGroupDestroyAttached(ObjID ownerID)
{
   ILinkQuery *pQuery = attach_inv_rel->Query(ownerID, LINKOBJ_WILDCARD);

   while (!pQuery->Done())
   {
      sLink link;
      pQuery->Link(&link);
      if (OBJ_IS_CONCRETE(link.dest)) 
      {
         AutoAppIPtr(ObjectSystem);
         pObjectSystem->Destroy(link.dest);
      }
      pQuery->Next();
   }
   SafeRelease(pQuery);

}

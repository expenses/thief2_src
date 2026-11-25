public:
   STDMETHOD_(void, Init)()
   {
      m_pChangeMetaPropMsg = new cNetMsg(&g_ChangeMetaPropDesc);
   }

   STDMETHOD_(void, End)()
   {
      delete m_pChangeMetaPropMsg;
   }

   STDMETHOD_(object,BeginCreate)(object sobj)
   {
      ObjID obj = ScriptObjID(sobj); 
      AssertMsg(ObjSys()->Exists(obj),"Cloning a non-existent object!");
      return ObjSys()->BeginCreate(obj,kObjectConcrete); 
   }

   STDMETHOD(EndCreate)(object obj)
   {
      return ObjSys()->EndCreate(ScriptObjID(obj)); 
   }

   STDMETHOD_(object,Create)(object sobj)
   {
      ObjID obj = ScriptObjID(sobj);
      AssertMsg(ObjSys()->Exists(obj),"Cloning a non-existent object!");
      return ObjSys()->Create(obj,kObjectConcrete); 
   }

   STDMETHOD(Destroy)(object obj)
   {
      return ObjSys()->Destroy(ScriptObjID(obj)); 
   }

   STDMETHOD_(boolean,Exists)(object obj)
   {
      return ObjSys()->Exists(ScriptObjID(obj)); 
   }

   STDMETHOD(SetName)(object obj, const char* name)
   {

      return ObjSys()->NameObject(ScriptObjID(obj),name);
   }

   STDMETHOD_(string,GetName)(object obj)
   {
      return ObjSys()->GetName(ScriptObjID(obj)); 
   }

   STDMETHOD_(object,Named)(const char* name)
   {
      return ObjSys()->GetObjectNamed(name);
   }

   STDMETHOD(SetTransience)(object obj, boolean is_transient)
   {
      return ObjSys()->SetObjTransience(ScriptObjID(obj),is_transient); 
   }

   STDMETHOD_(boolean,IsTransient)(object obj)
   {
      return ObjSys()->ObjIsTransient(ScriptObjID(obj)); 
   }

   STDMETHOD(AddMetaProperty)(object obj, object metaprop) 
   {
#ifdef NEW_NETWORK_ENABLED
      m_pChangeMetaPropMsg->Send(OBJ_NULL, 
                                 ScriptObjID(obj),
                                 ScriptObjID(metaprop),
                                 TRUE);
      return S_OK;
#else
      return TraitMan()->AddObjMetaProperty(ScriptObjID(obj),ScriptObjID(metaprop)); 
#endif
   }

#ifdef OBJECT_SRV_T1
   STDMETHOD(RemoveMetaProperty)(object obj, object metaprop) 
   {
      if (g_bRecordRemovedMetaProps)
      {
         sRemovedMetaProp &removed = g_RemovedMetaProps[g_nRemovedMetaProps++ & (MAX_REMOVED_METAPROPS - 1)];
         removed.obj = ScriptObjID(obj);
         removed.metaprop = ScriptObjID(metaprop);
      }
      m_pChangeMetaPropMsg->Send(OBJ_NULL, 
                                 ScriptObjID(obj),
                                 ScriptObjID(metaprop),
                                 FALSE);
      return S_OK;
   }

   STDMETHOD_(boolean,HasMetaProperty)(object obj, object metaprop) 
   {
      if (g_bRecordRemovedMetaProps && g_nRemovedMetaProps)
      {
         sRemovedMetaProp *pRemoved = g_RemovedMetaProps;
         int n = g_nRemovedMetaProps;
         if (n >= MAX_REMOVED_METAPROPS)
            n = MAX_REMOVED_METAPROPS;
         for (int i = 0; i < n; i++, pRemoved++)
            if (pRemoved->obj == ScriptObjID(obj) && pRemoved->metaprop == ScriptObjID(metaprop))
               return FALSE;
      }
      return TraitMan()->ObjHasDonorIntrinsically(ScriptObjID(obj),ScriptObjID(metaprop)); 
   }

#else
   STDMETHOD(RemoveMetaProperty)(object obj, object metaprop) 
   {
#ifdef NEW_NETWORK_ENABLED
      m_pChangeMetaPropMsg->Send(OBJ_NULL, 
                                 ScriptObjID(obj),
                                 ScriptObjID(metaprop),
                                 FALSE);
      return S_OK;
#else
      return TraitMan()->RemoveObjMetaProperty(ScriptObjID(obj),ScriptObjID(metaprop)); 
#endif
   }

   STDMETHOD_(boolean,HasMetaProperty)(object obj, object metaprop) 
   {
      return TraitMan()->ObjHasDonorIntrinsically(ScriptObjID(obj),ScriptObjID(metaprop)); 
   }

#endif
   STDMETHOD_(boolean,InheritsFrom)(object obj, object donor) 
   {
      return TraitMan()->ObjHasDonor(ScriptObjID(obj),ScriptObjID(donor));
   }

#define DEGREES2ANG(x) (mxs_ang)(((long)((x) * MX_ANG_PI))/180)
#define ANG2DEGREES(x) (((mxs_real)(x) * 180)/MX_ANG_PI)

   STDMETHOD(Teleport)(object obj, const vector ref position, const vector ref facing, object ref_frame) 
   {
      mxs_angvec fac = { DEGREES2ANG(facing.x), DEGREES2ANG(facing.y), DEGREES2ANG(facing.z) }; 
      return GameTools()->TeleportObject(obj,&position,&fac,ref_frame); 
   }

   STDMETHOD_(vector,Position)(object obj)
   {
      ObjPos* pos = ObjPosGet(obj);
      if (!pos)
         return vector(0,0,0);
      return pos->loc.vec; 
   }

   STDMETHOD_(vector,Facing)(object obj)
   {
      ObjPos* pos = ObjPosGet(obj);
      if (!pos)
         return vector(0,0,0);
      mxs_angvec& ang = pos->fac; 
      return vector(ANG2DEGREES(ang.tx),ANG2DEGREES(ang.ty),ANG2DEGREES(ang.tz)); 
   }

   STDMETHOD_(boolean,IsPositionValid)(object obj)
   {
      return (boolean)IsCreaturePositionValid(obj);
   }

   // Object Searching
   STDMETHOD_(object,FindClosestObjectNamed)(ObjID objId, const char* name)
   {
      // Basis of this stuff is from Mahk's radiag8r.cpp code.
      return object(FindTheClosestObjectNamed(objId, name));
   }

   STDMETHOD_(integer, AddMetaPropertyToMany)(object metaprop, const string ref ToSet)
   {
      cObjListParser   parser;
      cDynArray<ObjID> objs;
      ObjID            metaPropID = ScriptObjID(metaprop);
      
      if (!metaPropID)
         return 0;
      
      parser.Parse(ToSet, &objs);

      for (int i = 0; i < objs.Size(); i++) {
#ifdef NEW_NETWORK_ENABLED
         m_pChangeMetaPropMsg->Send(OBJ_NULL, 
                                    ScriptObjID(objs[i]),
                                    ScriptObjID(metaPropID),
                                    TRUE);
#else
         TraitMan()->AddObjMetaProperty(objs[i], metaPropID);
#endif
      }
      
      return objs.Size();
   }
   
   STDMETHOD_(integer, RemoveMetaPropertyFromMany)(object metaprop, const string ref FromSet)
   {
      cObjListParser   parser;
      cDynArray<ObjID> objs;
      ObjID            metaPropID = ScriptObjID(metaprop);
      
      if (!metaPropID)
         return 0;

      parser.Parse(FromSet, &objs);

      for (int i = 0; i < objs.Size(); i++) {
#ifdef NEW_NETWORK_ENABLED
         m_pChangeMetaPropMsg->Send(OBJ_NULL, 
                                    ScriptObjID(objs[i]),
                                    ScriptObjID(metaPropID),
                                    FALSE);
#else
         TraitMan()->RemoveObjMetaProperty(objs[i], metaPropID);
#endif
      }
      
      return objs.Size();
   }

   // misc useful thing to be able to ask about objects
   STDMETHOD_(boolean, RenderedThisFrame)(object scr_obj)
   {
      ObjID obj = ScriptObjID(scr_obj);
      return rendobj_object_visible(obj);
   }

   STDMETHOD_(vector,ObjectToWorld)(object obj, const vector ref obj_pos)
   {
      ObjPos* pos = ObjPosGet(obj);
      Assert_(pos!=NULL);
      if (!pos)
         return obj_pos;

      vector result(0,0,0);
      mxs_matrix m1, m2;
      mxs_trans t;
      mxs_vector scale;
      mx_mk_rot_z_mat(&m1, pos->fac.tz);
      mx_rot_y_mat(&m2, &m1, pos->fac.ty);
      mx_rot_x_mat(&t.mat, &m2, pos->fac.tx);
      t.vec = pos->loc.vec;
      if (ObjGetScale(obj, &scale))
      {
         mxs_vector scaled;
         scaled.x = obj_pos.x * scale.x;
         scaled.y = obj_pos.y * scale.y;
         scaled.z = obj_pos.z * scale.z;
         mx_trans_mul_vec(&result, &t, &scaled);
      }
      else
         mx_trans_mul_vec(&result, &t, &obj_pos);
      return result;
   }

   STDMETHOD_(vector,WorldToObject)(object obj, const vector ref world_pos)
   {
      ObjPos* pos = ObjPosGet(obj);
      Assert_(pos!=NULL);
      if (!pos)
         return world_pos;

      vector result(0,0,0);
      mxs_matrix m1, m2;
      mxs_trans t;
      mxs_vector scale;
      mx_mk_rot_z_mat(&m1, pos->fac.tz);
      mx_rot_y_mat(&m2, &m1, pos->fac.ty);
      mx_rot_x_mat(&t.mat, &m2, pos->fac.tx);
      t.vec = pos->loc.vec;
      if (ObjGetScale(obj, &scale))
      {
         mxs_vector local;
         mx_trans_tmul_vec(&local, &t, &world_pos);
         if (scale.x != 0)
            scale.x = 1.0 / scale.x;
         if (scale.y != 0)
            scale.y = 1.0 / scale.y;
         if (scale.z != 0)
            scale.z = 1.0 / scale.z;
         result.x = local.x * scale.x;
         result.y = local.y * scale.y;
         result.z = local.z * scale.z;
      }
      else
         mx_trans_tmul_vec(&result, &t, &world_pos);
      return result;
   }

   STDMETHOD_(boolean,CalcRelTransform)(object parent_obj, object child_obj, vector ref rel_pos, vector ref rel_facing, int rel_type, int sub_or_vhot_or_joint)
   {
      sDetailAttachLinkData data;
      data.type = kDAT_object;
      memset(&data.joint, 0, sizeof(data) - 1);

      switch (rel_type)
      {
         case RelObject:
            data.type = kDAT_object;
            break;
         case RelJoint:
            data.type = kDAT_joint;
            data.joint = sub_or_vhot_or_joint;
            break;
         case RelVHot:
            data.type = kDAT_vhot;
            data.vhot_or_sub = sub_or_vhot_or_joint;
            break;
         case RelSubObject:
            data.type = kDAT_subobject;
            data.vhot_or_sub = sub_or_vhot_or_joint;
            break;
         case RelSubPhysModel:
            data.type = kDAT_submodel;
            data.vhot_or_sub = sub_or_vhot_or_joint;
            break;
         default:
            return FALSE;
      }

      if (!DetailAttachCalcRelTransform(ScriptObjID(child_obj), ScriptObjID(parent_obj), &data))
         return FALSE;

      rel_pos = data.rel_pos;
      rel_facing = vector(ANG2DEGREES(data.rel_rot.tx), ANG2DEGREES(data.rel_rot.ty), ANG2DEGREES(data.rel_rot.tz));
      return TRUE;
   }

   STDMETHOD_(object, Archetype)(object scr_obj)
   {
      return TraitMan()->GetArchetype(ScriptObjID(scr_obj));
   }

protected:
   cNetMsg *m_pChangeMetaPropMsg;

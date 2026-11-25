public:
   STDMETHOD_(void, Init)()
   {
      g_pControlPositionMsg = new cNetMsg(&sControlPositionDesc);
   }

   STDMETHOD_(void, End)()
   {
      delete g_pControlPositionMsg;
   }

   // Subsribe an object to message types
   STDMETHOD(SubscribeMsg)(object phys_obj, int message_types)
   {
      Assert_(pPhysSubscribeService);
      pPhysSubscribeService->Subscribe(phys_obj, message_types);

      return TRUE;
   }

   // Unsubscribe an object to message types
   STDMETHOD(UnsubscribeMsg)(object phys_obj, int message_types) 
   {
      Assert_(pPhysSubscribeService);
      pPhysSubscribeService->Unsubscribe(phys_obj, message_types);

      return TRUE;
   }

   STDMETHOD_(object,LaunchProjectile)(object launcher, object proj, real power, integer flags, const vector ref add_vel) 
   {
      return launchProjectile(launcher,proj,power,flags,&add_vel,NULL,NULL); 
   }

   STDMETHOD(SetVelocity)(object obj, const vector ref vel)
   {
      // Setting velocities from scripts wants to be initially clear from the
      // effects of friction, so we break all contacts.  
      cPhysModel *pModel = g_PhysModels.GetActive(obj);
      if (pModel)
      {
         for (int i=0; i<pModel->NumSubModels(); i++)
         {
            pModel->DestroyAllTerrainContacts(i);
            DestroyAllObjectContacts(obj, i, pModel);
         }
      }
      PhysSetVelocity(obj, (mxs_vector*)&vel);
      return S_OK;
   }
   STDMETHOD(GetVelocity)(object obj, vector ref vel)
   {
      PhysGetVelocity(obj, &vel);
      return S_OK;
   }

   STDMETHOD(SetGravity)(object obj, float gravity)
   {
      PhysSetGravity(obj, gravity);
      return S_OK;
   }
   STDMETHOD_(float, GetGravity)(object obj)
   {
      return PhysGetGravity(obj);
   }

   STDMETHOD_(BOOL, HasPhysics)(object obj)
   {
      return PhysObjHasPhysics(obj);
   }

   STDMETHOD_(BOOL, IsSphere)(object obj)
   {
      cPhysModel *pModel;

      if ((pModel = g_PhysModels.Get(obj)) != NULL)
      {
         ePhysModelType type = pModel->GetType(0);
         return ((type == kPMT_Sphere) || (type == kPMT_Point) || (type == kPMT_SphereHat));
      }
      return FALSE;
   }

   STDMETHOD_(BOOL, IsOBB)(object obj)
   {
      cPhysModel *pModel;

      if ((pModel = g_PhysModels.Get(obj)) != NULL)
      {
         ePhysModelType type = pModel->GetType(0);
         return (type == kPMT_OBB);
      }
      return FALSE;
   }

   STDMETHOD(ControlCurrentLocation)(object obj)
   {
      if (ObjID(obj) != OBJ_NULL)
      {
         PhysControlLocation(obj, &(ObjPosGet(obj)->loc.vec));
         return S_OK;
      }
      return E_FAIL;
   }

   STDMETHOD(ControlCurrentRotation)(object obj)
   {
      if (ObjID(obj) != OBJ_NULL)
      {
         PhysControlRotation(obj, &(ObjPosGet(obj)->fac));
         return S_OK;
      }
      return E_FAIL;
   }

   STDMETHOD(ControlCurrentPosition)(object obj)
   {
      if (ObjID(obj) != OBJ_NULL)
      {
         ControlCurrentLocation(obj);
         ControlCurrentRotation(obj);
         g_pControlPositionMsg->Send(OBJ_NULL, obj);
         return S_OK;
      }
      return E_FAIL;
   }

#ifndef PHYS_SRV_T1
   STDMETHOD(ControlVelocity)(object obj, const vector ref vel)
   {
      PhysControlVelocity(obj, (mxs_vector*)&vel);
      return S_OK;
   }
#endif

#ifndef PHYS_SRV_T1
   STDMETHOD(StopControlVelocity)(object obj)
   {
      PhysStopControlVelocity(obj);
      return S_OK;
   }
#endif

   STDMETHOD(DeregisterModel)(object obj)
   {
      if (ObjID(obj) != OBJ_NULL)
      {
         PhysDeregisterModel(obj);
         return S_OK;
      }
      return E_FAIL;
   }

   STDMETHOD_(void, PlayerMotionSetOffset)(int subModel, vector ref offset)
   {
      ::PlayerMotionSetOffset(subModel, &offset);         
   }

   STDMETHOD(Activate)(const object obj)
   {
      cPhysModel *pModel;

      if ((pModel = g_PhysModels.Get(ObjID(obj))) != NULL)
      {
         pModel->Activate();
         return S_OK;
      }
      return E_FAIL;
   }

   STDMETHOD_(BOOL, ValidPos)(const object obj)
   {
      return PhysObjValidPos(ObjID(obj), NULL);
   }

   STDMETHOD_(BOOL, IsRope)(const object ref obj)
   {
      if (ObjID(obj) && PhysObjIsRope(ObjID(obj)))
         return TRUE;
      return FALSE;
   }

   STDMETHOD_(void, GetClimbingObject)(const object ref climber, object ref climbobj)
   {
      if (ObjID(climber))
         climbobj = PhysGetClimbingObj(ObjID(climber));
      else
         climbobj = OBJ_NULL;
   }

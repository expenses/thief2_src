public:

   ////////////////////////////////////
   //
   // four routines for playing sounds...
   //

   // If we do not have a target object or set of coordinates, we
   // assume our sound is coming from the object playing the script.
   STDMETHOD_ (boolean, Play)(object CallbackObjID, 
                              const string ref SoundName,
                              eSoundSpecial Special = kSoundNormal
                              SNDSRV_NETWORK_PARAM)

   {
      ObjID ScriptID = ScriptObjID(CallbackObjID);
      Position *Pos = ObjPosGet(ScriptID);
      mxs_vector Coordinates;

      if (Pos == 0)
         mx_zero_vec(&Coordinates);
      else
         Coordinates = Pos->loc.vec;

      return PlayAndRememberSound(SoundName, ScriptID, ScriptID,
                                  &Coordinates, FALSE, Special, Network);
   }

   // We'll record the coordinates of the target object.  Naturally,
   // this doesn't keep it from moving before the sound finishes.
   STDMETHOD_ (boolean, Play)(object CallbackObjID, 
                              const string ref SoundName,
                              object TargetObj,
                              eSoundSpecial Special = kSoundNormal
                              SNDSRV_NETWORK_PARAM)
   {
      ObjID ScriptID = ScriptObjID(CallbackObjID);
      ObjID TargetID = ScriptObjID(TargetObj);
      Position *Pos = ObjPosGet(TargetID);
      mxs_vector Coordinates;

      if (Pos == 0)
         mx_zero_vec(&Coordinates);
      else
         Coordinates = Pos->loc.vec;

      return PlayAndRememberSound(SoundName, ScriptID, TargetID,
                                  &Coordinates, FALSE, Special, Network);
   }

   // We set the target object to OBJ_NULL if we're playing to
   // coordinates.
   STDMETHOD_ (boolean, Play)(object CallbackObjID, 
                              const string ref SoundName,
                              vector ref Location,
                              eSoundSpecial Special = kSoundNormal
                              SNDSRV_NETWORK_PARAM)
   {
      ObjID ScriptID = ScriptObjID(CallbackObjID);
      return PlayAndRememberSound(SoundName, ScriptID, OBJ_NULL,
                                  &Location, FALSE, Special, Network);
   }

   STDMETHOD_ (boolean, PlayAmbient)(object CallbackObjID, 
                                     const string ref SoundName,
                                     eSoundSpecial Special = kSoundNormal
                                     SNDSRV_NETWORK_PARAM)
   {
      ObjID ScriptID = ScriptObjID(CallbackObjID);
      mxs_vector Coordinates;
      mx_zero_vec(&Coordinates);

      return PlayAndRememberSound(SoundName, ScriptID, ScriptID,
                                  &Coordinates, TRUE, Special, Network);
   }

   ////////////////////////////////////
   //
   // four routines for playing schemas
   //
   STDMETHOD_ (boolean, PlaySchema)(object CallbackObjID,
                                    object Schema
                                    SNDSRV_NETWORK_PARAM)
   {
      ObjID ScriptID = ScriptObjID(CallbackObjID);
      Position *Pos = ObjPosGet(ScriptID);
      mxs_vector Coordinates;

      if (Pos == 0)
         mx_zero_vec(&Coordinates);
      else
         Coordinates = Pos->loc.vec;

      return PlayAndRememberSchema(Schema, ScriptID, ScriptID, 
                                   &Coordinates, SCH_SET_OBJ, Network);
   }

   STDMETHOD_ (boolean, PlaySchema)(object CallbackObjID, 
                                    object Schema,
                                    object TargetObj
                                    SNDSRV_NETWORK_PARAM)
   {
      ObjID ScriptID = ScriptObjID(CallbackObjID);
      ObjID TargetID = ScriptObjID(TargetObj);
      Position *Pos = ObjPosGet(TargetID);
      mxs_vector Coordinates;

      if (Pos == 0)
         mx_zero_vec(&Coordinates);
      else
         Coordinates = Pos->loc.vec;

      return PlayAndRememberSchema(Schema, ScriptID, TargetID,
                                   &Coordinates, SCH_SET_OBJ, Network);
   }

   STDMETHOD_ (boolean, PlaySchema)(object CallbackObjID, 
                                    object Schema,
                                    vector ref Location
                                    SNDSRV_NETWORK_PARAM)
   {
      ObjID ScriptID = ScriptObjID(CallbackObjID);
      return PlayAndRememberSchema(Schema, ScriptID, OBJ_NULL, 
                                   &Location, SCH_SET_LOC, Network);
   }

   STDMETHOD_ (boolean, PlaySchemaAmbient)(object CallbackObjID,
                                           object Schema
                                           SNDSRV_NETWORK_PARAM)
   {
      ObjID ScriptID = ScriptObjID(CallbackObjID);
      mxs_vector Coordinates;
      mx_zero_vec(&Coordinates);

      return PlayAndRememberSchema(Schema, ScriptID, ScriptID, 
                                   &Coordinates, 0, Network);
   }


   STDMETHOD_(boolean, PlayEnvSchema)(object CallbackObject,
                                      const string ref Tags,
                                      object SourceObject, object Agent,
                                      eEnvSoundLoc loc = kEnvSoundAmbient
                                      SNDSRV_NETWORK_PARAM)
   {
      cTagSet TagSet(Tags);

      ObjID ScriptID = ScriptObjID(CallbackObject);
      ObjID SourceID = ScriptObjID(SourceObject);
      if (SourceID == OBJ_NULL)
         SourceID = ScriptID; 
      Position *Pos = ObjPosGet(SourceID);
      mxs_vector Coordinates;

      if (Pos)
         Coordinates = Pos->loc.vec;
      else
         mx_zero_vec(&Coordinates);

      ulong flags = (loc == kEnvSoundOnObj) ? SCH_SET_OBJ : 0; 

      return PlayAndRememberEnvSchema(ScriptID,
                                      SourceID,
                                      Agent,
                                      &TagSet,
                                      &Coordinates,
                                      flags,
                                      loc,
                                      Network);
   }



   STDMETHOD_(boolean, PlayVoiceOver)(object cb_obj, object schema)
   {  
      AutoAppIPtr(VoiceOverSys); 

      int iHandle = pVoiceOverSys->Play(schema); 
      
      if (iHandle != SCH_HANDLE_NULL) 
         return TRUE;
      else 
      {
         ConfigSpew("ScriptSoundSpew",("Script on object %d failed to play schema %d")); 

         return FALSE;
      }

   }

   ////////////////////////////////////
   //
   // two routines to undo the stuff the other ones do
   //

   STDMETHOD_(integer, Halt)(object TargetObject,
                             const string ref SoundName,
                             object CallbackObject)
   {
      return HaltActiveSounds(TargetObject, SoundName, CallbackObject, FALSE);
   }

   STDMETHOD_(boolean, HaltSchema)(object TargetObject,
                                   const string ref SchemaName,
                                   object CallbackObject)
   {
      return HaltActiveSounds(TargetObject, SchemaName, CallbackObject, TRUE);
   }


   STDMETHOD(HaltSpeech)(object speakerObj)
   {
      SpeechHalt(speakerObj);
      return S_OK;
   }

   STDMETHOD_(boolean,PreLoad)(const string ref SpeechName)
   {
      return SFX_PreLoad(SpeechName);
   }

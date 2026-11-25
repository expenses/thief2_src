protected:
   IPeriodicPropagator* mpGator; 

public: 

   STDMETHOD_(void,Init)()
      {
         sPropagatorDesc scriptdesc = { "Script", kPGatorAllStimuli }; 
         mpGator = CreatePeriodicPropagator(&scriptdesc,"ScriptContact"); 
      }

   STDMETHOD_(void,End)()
      {
         SafeRelease(mpGator); 
      }
   
#ifdef ACTREACT_SRV_T1
   STDMETHOD(Stimulate)(object who, stimulus_kind what, real how_much)
      {
         StimSensorID sensid = pStimSensors->LookupSensor(who,what); 

         if (sensid != SENSORID_NULL)
         {
            sStimEventData data = { what, how_much, 0.0, sensid, 0, GetSimTime() }; 
            sStimEvent event(&data); 

            pStimulator->StimulateSensor(sensid,&event); 
            
            return S_OK;
         }

         return S_FALSE; 
      }

#else
   STDMETHOD(Stimulate)(object who, stimulus_kind what, real how_much, object srcobj)
      {
         StimSensorID sensid = pStimSensors->LookupSensor(who,what); 

         if (sensid != SENSORID_NULL)
         {
            sStimEventData data = { what, how_much, 0.0, sensid, 0, GetSimTime() }; 
            sStimEvent event(&data); 

            if (srcobj != object(0))
            {
               sStimSourceDesc srcdesc;
               memset(&srcdesc,0,sizeof(srcdesc));

               srcdesc.propagator = PGATOR_NULL;
               srcdesc.level = event.intensity;

               event.source = pStimSources->AddSource(srcobj,event.kind,&srcdesc);
            }

            pStimulator->StimulateSensor(sensid,&event); 
            
            return S_OK;
         }

         return S_FALSE; 
      }

#endif
   STDMETHOD_(integer,GetReactionNamed)(const char* name) 
      {
         return pReactions->GetReactionNamed(name); 
      }

   STDMETHOD(React)(reaction_kind what, real stim_intensity, 
                    object target, object agent,
                    const cMultiParm& parm1 = 0, 
                    const cMultiParm& parm2 = 0, 
                    const cMultiParm& parm3 = 0, 
                    const cMultiParm& parm4 = 0, 
                    const cMultiParm& parm5 = 0, 
                    const cMultiParm& parm6 = 0, 
                    const cMultiParm& parm7 = 0, 
                    const cMultiParm& parm8 = 0)
      {
         // Lookup the reaction 
         const sReactionDesc* desc = pReactions->DescribeReaction(what); 

         if (desc == NULL)
            return E_FAIL; 

         // Build the reaction event
         sStimEventData evdata = { what, stim_intensity, 0.0, 0, 0, GetSimTime() }; 
         sStimEvent stimevent(&evdata); 
         sStimTrigger trigger = { 0.0, 0.0, kStimTrigNoMin|kStimTrigNoMax }; 
         sReactionEvent event = { &stimevent, &trigger, target }; 

         sReactionParam param = { { target, agent}, }; 
         memset(&param.data,0,sizeof(param.data));

         const sStructDesc* sdesc = pSdescTools->Lookup(desc->param_type.name); 
         if (sdesc)
         {
            const cMultiParm* parms[] = { &parm1, &parm2, &parm3, &parm4, &parm5, &parm6, &parm7, &parm8 }; 

            FillStructFromParams(sdesc,&param.data,(cMultiParm**)parms,sizeof(parms)/sizeof(parms[0]));
         }

         pReactions->React(what,&event,&param); 

         return S_OK; 
         
      }

   STDMETHOD_(string,GetReactionName)(long id) 
      {
         return pReactions->DescribeReaction(id)->name; 
      }

   STDMETHOD(SubscribeToStimulus)(object obj, stimulus_kind what) 
      {
         BOOL valid = OBJ_IS_CONCRETE(obj) && OBJ_IS_ABSTRACT(what); 
         if (!valid)
            return E_FAIL; 
         add_stim_message_receptron(obj,what); 
         return S_OK; 
      }

   STDMETHOD(UnsubscribeToStimulus)(object obj, stimulus_kind what) 
      {
         BOOL valid = OBJ_IS_CONCRETE(obj) && OBJ_IS_ABSTRACT(what); 
         if (!valid)
            return E_FAIL; 
         rem_stim_message_receptron(obj,what); 
         return S_OK; 
      }

   STDMETHOD(BeginContact)(object source, object sensor)
      {  
         Assert_((int)source && (int)sensor); 
         return mpGator->BeginContact(source,sensor); 
      }

   STDMETHOD(EndContact)(object source, object sensor)
      {  
         Assert_((int)source && (int)sensor); 
         return mpGator->EndContact(source,sensor); 
      }

   STDMETHOD(SetSingleSensorContact)(object source, object sensor)
      {  
         Assert_((int)source && (int)sensor); 
         return mpGator->SetSingleSensorContact(source,sensor); 
      }


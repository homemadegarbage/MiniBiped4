#pragma once
// Adapted from MP4_Backflip_AP: same page API and NVS format.
static bool adjustmentMode(Phase phase){return phase==CALIBRATION||phase==CAL_SAVING;}
static bool parseNumber(const String &text,float &value){
  if(!text.length())return false;char *end=nullptr;value=strtof(text.c_str(),&end);
  return end!=text.c_str()&&*end=='\0'&&isfinite(value);
}
static void calibrationStatus(){
  portENTER_CRITICAL(&mux);State s=state;OffsetAdjustment c=adjustment;bool calibrated=calOK;
  if(!adjustmentMode(s.phase)){
    memcpy(c.draft,offsets,sizeof offsets);memset(c.valid,0,sizeof c.valid);
    c.enabled=0;c.pose=0;c.dirty=false;
  }
  portEXIT_CRITICAL(&mux);
  bool active=adjustmentMode(s.phase);
  bool available=busOK&&rangeOK&&taskOK&&apOK&&s.feedback==BIPED_FEEDBACK_MASK&&portTICK_PERIOD_MS<=5;
  String body="{\"active\":"+String(active?"true":"false")+
    ",\"motionBusy\":"+((motionPhase(s.phase))?"true":"false")+
    ",\"canEnter\":"+((available&&(s.phase==IDLE&&s.requested==0&&s.active==0))?"true":"false")+
    ",\"saving\":"+(s.phase==CAL_SAVING?"true":"false")+",\"calibrated\":"+(calibrated?"true":"false")+
    ",\"dirty\":"+(c.dirty?"true":"false")+",\"frozen\":"+(c.frozen?"true":"false")+
    ",\"requireSave\":"+(c.requireSave?"true":"false")+
    ",\"range\":"+(rangeOK?"true":"false")+",\"scale\":"+String(driver_board_get_scale_dd()/10,1)+
    ",\"board\":"+String(SERVO_BOARD)+",\"mask\":"+String(s.feedback)+",\"enabled\":"+String(c.enabled)+
    ",\"pose\":"+String(c.pose)+",\"current\":"+String(c.current)+",\"nonce\":\""+String(s.nonce,HEX)+
    "\",\"reason\":\""+s.reason+"\",\"axes\":[";
  for(int i=0;i<BIPED_AXIS_COUNT;i++){
    if(i)body+=",";
    body+="{\"offset\":"+String(c.draft[i],4)+",\"base\":"+String(adjustmentPose(c.pose,i),1)+
      ",\"angle\":"+(c.valid[i]?String(c.measured[i],2):String("null"))+
      ",\"temp\":"+(c.valid[i]?String(c.temperature[i],1):String("null"))+"}";
  }
  body+="]}";web.sendHeader("Cache-Control","no-store");web.send(200,"application/json",body);
}
static String offsetNamespace(const char *name){
  nvs_handle_t h=0;esp_err_t result=nvs_open(name,NVS_READONLY,&h);bool opened=result==ESP_OK;
  float values[BIPED_AXIS_COUNT]={};bool valid[BIPED_AXIS_COUNT]={},complete=opened,nonzero=false;
  for(int i=0;i<BIPED_AXIS_COUNT;i++){
    char key[16];snprintf(key,sizeof key,"offset%d",i+1);size_t bytes=sizeof(float);
    valid[i]=opened&&nvs_get_blob(h,key,&values[i],&bytes)==ESP_OK&&bytes==sizeof(float)&&isfinite(values[i]);
    complete&=valid[i];if(valid[i]&&values[i]!=0)nonzero=true;
  }
  if(opened)nvs_close(h);
  String out="{\"namespace\":\""+String(name)+"\",\"result\":\""+esp_err_to_name(result)+
    "\",\"complete\":"+(complete?"true":"false")+",\"all_zero\":"+((complete&&!nonzero)?"true":"false")+",\"offsets\":[";
  for(int i=0;i<BIPED_AXIS_COUNT;i++){if(i)out+=",";out+=valid[i]?String(values[i],9):String("null");}
  out+="],\"float32_bits\":[";
  for(int i=0;i<BIPED_AXIS_COUNT;i++){
    if(i)out+=",";
    if(valid[i]){uint32_t bits=0;memcpy(&bits,&values[i],sizeof bits);char hex[16];snprintf(hex,sizeof hex,"\"%08lX\"",(unsigned long)bits);out+=hex;}
    else out+="null";
  }
  out+="]}";return out;
}
static void calibrationNvsBackup(){
  State s=snapshot();
  if(s.phase==CAL_SAVING||motionPhase(s.phase)){
    web.send(409,"text/plain","Wait for motion and saving to finish");return;
  }
  String body="{\"format\":\"MiniBiped-nvs-offset-backup-v1\",\"read_only\":true,\"current_servo_board\":"+String(SERVO_BOARD)+
    ",\"current_range_deg\":"+String(driver_board_get_scale_dd()/10,1)+",\"namespaces\":["+
    offsetNamespace(BIPED_NVS_NAMESPACE)+
    "],\"note\":\"Historical calibration and its original servo range are unverified. No values were applied.\"}";
  web.sendHeader("Cache-Control","no-store");
  web.sendHeader("Content-Disposition","attachment; filename=minibiped-nvs-offset-backup.json");
  web.send(200,"application/json",body);
}
static void calibrationCommand(){
  String op=web.arg("op");float axis=0,value=0,imported[BIPED_AXIS_COUNT]={};
  if(op=="import")for(int i=0;i<BIPED_AXIS_COUNT;i++){
    if(!parseNumber(web.arg(String("o")+String(i+1)),imported[i])||fabsf(imported[i])>150){
      web.send(400,"text/plain","Invalid import offsets");return;
    }
  }
  if((op=="offset"||op=="arm")&&(!parseNumber(web.arg("id"),axis)||axis<1||axis>BIPED_AXIS_COUNT||axis!=(int)axis)){
    web.send(400,"text/plain","Invalid axis");return;
  }
  if((op=="offset"||op=="pose"||op=="current")&&!parseNumber(web.arg("value"),value)){
    web.send(400,"text/plain","Invalid value");return;
  }
  State before=snapshot();
  if(web.arg("nonce")!=String(before.nonce,HEX)){web.send(409,"text/plain","Refresh this page before operating");return;}
  int code=200;const char *message="OK";
  portENTER_CRITICAL(&mux);
  if(state.nonce!=before.nonce){code=409;message="Stale request";}
  else if(op=="heartbeat"&&adjustmentMode(state.phase))adjustment.heartbeat=millis();
  else if(op=="enter"){
    bool available=busOK&&rangeOK&&taskOK&&apOK&&state.feedback==BIPED_FEEDBACK_MASK&&portTICK_PERIOD_MS<=5;
    if(!available||(state.phase!=IDLE||state.requested!=0||state.active!=0)){code=409;message="Motion is busy or SPI/range is not ready";}
    else{
      adjustment=OffsetAdjustment();memcpy(adjustment.draft,offsets,sizeof offsets);
      adjustment.entering=true;adjustment.heartbeat=millis();
      state.phase=CALIBRATION;state.requested=0;state.active=0;state.revision++;state.ready=false;
      state.reason="cal_idle";state.nonce++;
    }
  }else if(state.phase!=CALIBRATION){code=409;message="Enter calibration mode first; motion and saving must finish";}
  else if(adjustment.entering||adjustment.leaving){code=409;message="Mode change pending";}
  else if(op=="idle"){
    adjustment.enabled=0;adjustment.capture=0;adjustment.frozen=false;adjustment.revision++;state.reason="cal_idle";
  }else if(op=="current"){
    if(value<50||value>1500||value!=(int)value){code=400;message="Current must be 50..1500 mA";}
    else adjustment.current=(uint16_t)value;
  }else if(op=="offset"){
    int i=(int)axis-1;uint16_t raw=0;
    if(!adjustmentTicks(adjustmentPose(adjustment.pose,i),value,driver_board_get_scale_dd(),raw)){
      code=400;message="Offset or pose exceeds servo range";
    }else{
      adjustment.draft[i]=value;adjustment.dirty=true;
      if(adjustment.enabled)state.reason=adjustment.frozen?"cal_client_lost_hold":"cal_adjusting";
    }
  }else if(op=="arm"||op=="pose"){
    if(op=="pose"&&(value!=0&&value!=1)){code=400;message="Pose must be 0 or 1";}
    else{
      uint8_t pose=op=="pose"?(uint8_t)value:adjustment.pose;
      uint16_t mask=op=="pose"?((1u<<BIPED_AXIS_COUNT)-1):(adjustment.enabled|(1u<<((int)axis-1)));
      bool good=state.feedback==BIPED_FEEDBACK_MASK;
      for(int i=0;i<BIPED_AXIS_COUNT;i++)if(mask&(1u<<i)){
        uint16_t raw=0;
        if(!adjustment.valid[i]||!adjustmentTicks(adjustmentPose(pose,i),adjustment.draft[i],driver_board_get_scale_dd(),raw))good=false;
      }
      if(!good){code=409;message="Need fresh feedback and a pose within servo range";}
      else{
        adjustment.pose=pose;adjustment.enabled=mask;adjustment.capture|=mask;adjustment.revision++;
        adjustment.frozen=false;adjustment.heartbeat=millis();state.reason="cal_adjusting";
      }
    }
  }else if(op=="import"){
    bool good=adjustment.enabled==0;
    for(int i=0;i<BIPED_AXIS_COUNT;i++){uint16_t raw=0;if(!adjustmentTicks(0,imported[i],driver_board_get_scale_dd(),raw))good=false;}
    if(!good){code=409;message="Release all motors and use offsets within servo range";}
    else{
      memcpy(adjustment.draft,imported,sizeof imported);adjustment.pose=0;
      adjustment.dirty=true;state.reason="cal_idle";
    }
  }else if(op=="reload"){
    if(adjustment.enabled){code=409;message="Release all motors before reloading";}
    else{memcpy(adjustment.draft,offsets,sizeof offsets);adjustment.dirty=false;state.reason="cal_idle";}
  }else if(op=="leave"){
    if(adjustment.dirty||adjustment.requireSave){code=409;message="Save or reload the offsets before leaving; failed saves must be retried";}
    else if(state.feedback!=BIPED_FEEDBACK_MASK){code=409;message="Need feedback to hold current pose";}
    else{adjustment.leaving=true;adjustment.frozen=true;state.reason="cal_leaving";}
  }else{code=400;message="Unknown calibration command";}
  portEXIT_CRITICAL(&mux);web.send(code,"text/plain; charset=utf-8",message);
}
static void calibrationSave(){
  State before=snapshot();
  if(web.arg("nonce")!=String(before.nonce,HEX)){web.send(409,"text/plain","Stale request");return;}
  float values[BIPED_AXIS_COUNT];bool allowed=false;
  portENTER_CRITICAL(&mux);
  if(state.phase==CALIBRATION&&state.nonce==before.nonce&&!adjustment.entering&&!adjustment.leaving){
    memcpy(values,adjustment.draft,sizeof values);adjustment.resumeAfterSave=!adjustment.frozen;
    adjustment.frozen=true;state.phase=CAL_SAVING;state.ready=false;state.reason="cal_saving";allowed=true;
  }
  portEXIT_CRITICAL(&mux);
  if(!allowed){web.send(409,"text/plain","Calibration must be active and idle from mode changes");return;}
  nvs_handle_t h=0;esp_err_t err=nvs_open(BIPED_NVS_NAMESPACE,NVS_READWRITE,&h);bool opened=err==ESP_OK;
  // Persist an invalid marker first, so a failed multi-key save cannot be
  // mistaken for a fully confirmed table after reboot.
  if(err==ESP_OK)err=nvs_set_i32(h,"calvalid",0);
  if(err==ESP_OK)err=nvs_commit(h);
  for(int i=0;i<BIPED_AXIS_COUNT&&err==ESP_OK;i++){
    char key[16];snprintf(key,sizeof key,"offset%d",i+1);err=nvs_set_blob(h,key,&values[i],sizeof(float));
  }
  if(err==ESP_OK)err=nvs_commit(h);
  for(int i=0;i<BIPED_AXIS_COUNT&&err==ESP_OK;i++){
    char key[16];snprintf(key,sizeof key,"offset%d",i+1);float check=0;size_t bytes=sizeof check;
    err=nvs_get_blob(h,key,&check,&bytes);
    if(err==ESP_OK&&(bytes!=sizeof check||check!=values[i]))err=ESP_FAIL;
  }
  if(err==ESP_OK)err=nvs_set_u32(h,"calhash",adjustmentHash(values));
  if(err==ESP_OK)err=nvs_set_i32(h,"calvalid",1);
  if(err==ESP_OK)err=nvs_commit(h);
  if(opened)nvs_close(h);
  portENTER_CRITICAL(&mux);
  if(err==ESP_OK){memcpy(adjustment.committed,values,sizeof values);adjustment.commitPending=true;}
  else{
    state.phase=CALIBRATION;state.reason="cal_save_failed";
    adjustment.frozen=!adjustment.resumeAfterSave;adjustment.dirty=true;adjustment.requireSave=true;
  }
  portEXIT_CRITICAL(&mux);
  web.send(err==ESP_OK?200:500,"text/plain; charset=utf-8",err==ESP_OK?"Saved and verified; applying offsets":esp_err_to_name(err));
}

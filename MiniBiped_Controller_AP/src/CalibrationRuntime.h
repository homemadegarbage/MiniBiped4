#pragma once
// Adapted from MP4_Backflip_AP: motor task owns SPI and active offsets.
static OffsetAdjustment adjustmentSnapshot(){
  portENTER_CRITICAL(&mux);OffsetAdjustment copy=adjustment;portEXIT_CRITICAL(&mux);return copy;
}
static bool adjustmentTick(uint16_t last[BIPED_AXIS_COUNT],bool &holding,float output[BIPED_AXIS_COUNT],int64_t &previous){
  State s=snapshot();
  if(s.phase!=CALIBRATION&&s.phase!=CAL_SAVING)return false;
  OffsetAdjustment c=adjustmentSnapshot();
  if(c.entering){
    holding=false;
    driver_board_raw_invalidate();
    portENTER_CRITICAL(&mux);adjustment.entering=false;portEXIT_CRITICAL(&mux);
  }
  if(c.commitPending){
    // Only this task modifies the active motion offsets. Motion cannot start
    // while CAL_SAVING owns the motors and the draft is frozen.
    portENTER_CRITICAL(&mux);memcpy(offsets,c.committed,sizeof offsets);calOK=true;portEXIT_CRITICAL(&mux);
    bool newTablesOK=validateTables();
    portENTER_CRITICAL(&mux);
    calOK=true;tablesOK=newTablesOK;
    bootReason=newTablesOK?"ready":"target_out_of_range";
    adjustment.commitPending=false;adjustment.dirty=false;adjustment.requireSave=false;
    adjustment.frozen=!c.resumeAfterSave;
    state.phase=CALIBRATION;state.reason="cal_saved";
    portEXIT_CRITICAL(&mux);
    c=adjustmentSnapshot();
  }
  if(c.leaving){
    if(feedbackMask()!=BIPED_FEEDBACK_MASK){
      portENTER_CRITICAL(&mux);adjustment.leaving=false;state.reason="cal_spi_wait";portEXIT_CRITICAL(&mux);
    }else{
      // Hold the measured pose on return to Home; neither pose is replayed.
      for(int i=0;i<BIPED_AXIS_COUNT;i++)last[i]=(uint16_t)constrain(1024-(int)motorPresentPosition(i+1),0,1023);
      holding=true;
      portENTER_CRITICAL(&mux);
      adjustment.leaving=false;adjustment.enabled=0;state.phase=IDLE;
      state.active=0;state.requested=0;state.revision++;state.reason="calibration_finished_hold";state.nonce++;
      portEXIT_CRITICAL(&mux);return false;
    }
  }
  if(c.enabled&&millis()-c.heartbeat>1500){
    c.frozen=true;
    portENTER_CRITICAL(&mux);adjustment.frozen=true;state.reason="cal_client_lost_hold";portEXIT_CRITICAL(&mux);
  }
  uint8_t mask=feedbackMask();bool good=true;
  for(int i=0;i<BIPED_AXIS_COUNT;i++)if((c.enabled&(1u<<i))&&!(mask&(1u<<(i/3))))good=false;
  if(!good){
    c.enabled=0;
    portENTER_CRITICAL(&mux);adjustment.enabled=0;state.reason="cal_spi_lost_idle";portEXIT_CRITICAL(&mux);
  }
  int64_t now=esp_timer_get_time();float dt=fminf(.02f,fmaxf(0,(now-previous)/1000000.0f));previous=now;
  float scale=driver_board_get_scale_dd();
  uint16_t mode[BIPED_AXIS_COUNT]={},pos[BIPED_AXIS_COUNT]={};int16_t current[BIPED_AXIS_COUNT]={};
  for(int i=0;i<BIPED_AXIS_COUNT;i++)if(c.enabled&(1u<<i)){
    if(c.capture&(1u<<i)){
      uint16_t raw=0;
      output[i]=motorRawFeedback(i+1,&raw,nullptr,nullptr,nullptr)?raw:
        motorPresentPosition(i+1)*scale/1024.0f;
    }
    uint16_t gait=0;
    if(!adjustmentTicks(adjustmentPose(c.pose,i),c.draft[i],scale,gait)){
      c.enabled=0;
      portENTER_CRITICAL(&mux);adjustment.enabled=0;state.reason="cal_target_out_of_range";portEXIT_CRITICAL(&mux);
      break;
    }
    if(!c.frozen){
      float goal=(uint16_t)(scale-gait*scale/1024.0f);
      float step=10.0f*10*dt; // 10 degrees/s, AT32 units are 0.1 degree.
      output[i]+=fmaxf(-step,fminf(step,goal-output[i]));
    }
    mode[i]=DB_MODE_POSITION;pos[i]=(uint16_t)lroundf(output[i]);current[i]=c.current;
  }
  if(!c.enabled)memset(mode,0,sizeof mode);
  motorSyncRaw(mode,pos,current);
  float angle[BIPED_AXIS_COUNT]={},temp[BIPED_AXIS_COUNT]={};bool valid[BIPED_AXIS_COUNT]={};
  for(int i=0;i<BIPED_AXIS_COUNT;i++){
    uint32_t age=UINT32_MAX;uint16_t raw=0;
    valid[i]=motorTemperature(i+1,&temp[i],&age)&&age<FLIP_FEEDBACK_TIMEOUT_MS&&
      motorRawFeedback(i+1,&raw,nullptr,nullptr,nullptr);
    if(valid[i])angle[i]=((1024.0f-raw*1024.0f/scale)-511)*scale/10240.0f;
  }
  portENTER_CRITICAL(&mux);
  if(adjustment.revision==c.revision)adjustment.capture&=~c.capture;
  memcpy(adjustment.measured,angle,sizeof angle);memcpy(adjustment.temperature,temp,sizeof temp);
  memcpy(adjustment.valid,valid,sizeof valid);state.feedback=mask;state.ready=false;
  portEXIT_CRITICAL(&mux);
  return true;
}

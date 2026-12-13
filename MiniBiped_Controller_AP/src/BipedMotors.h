#pragma once
#include "driver_board.h"
#if SERVO_BOARD != 2
#error "MiniBiped connector mapping requires SERVO_BOARD 2."
#endif
// SERVO_BOARD 2 logical IDs: CN6 = 10..12, CN4 = 7..9.
static const int bipedDriverIds[BIPED_AXIS_COUNT]={10,11,12,7,8,9};
static uint16_t motorPresentPosition(int id){return driver_board_present_position(bipedDriverIds[id-1]);}
static bool motorTemperature(int id,float *t,uint32_t *age){return driver_board_checked_temperature(bipedDriverIds[id-1],t,age);}
static bool motorRawFeedback(int id,uint16_t *p,int16_t *c,int16_t *t,uint16_t *s){return driver_board_raw_feedback(bipedDriverIds[id-1],p,c,t,s);}
static void motorSyncRaw(const uint16_t mode[BIPED_AXIS_COUNT],const uint16_t pos[BIPED_AXIS_COUNT],const int16_t cur[BIPED_AXIS_COUNT]){
  uint16_t modes[12]={},positions[12]={};int16_t currents[12]={};
  for(int i=0;i<BIPED_AXIS_COUNT;i++){int k=bipedDriverIds[i]-1;modes[k]=mode[i];positions[k]=pos[i];currents[k]=cur[i];}
  driver_board_sync_raw(modes,positions,currents,nullptr,nullptr);
}
static void motorHold(const uint16_t pos[BIPED_AXIS_COUNT],const uint16_t caps[BIPED_AXIS_COUNT]){
  uint16_t modes[BIPED_AXIS_COUNT],raw[BIPED_AXIS_COUNT];int16_t currents[BIPED_AXIS_COUNT];
  float scale=driver_board_get_scale_dd();
  for(int i=0;i<BIPED_AXIS_COUNT;i++){modes[i]=DB_MODE_POSITION;raw[i]=(uint16_t)(scale-pos[i]*scale/1024.0f);currents[i]=caps[i];}
  motorSyncRaw(modes,raw,currents);
}

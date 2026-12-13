#pragma once
#include <stdint.h>
#include "../RobotConfig.h"
#include <math.h>

// Neutral motor angle plus per-axis calibration offset.
inline float adjustmentPose(uint8_t pose,int axis){
  if(!pose||axis%3==0)return 0;
  return axis<3?45.0f:-45.0f;
}
inline bool adjustmentTicks(float pose,float offset,float scale,uint16_t &raw){
  if(!isfinite(offset)||fabsf(offset)>150||!isfinite(scale)||scale<=0)return false;
  int v=511+static_cast<int>((pose+offset)*10240.0f/scale);
  if(v<0||v>1023)return false;
  raw=static_cast<uint16_t>(v);return true;
}
inline uint32_t adjustmentHash(const float values[BIPED_AXIS_COUNT]){
  const uint8_t *bytes=reinterpret_cast<const uint8_t *>(values);
  uint32_t hash=2166136261u;
  for(unsigned i=0;i<BIPED_AXIS_COUNT*sizeof(float);i++){hash^=bytes[i];hash*=16777619u;}
  return hash;
}
struct OffsetAdjustment {
  float draft[BIPED_AXIS_COUNT]={},committed[BIPED_AXIS_COUNT]={},measured[BIPED_AXIS_COUNT]={},temperature[BIPED_AXIS_COUNT]={};
  bool valid[BIPED_AXIS_COUNT]={};
  bool entering=false,leaving=false,commitPending=false,dirty=false,frozen=false;
  bool resumeAfterSave=false;
  bool requireSave=false;
  uint8_t pose=0;
  uint16_t enabled=0,capture=0,current=300;
  uint32_t heartbeat=0;
  uint32_t revision=0;
};

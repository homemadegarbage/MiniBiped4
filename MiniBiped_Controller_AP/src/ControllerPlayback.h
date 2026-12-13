#pragma once
#include <math.h>
#include "ControllerTables.h"

inline bool validSpeedTenths(int v){return v>=3&&v<=20;}
inline double walkCycleMs(){return 600.0;}
inline float walkNeutral(int axis){return (int16_t)pgm_read_word(&CONTROL_NEUTRAL[axis])*.01f;}
inline float controlDeadzone(float v){return copysignf(fmaxf(0,(fabsf(v)-.16f)/.84f),v);}
inline float controlAngle(int mode,double ms,int axis){
  unsigned sample=(unsigned)(ms/5);float f=(ms-sample*5)/5;
  int16_t a,b;
  if(sample<240){a=(int16_t)pgm_read_word(&CONTROL_STARTUP[mode][sample][axis]);
    b=sample+1<240?(int16_t)pgm_read_word(&CONTROL_STARTUP[mode][sample+1][axis]):(int16_t)pgm_read_word(&CONTROL_CYCLE[mode][0][axis]);
  }else{unsigned row=(sample-240)%120;
    a=(int16_t)pgm_read_word(&CONTROL_CYCLE[mode][row][axis]);b=(int16_t)pgm_read_word(&CONTROL_CYCLE[mode][(row+1)%120][axis]);}
  return (a+(b-a)*f)*.01f;
}
inline float alignedControlAngle(int mode,double ms,int axis,bool firstRight){
  if((mode==3)==firstRight)return controlAngle(mode,ms,axis);
  // Left turn starts on the opposite foot. Shift the other motions instead
  // when left turn starts the run; never change support phase mid-motion.
  float steady=controlAngle(mode,1200+fmod(ms+300,600),axis);
  float f=fmin(1.0,ms/600);f=f*f*(3-2*f);
  return walkNeutral(axis)+(steady-walkNeutral(axis))*f;
}
struct ControllerMixer {
  float weights[6]={},output[6]={};
  double clock=0;
  bool phaseChosen=false,firstRight=false;
  ControllerMixer(){reset();}
  void reset(){clock=0;phaseChosen=false;firstRight=false;for(int i=0;i<6;i++){weights[i]=0;output[i]=walkNeutral(i);}}
  bool idle()const{float sum=0;for(float w:weights)sum+=w;return sum<.0001f;}
  bool stableForSave()const{double u=fmod(clock,300)/300;return idle()||u<.20||u>.90;}
  void tick(float dtMs,int speed,float forward,float turn,float side){
    if(!phaseChosen&&fabsf(forward)+fabsf(turn)+fabsf(side)>.0001f){
      firstRight=turn<0&&-turn>=fabsf(forward)&&-turn>=fabsf(side);phaseChosen=true;
    }
    clock+=dtMs*speed/10.0;
    if(clock>=1800)clock=1200+fmod(clock-1200,600);
    float demand[6]={fmaxf(forward,0),fmaxf(-forward,0),fmaxf(turn,0),fmaxf(-turn,0),fmaxf(side,0),fmaxf(-side,0)};
    float sum=0;for(float d:demand)sum+=d;
    for(int i=0;i<6;i++){float goal=demand[i]/fmaxf(1,sum);weights[i]+=fmaxf(-.025f*dtMs/5,fminf(.025f*dtMs/5,goal-weights[i]));}
    sum=0;for(float w:weights)sum+=w;for(float &w:weights)w/=fmaxf(1,sum);
    sum=0;for(float w:weights)sum+=w;
    for(int i=0;i<6;i++){output[i]=walkNeutral(i)*(1-sum);for(int mode=0;mode<6;mode++)output[i]+=weights[mode]*alignedControlAngle(mode,clock,i,firstRight);}
  }
};

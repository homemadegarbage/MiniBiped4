#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <nvs.h>
#include <esp_log.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <esp_rom_sys.h>
#include "../RobotConfig.h"
#include "../APConfig.h"
#include "Locomotion.h"
#include "driver_board.h"
#include "OffsetAdjustment.h"
#include "BipedMotors.h"
#include "ControllerPlayback.h"
#include "Page.h"
#include "CalibrationPage.h"

enum Phase:uint8_t {IDLE,FAULT,CALIBRATION,CAL_SAVING,BOOT_POSE,PREPARE,PLAY,STOPPING};
struct State {
  Phase phase=IDLE;uint8_t requested=0,active=0,feedback=0;bool ready=false;
  uint32_t revision=0,heartbeat=0,nonce=0;uint8_t speedTenths=10;
  float forward=0,turn=0,side=0;uint32_t controlSeq=0;
  const char *reason="boot";
};
static State state;
static ControllerMixer controller;
static OffsetAdjustment adjustment;
static portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
static WebServer web(80);
static bool busOK=false,calOK=false,rangeOK=false,tablesOK=false,taskOK=false,apOK=false;
static float offsets[BIPED_AXIS_COUNT]={};
static uint16_t caps[BIPED_AXIS_COUNT]={};
static uint32_t token;
static bool settingsPauseRequested=false,settingsPaused=false;
static const char *bootReason="boot";
static State snapshot(){portENTER_CRITICAL(&mux);State s=state;portEXIT_CRITICAL(&mux);return s;}
static bool motionPhase(Phase p){return p==BOOT_POSE||p==PREPARE||p==PLAY||p==STOPPING;}
static bool encode(float deg,int i,uint16_t &v){
  if(!isfinite(deg)||!isfinite(offsets[i]))return false;
  int raw=511+(int)((deg+offsets[i])*10240.0f/driver_board_get_scale_dd());
  if(raw<0||raw>1023)return false;v=(uint16_t)raw;return true;
}
static uint8_t feedbackMask(){uint8_t mask=0;for(int k=0;k<2;k++){float t;uint32_t age;if(motorTemperature(k*3+1,&t,&age)&&age<FLIP_FEEDBACK_TIMEOUT_MS)mask|=1<<k;}return mask;}
static bool baseReady(){return busOK&&calOK&&rangeOK&&tablesOK&&taskOK&&apOK&&portTICK_PERIOD_MS<=5;}
static void phase(Phase p,const char *why){
  portENTER_CRITICAL(&mux);state.phase=p;state.reason=why;
  state.ready=baseReady()&&state.feedback==BIPED_FEEDBACK_MASK&&p==IDLE;portEXIT_CRITICAL(&mux);
}
static void loadCalibration(){
  for(int i=0;i<BIPED_AXIS_COUNT;i++)caps[i]=WALK_CURRENT_LIMIT_MA;
  nvs_handle_t h;if(nvs_open(BIPED_NVS_NAMESPACE,NVS_READONLY,&h)!=ESP_OK)return;
  bool all=true;int32_t confirmed=-1;uint32_t hash=0;
  for(int i=0;i<BIPED_AXIS_COUNT;i++){
    char key[16];snprintf(key,sizeof key,"offset%d",i+1);size_t bytes=sizeof(float);
    if(nvs_get_blob(h,key,&offsets[i],&bytes)!=ESP_OK||bytes!=sizeof(float)||!isfinite(offsets[i])||fabsf(offsets[i])>150)all=false;
    int32_t current=WALK_CURRENT_LIMIT_MA;snprintf(key,sizeof key,"cur%d",i+1);
    if(nvs_get_i32(h,key,&current)!=ESP_OK||current<=0||current>FLIP_CURRENT_LIMIT_MA)current=WALK_CURRENT_LIMIT_MA;
    caps[i]=min(current,(int32_t)WALK_CURRENT_LIMIT_MA);
  }
  nvs_get_i32(h,"calvalid",&confirmed);nvs_get_u32(h,"calhash",&hash);nvs_close(h);
  calOK=all&&confirmed==1&&hash==adjustmentHash(offsets);
}
static void loadSpeed(){
  int32_t value=10;nvs_handle_t h;
  if(nvs_open("biped_fwd",NVS_READONLY,&h)==ESP_OK){nvs_get_i32(h,"speed",&value);nvs_close(h);}
  state.speedTenths=validSpeedTenths(value)?value:10;
}
static esp_err_t saveSpeed(int value){
  nvs_handle_t h;esp_err_t e=nvs_open("biped_fwd",NVS_READWRITE,&h);if(e!=ESP_OK)return e;
  e=nvs_set_i32(h,"speed",value);if(e==ESP_OK)e=nvs_commit(h);
  int32_t check=0;if(e==ESP_OK)e=nvs_get_i32(h,"speed",&check);
  if(e==ESP_OK&&check!=value)e=ESP_FAIL;nvs_close(h);return e;
}
static bool pauseForSettings(){
  if(!taskOK)return true;
  portENTER_CRITICAL(&mux);settingsPauseRequested=true;state.heartbeat=millis();portEXIT_CRITICAL(&mux);
  uint32_t began=millis();
  while(millis()-began<3000){
    portENTER_CRITICAL(&mux);bool paused=settingsPaused;portEXIT_CRITICAL(&mux);
    if(paused)return true;
    delay(1);
  }
  portENTER_CRITICAL(&mux);settingsPauseRequested=false;portEXIT_CRITICAL(&mux);return false;
}
static void resumeAfterSettings(){portENTER_CRITICAL(&mux);settingsPauseRequested=false;portEXIT_CRITICAL(&mux);}
static void probeRange(){
  float reference=0;bool good=true;
  for(int id=1;id<=BIPED_AXIS_COUNT;id++){
    float v=0;if(!driver_board_get_param(bipedDriverIds[id-1],DB_PARAM_RANGE_POSITION_DEG,&v)||!isfinite(v)||v<100||v>400){good=false;continue;}
    if(!reference)reference=v;if(fabsf(reference-v)>.1f)good=false;
  }
  if(good){driver_board_set_scale_dd(reference*10);rangeOK=true;}
}
static bool validateTables(){
  if(!calOK||!rangeOK)return false;uint16_t raw;
  for(int i=0;i<BIPED_AXIS_COUNT;i++){
    if(!encode(0,i,raw)||!encode(walkNeutral(i),i,raw))return false;
    for(int mode=0;mode<6;mode++){
      for(unsigned row=0;row<CONTROL_STARTUP_COUNT;row++)if(!encode((int16_t)pgm_read_word(&CONTROL_STARTUP[mode][row][i])*.01f,i,raw))return false;
      for(unsigned row=0;row<CONTROL_CYCLE_COUNT;row++)if(!encode((int16_t)pgm_read_word(&CONTROL_CYCLE[mode][row][i])*.01f,i,raw))return false;
    }
  }
  return true;
}
static void waitUntil(int64_t deadline){for(;;){int64_t remain=deadline-esp_timer_get_time();if(remain<=0)return;if(remain<=1000){esp_rom_delay_us((uint32_t)remain);return;}vTaskDelay(1);}}
#include "CalibrationRuntime.h"
static void requestStop(const char *why){
  portENTER_CRITICAL(&mux);state.requested=0;state.forward=state.turn=state.side=0;
  state.revision++;state.reason=why;portEXIT_CRITICAL(&mux);
}
static void fault(const char *why){
  portENTER_CRITICAL(&mux);state.requested=state.active=0;state.forward=state.turn=state.side=0;state.revision++;state.phase=FAULT;state.ready=false;state.reason=why;portEXIT_CRITICAL(&mux);
}
static void motorTask(void*){
  uint16_t last[BIPED_AXIS_COUNT]={};float output[BIPED_AXIS_COUNT]={},calOutput[BIPED_AXIS_COUNT]={};
  bool holding=false,captured=false,wasCalibration=false,wasSettingsPaused=false;
  double playbackMs=0;
  int64_t previous=esp_timer_get_time(),calPrevious=previous,next=previous;
  for(;;){
    waitUntil(next);int64_t now=esp_timer_get_time();int64_t late=now-next;
    float dt=fminf(.02f,fmaxf(0,(now-previous)*.000001f));previous=now;next=now+5000;
    bool resuming=wasSettingsPaused;if(resuming)dt=0;
    if(adjustmentTick(last,holding,calOutput,calPrevious)){wasCalibration=true;captured=false;continue;}
    if(wasCalibration){for(int i=0;i<BIPED_AXIS_COUNT;i++)output[i]=last[i];captured=holding;wasCalibration=false;}
    bool refreshed=false;
    if(resuming&&holding){motorHold(last,caps);refreshed=true;}
    uint8_t mask=feedbackMask();
    portENTER_CRITICAL(&mux);state.feedback=mask;portEXIT_CRITICAL(&mux);
    State s=snapshot();
    if(holding&&mask!=BIPED_FEEDBACK_MASK){holding=false;captured=false;fault("spi_feedback_missing");s=snapshot();}
    if(motionPhase(s.phase)&&s.phase!=BOOT_POSE&&late>20000&&!resuming){fault("control_late_hold");s=snapshot();}
    if(s.requested&&(millis()-s.heartbeat>1500||WiFi.softAPgetStationNum()==0)){requestStop("client_lost");s=snapshot();}
    if(s.phase==IDLE&&s.requested){
      if(!baseReady()||mask!=BIPED_FEEDBACK_MASK)requestStop("not_ready");
      else{portENTER_CRITICAL(&mux);state.active=state.requested;portEXIT_CRITICAL(&mux);phase(PREPARE,"preparing");}
      s=snapshot();
    }
    // Flash writes can stall both cores. Hold a double-support command first,
    // then resume the same trajectory phase rather than catching up afterward.
    double halfCycle=walkCycleMs()*.5;
    double legPhase=fmod(playbackMs,halfCycle)/halfCycle;
    bool stableForSettings=!motionPhase(s.phase)||(s.phase==PLAY&&controller.stableForSave());
    portENTER_CRITICAL(&mux);
    settingsPaused=settingsPauseRequested&&stableForSettings;
    bool pauseSettings=settingsPaused;
    portEXIT_CRITICAL(&mux);wasSettingsPaused=pauseSettings;
    if(motionPhase(s.phase)&&mask==BIPED_FEEDBACK_MASK&&!pauseSettings){
      if(!captured){for(int i=0;i<BIPED_AXIS_COUNT;i++)output[i]=constrain(1024-(int)motorPresentPosition(i+1),0,1023);captured=true;holding=true;}
      if(s.phase==PREPARE&&s.requested!=s.active){phase(STOPPING,"stopping");s=snapshot();}
      if(s.phase==BOOT_POSE||s.phase==PREPARE||s.phase==STOPPING){
        bool arrived=true;float step=INITIAL_SPEED_DEG_S*dt*10240.0f/driver_board_get_scale_dd();
        for(int i=0;i<BIPED_AXIS_COUNT;i++){
          uint16_t goal;if(!encode(walkNeutral(i),i,goal)){holding=false;fault("target_out_of_range");break;}
          output[i]+=fmaxf(-step,fminf(step,goal-output[i]));last[i]=(uint16_t)lroundf(output[i]);
          if(fabsf(goal-output[i])>.5f)arrived=false;
        }
        if(snapshot().phase!=FAULT&&arrived){
          if(s.phase==PREPARE){playbackMs=0;controller.reset();phase(PLAY,"controller");}
          else{portENTER_CRITICAL(&mux);state.active=0;portEXIT_CRITICAL(&mux);phase(IDLE,"initial_pose_hold");}
        }
      }else if(s.phase==PLAY){
        controller.tick(dt*1000,s.speedTenths,s.forward,s.turn,s.side);
        portENTER_CRITICAL(&mux);
        state.requested=(fabsf(state.forward)+fabsf(state.turn)+fabsf(state.side)>.0001f);
        portEXIT_CRITICAL(&mux);
        for(int i=0;i<BIPED_AXIS_COUNT;i++){
          uint16_t goal;if(!encode(controller.output[i],i,goal)){holding=false;fault("target_out_of_range");break;}
          output[i]=goal;last[i]=goal;
        }
        if(!snapshot().requested&&controller.idle()&&snapshot().phase!=FAULT)phase(STOPPING,"stopping");
      }
    }
    if(holding){if(!refreshed)motorHold(last,caps);}else driver_board_sync_idle();
    State current=snapshot();
    if(current.phase==IDLE)phase(IDLE,baseReady()?(mask==BIPED_FEEDBACK_MASK?(holding?current.reason:"ready"):"spi_feedback_missing"):bootReason);
  }
}
static const char *phaseName(Phase p){static const char *names[]={"idle","fault","calibration","cal_saving","boot_pose","prepare","play","stopping"};return names[p];}
static void status(int code=200){
  State s=snapshot();
  String json="{\"phase\":\""+String(phaseName(s.phase))+"\",\"reason\":\""+s.reason+"\",\"requested\":"+s.requested+
    ",\"active\":"+s.active+",\"ready\":"+(s.ready?"true":"false")+",\"feedback\":"+s.feedback+
    ",\"control_seq\":"+s.controlSeq+",\"speed_tenths\":"+s.speedTenths+",\"revision\":"+s.revision+",\"token\":\""+String(token)+"\"}";
  web.sendHeader("Cache-Control","no-store");web.send(code,"application/json",json);
}
static bool authorized(){return web.hasArg("token")&&web.arg("token")==String(token);}
static bool parseSequence(const String &text,uint32_t &value){
  if(!text.length()||text.length()>10)return false;
  uint64_t n=0;for(unsigned i=0;i<text.length();i++){char c=text[i];if(c<'0'||c>'9')return false;n=n*10+(c-'0');if(n>UINT32_MAX)return false;}
  value=(uint32_t)n;return true;
}
#include "CalibrationApi.h"
void locomotionSetup(){
  esp_log_level_set("*",ESP_LOG_NONE);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial0.begin(115200,SERIAL_8N1,44,43);
#else
  Serial.begin(115200,SERIAL_8N1,44,43);
#endif
#if ARDUINO_USB_CDC_ON_BOOT
  auto &bootSerial=Serial0;
#else
  auto &bootSerial=Serial;
#endif
  bootSerial.printf("[boot] reset=%d heap=%u\n",(int)esp_reset_reason(),(unsigned)ESP.getFreeHeap());
  bool wifiModeOK=WiFi.mode(WIFI_AP);WiFi.setSleep(false);
  bool wifiConfigOK=WiFi.softAPConfig(LOCO_IP,LOCO_IP,LOCO_MASK);
  bool wifiStartOK=WiFi.softAP(LOCO_SSID,LOCO_PASSWORD,1,false,1);
  apOK=wifiModeOK&&wifiConfigOK&&wifiStartOK;
  bootSerial.printf("[wifi] mode=%d config=%d start=%d SSID=%s IP=%s\n",wifiModeOK,wifiConfigOK,wifiStartOK,LOCO_SSID,WiFi.softAPIP().toString().c_str());
  bootSerial.println("[boot] motor init");
  loadCalibration();loadSpeed();busOK=driver_board_init();
  bootSerial.printf("[boot] motor init=%d\n",busOK);
  if(busOK){for(int n=0;n<50;n++){if(driver_board_sync_idle()>=2)break;delay(20);}probeRange();for(int n=0;n<6;n++){driver_board_sync_idle();delay(5);}}
  tablesOK=validateTables();
  bootSerial.printf("[boot] calibration=%d range=%d tables=%d\n",calOK,rangeOK,tablesOK);
  bootReason=!busOK?"spi_init_failed":!calOK?"calibration_missing":!rangeOK?"range_unverified":!tablesOK?"target_out_of_range":!apOK?"ap_failed":portTICK_PERIOD_MS>5?"rtos_tick_too_slow":"ready";
  token=esp_random();state.nonce=esp_random();
  if(busOK&&calOK&&rangeOK&&tablesOK&&apOK&&portTICK_PERIOD_MS<=5){state.phase=BOOT_POSE;state.reason="initial_pose_moving";}
  if(busOK){taskOK=true;if(xTaskCreatePinnedToCore(motorTask,"controller_motor",8192,nullptr,22,nullptr,1)!=pdPASS){taskOK=false;bootReason="motor_task_failed";}}
  web.on("/",HTTP_GET,[]{web.send_P(200,"text/html; charset=utf-8",PAGE);});
  web.on("/calibration",HTTP_GET,[]{web.send_P(200,"text/html; charset=utf-8",CALIBRATION_PAGE);});
  web.on("/api/cal/status",HTTP_GET,calibrationStatus);web.on("/api/cal/nvs",HTTP_GET,calibrationNvsBackup);
  web.on("/api/cal/cmd",HTTP_POST,calibrationCommand);web.on("/api/cal/save",HTTP_POST,calibrationSave);
  web.on("/api/status",HTTP_GET,[]{status();});
  web.on("/api/heartbeat",HTTP_POST,[]{if(!authorized()){web.send(403);return;}portENTER_CRITICAL(&mux);state.heartbeat=millis();portEXIT_CRITICAL(&mux);web.send(204);});
  web.on("/api/stop",HTTP_POST,[]{if(!authorized()){status(403);return;}bool hasSeq=web.hasArg("seq");uint32_t seq=0;if(hasSeq&&!parseSequence(web.arg("seq"),seq)){status(400);return;}portENTER_CRITICAL(&mux);bool stale=hasSeq&&(int32_t)(seq-state.controlSeq)<=0;if(!stale&&hasSeq)state.controlSeq=seq;portEXIT_CRITICAL(&mux);if(stale){status(409);return;}requestStop("stop_requested");status();});
  web.on("/api/control",HTTP_POST,[]{
    if(!authorized()){status(403);return;}
    float f,t,x;if(!parseNumber(web.arg("forward"),f)||!parseNumber(web.arg("turn"),t)||!parseNumber(web.arg("side"),x)||fabsf(f)>1||fabsf(t)>1||fabsf(x)>1){status(400);return;}
    uint32_t seq;if(!parseSequence(web.arg("seq"),seq)){status(400);return;}bool accepted=false;
    portENTER_CRITICAL(&mux);
    if((int32_t)(seq-state.controlSeq)>0&&baseReady()&&state.feedback==BIPED_FEEDBACK_MASK&&
       (state.phase==IDLE||state.phase==PLAY||state.phase==PREPARE||state.phase==STOPPING)){
      state.controlSeq=seq;state.forward=controlDeadzone(f);state.turn=controlDeadzone(t);state.side=controlDeadzone(x);
      state.requested=(fabsf(state.forward)+fabsf(state.turn)+fabsf(state.side)>.0001f);
      state.heartbeat=millis();accepted=true;
    }
    portEXIT_CRITICAL(&mux);status(accepted?200:409);
  });
  web.on("/api/speed",HTTP_POST,[]{
    if(!authorized()){status(403);return;}
    String text=web.arg("value");int value=text.toInt();
    if(!validSpeedTenths(value)||text!=String(value)){status(400);return;}
    State speedState=snapshot();if(adjustmentMode(speedState.phase)){status(409);return;}
    if(value==snapshot().speedTenths){status();return;}
    if(!pauseForSettings()){web.send(503,"text/plain; charset=utf-8","Wait for the initial pose, then try again.");return;}
    esp_err_t e=saveSpeed(value);if(e!=ESP_OK){resumeAfterSettings();web.send(500,"text/plain; charset=utf-8","Could not save the cycle setting. Please try again.");return;}
    portENTER_CRITICAL(&mux);state.speedTenths=value;state.revision++;portEXIT_CRITICAL(&mux);status();
    resumeAfterSettings();
  });
  web.begin();
  bootSerial.println("[boot] HTTP ready");
}
void locomotionLoop(){web.handleClient();delay(2);}

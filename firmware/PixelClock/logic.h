#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace clockcore {
constexpr int MAX_ALARMS=8;
enum Key:uint8_t{NONE,UP,DOWN,LEFT,RIGHT,CONFIRM,BACK};
inline Key adcKey(int mv) {
 // 10k pullup: UP=33k, RIGHT=10k, LEFT=3.3k, DOWN=0.
 // Dead bands reject ambiguous and simultaneous presses.
 if(mv<160)return DOWN;
 if(mv>=500&&mv<=1100)return LEFT;
 if(mv>=1300&&mv<=1950)return RIGHT;
 if(mv>=2200&&mv<=2800)return UP;
 return NONE;
}
inline bool leap(int y){return y%4==0&&(y%100!=0||y%400==0);}
inline int monthDays(int y,int m){static const int d[]={31,28,31,30,31,30,31,31,30,31,30,31};return m<1||m>12?0:d[m-1]+(m==2&&leap(y));}
inline int mondayWeekday(int y,int m,int d){
 static const int t[]={0,3,2,5,0,3,5,1,4,6,2,4};
 y-=m<3;return (y+y/4-y/100+y/400+t[m-1]+d+6)%7;
}
struct Alarm{bool enabled=false;uint8_t hour=7,minute=0,days=127;};
struct AlarmEditor {
 enum Result {STAY,SAVE,LEAVE};
 uint8_t field=0;bool editing=false;
 void reset(){field=0;editing=false;}
 Result handle(Key key,Alarm& alarm){
  if(key==BACK){if(editing){editing=false;return SAVE;}return LEAVE;}
  if(key==CONFIRM){editing=!editing;return editing?STAY:SAVE;}
  if(!editing){int nav=key==UP||key==LEFT?-1:key==DOWN||key==RIGHT?1:0;field=(field+4+nav)%4;return STAY;}
  int d=key==UP||key==RIGHT?1:key==DOWN||key==LEFT?-1:0;
  if(d){if(field==0)alarm.hour=(alarm.hour+24+d)%24;else if(field==1)alarm.minute=(alarm.minute+60+d)%60;
   else if(field==2){const uint8_t patterns[]={127,31,96,0};int found=-1;for(int i=0;i<4;i++)if(alarm.days==patterns[i])found=i;alarm.days=patterns[found<0?(d>0?0:3):(found+4+d)%4];}else alarm.enabled=!alarm.enabled;}
  return STAY;
 }
};
inline bool validAlarm(const Alarm&a){return a.hour<24&&a.minute<60&&a.days<=127;}
inline bool due(const Alarm&a,int weekday,int hour,int minute){return a.enabled&&a.hour==hour&&a.minute==minute&&(a.days==0||(a.days&(1<<weekday)));}
struct AlarmEngine {
 int active=-1;int64_t started=0,snoozeAt=0;int snoozeIndex=-1;
 int64_t lastMinute[MAX_ALARMS]={};
 void stop(){active=-1;started=0;}
 void dismiss(){stop();snoozeAt=0;snoozeIndex=-1;}
 void snooze(int64_t now,int minutes){if(active<0)return;snoozeIndex=active;snoozeAt=now+minutes*60;stop();}
 int tick(Alarm* alarms,int64_t utc,int weekday,int hour,int minute,bool timeValid) {
  if(!timeValid)return -1;
  if(active>=0&&utc-started>=120)stop();
  if(snoozeAt&&utc>=snoozeAt){active=snoozeIndex;started=utc;snoozeAt=0;snoozeIndex=-1;return active;}
  for(int i=0;i<MAX_ALARMS;i++)if(due(alarms[i],weekday,hour,minute)&&lastMinute[i]!=utc/60){
   lastMinute[i]=utc/60;
   if(active<0){active=i;started=utc;if(!alarms[i].days)alarms[i].enabled=false;return i;}
  }
  return -1;
 }
};
struct Debouncer {
 Key candidate=NONE,held=NONE;uint32_t changed=0,repeatAt=0;
 Key update(Key raw,uint32_t ms,bool allowRepeat=true){
  if(raw!=candidate){candidate=raw;changed=ms;}
  if(ms-changed<35)return NONE;
  if(held!=candidate){held=candidate;repeatAt=ms+500;return held;}
  if(allowRepeat&&held>=UP&&held<=RIGHT&&(int32_t)(ms-repeatAt)>=0){repeatAt=ms+150;return held;}
  return NONE;
 }
};
} // namespace clockcore

#pragma once
#include <stdint.h>
namespace clockcore {
// LDR divider on the original PCB: a larger ADC reading means more light.
class AutoBrightness {
 // Enclosure-tuned defaults: LDR sits behind a deep front aperture so indoor ADC is ~150..800.
 int low_=15,high_=800,filtered_=0;uint8_t output_=8;bool ready_=false;
public:
 void calibrate(int low,int high){if(low>=0&&high<=4095&&high-low>=64){low_=low;high_=high;}}
 int low() const{return low_;}
 int high() const{return high_;}
 void reset(){ready_=false;}
 uint8_t value() const{return output_;}
 uint8_t sample(int adc,uint8_t cap,bool automatic){
  if(cap<8)cap=8;if(cap>128)cap=128;
  if(adc<0)adc=0;if(adc>4095)adc=4095;
  if(!ready_)filtered_=adc;else filtered_+=(adc-filtered_)/4;
  int light=filtered_<=low_+8?low_:filtered_>=high_-8?high_:filtered_;
  int target=automatic?8+(light-low_)*(cap-8)/(high_-low_):cap;
  if(!ready_||!automatic||output_>cap){output_=target;ready_=true;}
  else if(target-output_>=2||(target==cap&&output_<target))output_+=target-output_>4?4:target-output_;
  else if(output_-target>=2||(target==8&&output_>target))output_-=output_-target>4?4:output_-target;
  return output_;
 }
};
}

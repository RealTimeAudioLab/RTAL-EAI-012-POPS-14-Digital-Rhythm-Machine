// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>
#include "DT_MidiTransport.h"
#include "MPMidiMap.h"
// Control-rate MIDI clock estimator: 6 pulse window; 24 PPQN. Phase index tracked separately from the tempo estimator.
struct MPClock {
 DTClockSource source{}; uint32_t prev=0,sum=0; uint8_t count=0; bool have=false; uint16_t bpm=0; uint32_t tickUs=0; uint8_t phase=0; bool phaseStart=true;
 void reset(){*this=MPClock{};}
 bool accept(uint8_t src,uint8_t msg,uint32_t now){if(!source.owner||uint32_t(now-source.last)>=600000u){have=false;sum=count=0;bpm=0;tickUs=0;phaseStart=true;}if(!source.accept(src,now))return false;if(msg!=0xf8){if(msg==0xfa)phaseStart=true;return true;}if(phaseStart){phase=0;phaseStart=false;}else phase=(phase+1)%12;
  if(have){uint32_t dt=now-prev;if(dt>=5000&&dt<=150000){sum+=dt;if(++count==6){uint32_t b=(15000000u+sum/2)/sum; if(b>=20&&b<=300){bpm=uint16_t(b);tickUs=(sum+3)/6;if(tickUs<8333)tickUs=8333;if(tickUs>125001)tickUs=125001;}sum=count=0;}}else{sum=count=0;}}prev=now;have=true;return true;}
 bool locked(uint32_t now)const{return source.owner&&bpm&&uint32_t(now-source.last)<600000u;}
};
// Learn only free CC numbers, so standard controls / panic cannot be shadowed.
static inline bool mpLearnCC(unsigned cc){return cc>=46&&cc<120&&!mpFixedCC(cc)&&!(cc>=80&&cc<=85)&&cc!=87;}
struct MPLearn {uint8_t map[128]{}; bool bind(unsigned cc,unsigned voice,unsigned param){if(!mpLearnCC(cc)||voice>=14||param>=10)return false;uint8_t target=1+voice*10+param;if(map[cc]&&map[cc]!=target)return false;map[cc]=target;return true;} bool get(unsigned cc,unsigned &v,unsigned &p)const{if(cc>=128||!map[cc])return false;v=(map[cc]-1)/10;p=(map[cc]-1)%10;return true;}};

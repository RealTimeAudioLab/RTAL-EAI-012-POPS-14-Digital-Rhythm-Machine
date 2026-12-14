// SPDX-License-Identifier: GPL-3.0-only
// RealTimeAudioLab DRUMTRONIQUE — see CREDITS.md and LICENSE.
#pragma once
#include <stdint.h>

// One MIDI 1.0 DIN byte stream. Realtime can interrupt any message;
// system common/SysEx cancel running status. USB uses framed packets instead.
struct DTDinParser {
 uint8_t running=0,count=0,data[2]={};
 template<class Sink> void feed(uint8_t b,Sink emit){
  if(b>=0xf8){if(b==0xf8||b==0xfa||b==0xfb||b==0xfc)emit(b,0,0);return;}
  if(b&0x80){running=b<0xf0?b:0;count=0;return;}
  if(!running)return;
  const uint8_t hi=running&0xf0,need=(hi==0xc0||hi==0xd0)?1:2;
  data[count++]=b;
  if(count==need){count=0;emit(running,data[0],need==2?data[1]:0);}
 }
};
// USB MIDI 1.0: one virtual cable (0), complete channel voice messages.
// SysEx and unsupported system common messages are ignored deliberately.
template<class Sink> bool dtUsbDecode(uint8_t header,uint8_t s,uint8_t a,uint8_t b,Sink emit){
 if(header>>4)return false;
 const uint8_t cin=header&15;
 if(cin==15){if(s==0xf8||s==0xfa||s==0xfb||s==0xfc){emit(s,0,0);return true;}return false;}
 if(cin<8||cin>14||(s>>4)!=cin||a>127)return false;
 if(cin==12||cin==13)b=0;else if(b>127)return false;
 emit(s,a,b);return true;
}
// Lock to the first realtime sender until 600 ms of silence. Do not merge
// two 24-PPQN clocks or let a second transport reset the first one.
struct DTClockSource {
 uint8_t owner=0; // 0 none, 1 DIN, 2 USB
 uint32_t last=0;
 void reset(){owner=0;last=0;}
 bool accept(uint8_t source,uint32_t now){
  if(!owner||(uint32_t)(now-last)>=600000u)owner=source;
  if(owner!=source)return false;
  last=now;return true;
 }
};

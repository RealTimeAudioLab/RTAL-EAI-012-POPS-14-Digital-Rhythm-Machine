// SPDX-License-Identifier: GPL-3.0-only
// RealTimeAudioLab DRUMTRONIQUE — see CREDITS.md and LICENSE.
#pragma once
#include <stdint.h>
// Pure accumulator: caller serializes record/snapshot/reset; no division on audio task.
struct DTPerfStats {
 uint64_t dspSum=0,workSum=0; uint32_t blocks=0,dspMax=0,workMax=0,totalMax=0,xruns=0,misses=0;
 void record(uint32_t dsp,uint32_t work,uint32_t total,bool xrun,uint32_t budget){
  // Rebase only after ~288 days at 44.1 kHz/256 to avoid uint32 overflow.
  if(blocks==UINT32_MAX){blocks/=2;dspSum/=2;workSum/=2;}
  ++blocks;dspSum+=dsp;workSum+=work;if(dsp>dspMax)dspMax=dsp;if(work>workMax)workMax=work;if(total>totalMax)totalMax=total;
  if(xrun)++xruns;if(work>=budget)++misses;
 }
 uint32_t dspAvg() const{return blocks?dspSum/blocks:0;}
 uint32_t workAvg() const{return blocks?workSum/blocks:0;}
};
struct DTSystemView {DTPerfStats stats;uint32_t audioDrops=0,rtDrops=0,usbDrops=0,heap=0,psram=0,cpuMHz=0,rate=44100,frames=256,budgetUs=5805;};
void dtSystemView(DTSystemView &v);
void dtSystemReset();
void dtPanic(bool hard);

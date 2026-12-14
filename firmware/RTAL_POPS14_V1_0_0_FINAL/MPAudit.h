// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "DT_PerfStats.h"
// Optional live observation. No allocation, no I/O, no reset of synth or normal stats.
// Caller serializes start/stop and completed-block updates with statsMux.
struct MPAuditWindow {
 DTPerfStats timing{};
 uint32_t driverErrors=0,shortWrites=0,clips=0,writeMax=0,over90=0;
 uint32_t origBlocks=0,extBlocks=0,playingBlocks=0,extPlayingBlocks=0,allFxPlayingBlocks=0,activeUnion=0;
 void record(uint32_t dsp,uint32_t pre,uint32_t total,uint32_t writeUs,bool fail,bool shortTx,uint32_t clip,uint32_t active,bool ext,bool playing,bool allFx,uint32_t budget){
  timing.record(dsp,pre,total,fail||shortTx,budget);
  driverErrors+=fail;shortWrites+=shortTx;clips+=clip;activeUnion|=active;
  if(writeUs>writeMax)writeMax=writeUs;
  if(uint64_t(pre)*100>=uint64_t(budget)*90)++over90;
  if(ext){++extBlocks;if(playing){++extPlayingBlocks;if(allFx)++allFxPlayingBlocks;}}else ++origBlocks;
  playingBlocks+=playing;
 }
};

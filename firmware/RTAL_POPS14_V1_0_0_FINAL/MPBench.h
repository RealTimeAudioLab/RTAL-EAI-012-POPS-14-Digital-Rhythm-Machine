// SPDX-License-Identifier: GPL-3.0-only
// RealTimeAudioLab MINI POPS V0.7A — deterministic hardware workload and block-window counters.
#pragma once
#include "MPAdapter.h"
#include "DT_PerfStats.h"
static constexpr unsigned MP_BENCH_CASES=27;
static constexpr uint32_t MP_BENCH_WARM=173; // ~1.004 s at 44.1 kHz / 256
static inline uint32_t mpBenchBlocks(unsigned seconds){return (uint32_t(seconds)*44100u+255u)/256u;}
static inline const char *mpBenchName(unsigned i){
 if(i==0)return "IDLE";
 if(i<=20)return mp_rhythm((i-1)/10,(i-1)%10)->name;
 switch(i){case 21:return "ALL_KEYS_A";case 22:return "ALL_KEYS_B";case 23:return "EXT_DEMO";case 24:return "EXT_DENSE_DRY";case 25:return "EXT_DENSE_FX";case 26:return "EXT_POLY_LOCK_FX";default:return "INVALID";}
}
// Audio-owned, no heap allocations or large automatic objects. Neutral sounds;
// preserve delay storage pointer. All case transitions are hard resets, never SD writes.
static inline void mpBenchSetup(MPAdapter &a,unsigned i){
 MPCommand stop{};stop.type=MP_STOP_ALL;a.command(stop);a.seq.stop();a.seq.song.enabled=0;a.seq.requested=0;a.seq.variation=0;a.seq.pattern.mute=a.seq.pattern.solo=0;
 auto &p=a.seq.pattern;memset(p.cell,0,sizeof p.cell);memset(p.perf,0,sizeof p.perf);memset(p.trackLength,0,sizeof p.trackLength);
 for(auto &l:p.locks)l=MPStepLock{};
 for(auto &n:p.length)n=16;
 p.swing=p.chain=0;
 a.resetDesign();a.fx.reset();MPFXSettings fx{};MPSettings s{};
 s.playing=i!=0;s.qu=s.gu=s.ta=100;
 if(i>=1&&i<=20){s.keys=1u<<((i-1)%10);s.section=(i-1)/10;}
 else if(i==21||i==22){s.keys=1023;s.section=i-21;s.tempo=300;}
 else if(i==23){s.mode=1;for(unsigned j=0;j<16;j++){if(j%4==0)p.cell[0][0][j]=115;if(j%8==4)p.cell[0][1][j]=110;if(j%2==0)p.cell[0][3][j]=80;}}
 else if(i>=24){s.mode=1;s.tempo=300;p.swing=45;
  for(unsigned v=0;v<4;v++)for(unsigned t=0;t<14;t++)for(unsigned j=0;j<64;j++){p.cell[v][t][j]=255;p.perf[v][t][j]=0x30;}
  if(i>=25){fx.delay=fx.phaser=fx.reverb=100;fx.feedback=85;fx.rate=100;fx.time=500;}
  if(i==26){p.length[0]=16;p.length[1]=32;p.length[2]=64;p.length[3]=16;p.chain=2;for(unsigned v=0;v<4;v++)for(unsigned t=0;t<14;t++)p.trackLength[v][t]=uint8_t(3+2*(t%7));// Unique positions: four tracks and four local steps per variation.
   for(unsigned k=0;k<64;k++)p.locks[k]={uint8_t(k/16),uint8_t((k%16)/4+10),uint8_t(k%4),uint8_t(70+k%81),uint8_t((k*17)%201)};
   a.seq.song.enabled=1;a.seq.song.count=4;for(unsigned v=0;v<4;v++)a.seq.song.entry[v]={uint8_t(v),1};
  }
 }
 a.fx.set(fx);a.apply(s);
}
struct MPBenchWindow {
 DTPerfStats timing{};uint32_t over70=0,over90=0,txFail=0,shortWrite=0,clip=0,rails=0,peak=0,activeMax=0,activeUnion=0,writeMax=0;
 void add(uint32_t dsp,uint32_t pre,uint32_t total,uint32_t writeUs,bool fail,bool shortTx,uint32_t clips,uint32_t rail,uint32_t pk,uint32_t active,uint32_t budget){
  timing.record(dsp,pre,total,fail||shortTx,budget);if(uint64_t(pre)*100>=uint64_t(budget)*70)++over70;if(uint64_t(pre)*100>=uint64_t(budget)*90)++over90;
  txFail+=fail;shortWrite+=shortTx;clip+=clips;rails+=rail;if(pk>peak)peak=pk;activeUnion|=active;uint32_t n=0;for(;active;active&=active-1)++n;if(n>activeMax)activeMax=n;if(writeUs>writeMax)writeMax=writeUs;
 }
};
struct MPBenchReport {MPBenchWindow window{};uint32_t id=0,warmMiss=0,warmTX=0,stack=0;uint64_t elapsedUs=0;bool delay=false;};

// SPDX-License-Identifier: GPL-3.0-only
// RealTimeAudioLab MINI POPS — adapted from DRUMTRONIQUE V1.0.2 DT_SeqCore.h:
// four variations, packed velocity/accent cells, Q16 audio-frame clock and alternating swing.
// Independent 14-track implementation; V0.6A adds sparse mixer locks and bounded clock phase slew.
#pragma once
#include <stdint.h>
#include <string.h>
static constexpr unsigned MP_TRACKS=14, MP_VARIATIONS=4, MP_STEPS=64;
// Sparse per-step mixer locks. 255 = off, pan encoded as 0..200.
static constexpr unsigned MP_LOCK_COUNT=64;
struct MPStepLock {uint8_t v=255,t=0,s=0,level=255,pan=255;};
static constexpr uint16_t MP_TRACK_MASK=(1u<<MP_TRACKS)-1;
struct MPPattern {
 uint8_t cell[MP_VARIATIONS][MP_TRACKS][MP_STEPS]{};
 uint8_t perf[MP_VARIATIONS][MP_TRACKS][MP_STEPS]{}; // low nibble: probability loss in 10%; high: ratchets-1
 uint8_t trackLength[MP_VARIATIONS][MP_TRACKS]{}; // 0 = follow variation
 MPStepLock locks[MP_LOCK_COUNT]{};
 uint8_t length[MP_VARIATIONS]={16,16,16,16};
 uint8_t swing=0,chain=0; // 0 off, 1 AB, 2 ABCD
 uint16_t mute=0,solo=0;
};
static inline MPPattern mpDefaultPattern(){MPPattern p{};for(unsigned i=0;i<16;i++){if(i%4==0)p.cell[0][0][i]=115;if(i%8==4)p.cell[0][1][i]=110;if(i%2==0)p.cell[0][3][i]=80;}return p;}
static inline unsigned mpTrackLength(const MPPattern &p,unsigned v,unsigned t){unsigned n=p.trackLength[v][t];return n&&n<p.length[v]?n:p.length[v];}
static inline const MPStepLock *mpFindLock(const MPPattern &p,unsigned v,unsigned t,unsigned s){for(const auto &l:p.locks)if(l.v==v&&l.t==t&&l.s==s)return &l;return nullptr;}
static inline bool mpLocksValid(const MPPattern &p){for(unsigned i=0;i<MP_LOCK_COUNT;i++){const auto &l=p.locks[i];if(l.v==255){if(l.t||l.s||l.level!=255||l.pan!=255)return false;continue;}if(l.v>=4||l.t>=14||l.s>=64||(l.level>150&&l.level!=255)||(l.pan>200&&l.pan!=255)||(l.level==255&&l.pan==255))return false;for(unsigned j=0;j<i;j++){const auto &k=p.locks[j];if(k.v==l.v&&k.t==l.t&&k.s==l.s)return false;}}return true;}
enum MPSeqOp : uint8_t { SEQ_CELL,SEQ_LENGTH,SEQ_VARIATION,SEQ_SWING,SEQ_CHAIN,SEQ_MUTE,SEQ_SOLO,SEQ_CLEAR_TRACK,SEQ_PERF,SEQ_TRACK_LENGTH,SEQ_LOCK_LEVEL,SEQ_LOCK_PAN };
struct MPSeqEdit {MPSeqOp op;uint8_t v=0,t=0,s=0,value=0;};
static inline bool mpSeqEditValid(const MPSeqEdit &e){switch(e.op){
 case SEQ_TRACK_LENGTH:return e.v<4&&e.t<14&&e.value<=64;
 case SEQ_LOCK_LEVEL:return e.v<4&&e.t<14&&e.s<64&&(e.value<=150||e.value==255);
 case SEQ_LOCK_PAN:return e.v<4&&e.t<14&&e.s<64&&(e.value<=200||e.value==255);
 case SEQ_PERF:return e.v<4&&e.t<14&&e.s<64&&(e.value&15)<=10&&(e.value>>4)<=3;
 case SEQ_CELL:return e.v<4&&e.t<14&&e.s<64&&e.value!=128;
 case SEQ_LENGTH:return e.v<4&&(e.value==16||e.value==32||e.value==64);
 case SEQ_VARIATION:return e.v<4;
 case SEQ_SWING:return e.value<=45;
 case SEQ_CHAIN:return e.value<=2;
 case SEQ_MUTE:case SEQ_SOLO:return e.t<14&&e.value<=1;
 case SEQ_CLEAR_TRACK:return e.v<4&&e.t<14;
 default:return false;}}
static inline bool mpEditPattern(MPPattern &p,const MPSeqEdit &e){if(!mpSeqEditValid(e))return false;switch(e.op){
 case SEQ_TRACK_LENGTH:p.trackLength[e.v][e.t]=e.value;break;
 case SEQ_LOCK_LEVEL:case SEQ_LOCK_PAN:{MPStepLock *found=nullptr,*empty=nullptr;for(auto &l:p.locks){if(l.v==e.v&&l.t==e.t&&l.s==e.s){found=&l;break;}if(!empty&&l.v==255)empty=&l;}if(!found){if(e.value==255)break;if(!empty)return false;found=empty;*found={e.v,e.t,e.s,255,255};}if(e.op==SEQ_LOCK_LEVEL)found->level=e.value;else found->pan=e.value;if(found->level==255&&found->pan==255)*found=MPStepLock{};break;}
 case SEQ_PERF:p.perf[e.v][e.t][e.s]=e.value;break;
 case SEQ_CELL:p.cell[e.v][e.t][e.s]=e.value;break;
 case SEQ_LENGTH:p.length[e.v]=e.value;break;
 case SEQ_SWING:p.swing=e.value;break;
 case SEQ_CHAIN:p.chain=e.value;break;
 case SEQ_MUTE:if(e.value)p.mute|=1u<<e.t;else p.mute&=~(1u<<e.t);break;
 case SEQ_SOLO:if(e.value)p.solo|=1u<<e.t;else p.solo&=~(1u<<e.t);break;
 case SEQ_CLEAR_TRACK:memset(p.cell[e.v][e.t],0,64);memset(p.perf[e.v][e.t],0,64);for(auto &l:p.locks)if(l.v==e.v&&l.t==e.t)l=MPStepLock{};break;
 case SEQ_VARIATION:break;
 }return true;}
// Song entries reference the four in-memory variations. Each entry repeats whole
// variations, not 16-step bars. Song loops; no SD I/O during playback.
struct MPSongEntry { uint8_t var=0, repeats=1; };
struct MPSong { uint8_t enabled=0,count=2; MPSongEntry entry[16]={{0,1},{1,1}}; };
static inline bool mpSongValid(const MPSong &s){if(s.enabled>1||s.count<1||s.count>16)return false;for(unsigned i=0;i<16;i++)if(s.entry[i].var>3||s.entry[i].repeats<1||s.entry[i].repeats>16)return false;return true;}
struct MPSequencer {
 MPSong song{}; uint8_t songPos=0,songRepeat=0;
 MPPattern pattern=mpDefaultPattern();
 uint8_t requested=0,variation=0,next=0,current=255,activeLength=16;
 bool running=false,firstBar=true,manual=false;
 // Audio owner; source stays immutable until the caller observes nullptr.
 const MPPattern *pendingPattern=nullptr; uint8_t pendingVariation=0;
 bool queuePattern(const MPPattern &p,uint8_t v){if(pendingPattern||v>=4)return false;pendingPattern=&p;pendingVariation=v;if(!running)commitPattern();return true;}
 void commitPattern(){if(!pendingPattern)return;const uint16_t mute=pattern.mute,solo=pattern.solo;pattern=*pendingPattern;pattern.mute=mute;pattern.solo=solo;requested=pendingVariation;manual=true;pendingPattern=nullptr;if(!running){variation=requested;activeLength=pattern.length[variation];}}
 // Preview the next variation boundary, including song repeat progression.
 uint8_t nextVariation()const{if(song.enabled){unsigned p=songPos;if(!firstBar&&songRepeat+1>=song.entry[p].repeats)p=(p+1)%song.count;return song.entry[p].var;}if(pendingPattern)return pendingVariation;if(firstBar||manual)return requested;if(pattern.chain==1)return variation==0?1:0;if(pattern.chain==2)return (variation+1)%4;return requested;}

 uint32_t rng=0x9e3779b9; uint8_t ratLeft[14]{},ratVel[14]{}; uint8_t hitStep[14]{}; int64_t ratDue[14]{},ratPeriod[14]{};
 void clearRat(){memset(ratLeft,0,sizeof ratLeft);}
 uint32_t steps=0;int64_t remaining=0; // Q16 frames until next step; fractional remainder retained
 int64_t phaseDebt=0,phaseError=0;uint64_t extPeriod=0;
 uint16_t tempo=120;uint64_t period=(44100ULL*60*65536)/(4*120);
 void setTempo(uint16_t bpm){if(bpm>=20&&bpm<=300&&tempo!=bpm){tempo=bpm;period=(44100ULL*60*65536)/(4*bpm);}}
 // EXT clock discipline: 12 MIDI ticks = two sixteenth steps (swing pair).
 // Correct future intervals, not already queued ratchets. Nearest pair, bounded slew.
 void clearPhase(){phaseDebt=phaseError=0;extPeriod=0;}
 void phasePulse(uint32_t tickUs,uint8_t tickIndex){if(!running||tickUs<8333||tickUs>125001)return;extPeriod=(uint64_t(tickUs)*44100*6*65536+500000)/1000000; if(tickIndex%12)return;
  if(firstBar){phaseError=phaseDebt=0;return;}int64_t pair=int64_t(extPeriod*2),err=remaining;if(next&1)err+=int64_t(extPeriod*(100-pattern.swing)/100);err%=pair;if(err>pair/2)err-=pair;if(err< -pair/2)err+=pair;phaseError=err;phaseDebt=-err;}
 bool edit(const MPSeqEdit &e){if(!mpEditPattern(pattern,e))return false;if(e.op==SEQ_VARIATION){requested=e.v;manual=true;if(!running)variation=requested;}return true;}
 void start(){clearRat();clearPhase();rng=0x9e3779b9;songPos=0;songRepeat=0;running=true;firstBar=true;manual=false;variation=requested;next=0;current=255;steps=0;remaining=0;activeLength=pattern.length[variation];}
 void stop(){clearRat();clearPhase();running=false;current=255;remaining=0;next=0;commitPattern();}
 // Called before rendering the sample on which the next step is due.
 template<class Hit> void fire(Hit hit){if(!running)return;
  for(unsigned t=0;t<14;t++)if(ratLeft[t]&&ratDue[t]<=0){if(!(pattern.mute&(1u<<t))&&(!pattern.solo||(pattern.solo&(1u<<t))))hit(t,ratVel[t]);--ratLeft[t];ratDue[t]+=ratPeriod[t];}
  if(remaining>0)return;
  clearRat();
  if(next==0){commitPattern();if(song.enabled){
   if(!firstBar){if(++songRepeat>=song.entry[songPos].repeats){songRepeat=0;songPos=(songPos+1)%song.count;}}
   variation=song.entry[songPos].var;
  }else if(firstBar||manual){variation=requested;}else if(pattern.chain==1){variation=variation==0?1:0;}else if(pattern.chain==2){variation=(variation+1)%4;}else variation=requested;
   firstBar=false;manual=false;activeLength=pattern.length[variation];}
  current=next;const uint64_t base=extPeriod?extPeriod:period;int64_t interval=int64_t(base*(100+(current&1?-int(pattern.swing):int(pattern.swing)))/100);int64_t limit=int64_t(base/8);int64_t corr=phaseDebt>limit?limit:phaseDebt< -limit?-limit:phaseDebt;interval+=corr;phaseDebt-=corr;for(unsigned t=0;t<MP_TRACKS;t++){if((pattern.mute&(1u<<t))||(pattern.solo&&!(pattern.solo&(1u<<t))))continue;unsigned len=pattern.trackLength[variation][t];unsigned local=current%(len&&len<activeLength?len:activeLength);unsigned x=pattern.cell[variation][t][local];if(!x)continue;unsigned vel=x&127;if(x&128){vel+=20;if(vel>127)vel=127;}if(!vel)continue;unsigned f=pattern.perf[variation][t][local],loss=f&15;
  if(loss){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;if(rng%100>=100-loss*10)continue;}
  hitStep[t]=local;hit(t,vel);unsigned count=1+(f>>4);if(count>1){ratLeft[t]=count-1;ratVel[t]=vel;ratPeriod[t]=interval/count;ratDue[t]=remaining+ratPeriod[t];}}
  ++steps;next=(next+1)%activeLength;
  // Same alternating swing convention as DT_SeqCore; calculate only at step boundaries.
  remaining+=interval;
 }
 uint32_t span(uint32_t limit)const{if(!running)return limit;int64_t due=remaining;for(unsigned t=0;t<14;t++)if(ratLeft[t]&&ratDue[t]<due)due=ratDue[t];if(due<=0)return 0;uint64_t n=(uint64_t(due)+65535)>>16;return n<limit?uint32_t(n):limit;}
 void advance(uint32_t n){if(running){int64_t d=int64_t(n)<<16;remaining-=d;for(unsigned t=0;t<14;t++)if(ratLeft[t])ratDue[t]-=d;}}
};

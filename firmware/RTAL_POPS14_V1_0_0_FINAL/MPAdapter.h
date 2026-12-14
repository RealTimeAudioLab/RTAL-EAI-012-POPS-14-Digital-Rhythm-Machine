// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>
#include <string.h>
#include "MPSeq.h"
#include "MPDesign.h"
#include "MPFX.h"
extern "C" {
#include "mp_engine.h"
}
struct MPSettings {
 uint16_t keys=1u<<5, tempo=120;
 uint8_t section=0, volume=80, balance=50, qu=70, gu=70, ta=70, playing=0, mode=0;
};
enum MPCommandType : uint8_t { MP_SETTINGS, MP_PAD, MP_STOP_ALL, MP_SEQ_EDIT, MP_DESIGN_EDIT, MP_DESIGN_RESET_ALL, MP_RECALL, MP_FX, MP_PHASE, MP_RECALL_KIT, MP_RECALL_PATTERN, MP_RECALL_PERFORMANCE, MP_RECALL_SONG };
struct MPCommand { MPCommandType type; MPSettings settings; uint8_t voice, velocity; MPSeqEdit edit{}; MPDesignEdit design{}; MPFXSettings fx{}; uint32_t tickUs=0; bool preserveKit=false; };
// Consecutive MIDI notes for the 14 voices; shared by RX, TX and PAD labels.
static constexpr uint8_t MP_NOTES[14]={53,54,55,56,57,58,59,60,61,62,63,64,65,66};
static inline int mpNoteVoice(uint8_t n){for(int i=0;i<14;i++)if(MP_NOTES[i]==n)return i;return -1;}
static inline bool mpValid(const MPSettings &s){return s.keys<=1023&&s.tempo>=20&&s.tempo<=300&&s.section<=1&&s.volume<=100&&s.balance<=100&&s.qu<=100&&s.gu<=100&&s.ta<=100&&s.playing<=1&&s.mode<=1;}
struct MPPrepared;
struct MPAdapter {
 // Audio-owner only. The caller retains the prepared mailbox until acknowledgement.
 const MPPrepared *pendingPerformance=nullptr;
 void (*performanceCommit)(MPAdapter&,const MPPrepared&)=nullptr;
 void finishPerformance(){if(pendingPerformance&&!seq.pendingPattern){auto *p=pendingPerformance;auto f=performanceCommit;pendingPerformance=nullptr;performanceCommit=nullptr;f(*this,*p);}}
 MPFX fx{}; void (*seqOut)(uint8_t,uint8_t)=nullptr;
 mp_t engine{}; MPSettings state{}; MPSequencer seq{};
 MPDesignValues designValues[MP_VOICES]{}; mp_design_voice_t design[MP_VOICES]{}, effective[MP_VOICES]{}; uint8_t lockedLevel[14]{},lockedPan[14]{}; int32_t rightLP=0;
 void refreshVoice(unsigned v){effective[v]=design[v];if(lockedLevel[v]!=255)effective[v].spec.gain=mpScale(MP_SPEC[v].gain,lockedLevel[v]);if(lockedPan[v]!=255){int pan=int(lockedPan[v])-100;effective[v].left=65536*(100-(pan>0?pan:0))/100;effective[v].right=65536*(100+(pan<0?pan:0))/100;}}
 void clearLocks(){memset(lockedLevel,255,sizeof lockedLevel);memset(lockedPan,255,sizeof lockedPan);for(unsigned v=0;v<14;v++)refreshVoice(v);}
 void setHitLocks(unsigned v,const MPStepLock *l){uint8_t level=l?l->level:255,pan=l?l->pan:255;if(lockedLevel[v]==level&&lockedPan[v]==pan)return;lockedLevel[v]=level;lockedPan[v]=pan;refreshVoice(v);}
 void resetDesign(){for(unsigned v=0;v<MP_VOICES;v++){if(mpStructuralChange(designValues[v],MPDesignValues{} )&&state.mode)mp_reset_voice(&engine,v);designValues[v]=MPDesignValues{};design[v]=mpFactoryVoice(v);}clearLocks();}
 void editDesign(const MPDesignEdit &e){if(!mpDesignValid(e.voice,e.values))return;if(state.mode&&mpStructuralChange(designValues[e.voice],e.values))mp_reset_voice(&engine,e.voice);designValues[e.voice]=e.values;design[e.voice]=e.prepared;refreshVoice(e.voice);}
 void apply(const MPSettings &s){
  if(!mpValid(s))return;
  if(s.mode!=state.mode){clearLocks();seq.stop();mp_init(&engine);rightLP=0;fx.reset();}
  if(engine.req_keys!=s.keys||engine.req_section!=s.section)mp_set_keys(&engine,s.keys,s.section);
  if(engine.req_tempo!=s.tempo)mp_set_tempo(&engine,s.tempo);
  if(engine.req_volume!=s.volume||engine.req_balance!=s.balance)mp_set_level(&engine,s.volume,s.balance);
  if(engine.req_extra[0]!=s.qu||engine.req_extra[1]!=s.gu||engine.req_extra[2]!=s.ta)mp_set_extra(&engine,s.qu,s.gu,s.ta);
  seq.setTempo(s.tempo);
  if(s.mode&&s.playing){if(!seq.running){clearLocks();seq.start();}}else if(seq.running){seq.stop();clearLocks();}
  const bool originalPlay=!s.mode&&s.playing;
  if(engine.req_play!=originalPlay)mp_play(&engine,originalPlay);
  state=s;
  // Commit settings at the command boundary, including stop/start pairs in one block.
  int32_t dummy[2]={};mp_render(&engine,dummy,0);
 }
 void begin(){mp_init(&engine);rightLP=0;resetDesign();apply(MPSettings{});}
 void pad(uint8_t v,uint8_t velocity){if(v>=MP_VOICES||velocity==0||velocity>127)return;int32_t q=int32_t(velocity)*65536/127;if(v>=MP_QU)q=q*(v==MP_QU?state.qu:v==MP_GU?state.gu:state.ta)/100;if(q)mp_trigger(&engine,v,q);}
 void command(const MPCommand &c){if(c.type==MP_SETTINGS){MPSettings s=c.settings;
  // Control still displays the old kit until the audio acknowledgement.
  if(c.preserveKit){s.volume=state.volume;s.balance=state.balance;s.qu=state.qu;s.gu=state.gu;s.ta=state.ta;}apply(s); }else if(c.type==MP_PAD){if(c.voice<14)setHitLocks(c.voice,nullptr);pad(c.voice,c.velocity);}else if(c.type==MP_SEQ_EDIT)seq.edit(c.edit);else if(c.type==MP_DESIGN_EDIT)editDesign(c.design);else if(c.type==MP_DESIGN_RESET_ALL)resetDesign();else if(c.type==MP_FX)fx.set(c.fx);else if(c.type==MP_PHASE){if(c.tickUs)seq.phasePulse(c.tickUs,c.voice);else seq.clearPhase();}else if(c.type==MP_STOP_ALL){MPSettings s=state;s.playing=0;seq.stop();clearLocks();mp_init(&engine);rightLP=0;fx.reset();apply(s);}finishPerformance();}
 void render(int32_t *out,uint32_t frames){memset(out,0,frames*2*sizeof(int32_t));if(!state.mode){mp_render(&engine,out,frames);return;}
  uint32_t pos=0,fxPos=0;while(pos<frames){
  if(pendingPerformance&&seq.running&&seq.next==0&&seq.remaining<=0){
   // Flush the old FX settings for samples before the exact boundary.
   if(pos>fxPos)fx.process(out+2*fxPos,pos-fxPos);
   fxPos=pos;
   seq.commitPattern();finishPerformance();
  }
  seq.fire([this](unsigned t,unsigned v){setHitLocks(t,mpFindLock(seq.pattern,seq.variation,t,seq.hitStep[t]));pad(t,v);if(seqOut)seqOut(t,v);});uint32_t n=seq.span(frames-pos);if(!n)break;uint16_t audible=MP_TRACK_MASK&~seq.pattern.mute;if(seq.pattern.solo)audible&=seq.pattern.solo;mp_render_extended(&engine,&rightLP,effective,audible,out+2*pos,n);seq.advance(n);pos+=n;}fx.process(out+2*fxPos,frames-fxPos);
 }
};
static inline int32_t mpToI2S(int32_t q){if(q>32767)q=32767;if(q<-32768)q=-32768;return q*65536;}

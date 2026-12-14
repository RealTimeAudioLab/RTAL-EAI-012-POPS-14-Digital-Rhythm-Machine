// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "MPAdapter.h"
#include <initializer_list>
// Store canonical user values, never compiler padding, pointers or DSP state.
enum MPRecordKind : uint8_t { MP_KIT=0, MP_PATTERN=1, MP_PERFORMANCE=2, MP_SONG=3 };
struct MPProject {
 char name[24]="UNTITLED";
 MPSettings settings{}; MPPattern pattern=mpDefaultPattern();
 MPDesignValues design[14]{}; MPSong song{}; uint8_t variation=0; MPFXSettings fx{};
};
static inline bool mpProjectValid(const MPProject &p){
 bool end=false;for(char c:p.name){if(!c){end=true;continue;}if(end||c<32||c>126)return false;}
 if(!end||!p.name[0]||!mpValid(p.settings)||p.settings.playing||p.variation>3||!mpSongValid(p.song)||!mpFXValid(p.fx))return false;
 if(p.pattern.chain>2||p.pattern.swing>45||((p.pattern.mute|p.pattern.solo)&~MP_TRACK_MASK))return false;
 for(unsigned v=0;v<4;v++){if(p.pattern.length[v]!=16&&p.pattern.length[v]!=32&&p.pattern.length[v]!=64)return false;for(auto &track:p.pattern.cell[v])for(auto x:track)if(x==128)return false;for(auto &track:p.pattern.perf[v])for(auto x:track)if((x&15)>10||(x>>4)>3)return false;}
 if(!mpLocksValid(p.pattern))return false;
 for(auto &v:p.pattern.trackLength)for(auto n:v)if(n>64)return false;
 for(unsigned v=0;v<14;v++)if(!mpDesignValid(v,p.design[v]))return false;
 return true;
}
static inline bool mpName(MPProject &p,const char *s){if(!s)return false;size_t n=strlen(s);if(!n||n>23)return false;for(size_t i=0;i<n;i++)if(s[i]<32||s[i]>126)return false;memset(p.name,0,24);memcpy(p.name,s,n);return true;}
// Only KIT-owned fields; never copy transport, clock, rhythm or sequencer position.
static inline void mpKitSettings(MPSettings &dst,const MPSettings &src){dst.volume=src.volume;dst.balance=src.balance;dst.qu=src.qu;dst.gu=src.gu;dst.ta=src.ta;}
static inline bool mpLibraryAllowed(MPRecordKind kind,bool save,bool preview,bool running,bool extended=false){return !running||preview||kind==MP_KIT||((kind==MP_PATTERN||kind==MP_PERFORMANCE)&&(save||extended))||(kind==MP_SONG&&extended);}
static inline bool mpSameKitSettings(const MPSettings &a,const MPSettings &b){return a.volume==b.volume&&a.balance==b.balance&&a.qu==b.qu&&a.gu==b.gu&&a.ta==b.ta;}
// All record types carry a complete snapshot, with recall scopes defined here.
static inline MPProject mpMerge(const MPProject &now,const MPProject &file,MPRecordKind kind){
 if(kind==MP_PERFORMANCE||kind==MP_SONG){MPProject p=file;if(kind==MP_SONG){p.song.enabled=1;p.settings.mode=1;}return p;}
 MPProject p=now;memcpy(p.name,file.name,24);
 if(kind==MP_KIT){memcpy(p.design,file.design,sizeof(p.design));mpKitSettings(p.settings,file.settings);p.pattern.mute=file.pattern.mute;p.pattern.solo=file.pattern.solo;p.fx=file.fx;}
 if(kind==MP_PATTERN){memcpy(p.pattern.cell,file.pattern.cell,sizeof(p.pattern.cell));memcpy(p.pattern.length,file.pattern.length,4);memcpy(p.pattern.perf,file.pattern.perf,sizeof(p.pattern.perf));memcpy(p.pattern.trackLength,file.pattern.trackLength,sizeof(p.pattern.trackLength));memcpy(p.pattern.locks,file.pattern.locks,sizeof(p.pattern.locks));p.pattern.swing=file.pattern.swing;p.pattern.chain=file.pattern.chain;p.settings.tempo=file.settings.tempo;p.variation=file.variation;}
 return p;
}
// Derived factory designs, not claims about historical factory kits.
static constexpr unsigned MP_FACTORY_COUNT=8;
static inline bool mpFactoryKit(unsigned slot,MPProject &p){if(slot>=MP_FACTORY_COUNT)return false;p=MPProject{};const char *names[]={"ORIGINAL","DEEP ANALOG","TIGHT PERC","BRIGHT METAL","DARK ROOM","LATIN STEREO","WIDE VINTAGE","SOFT LOUNGE"};mpName(p,names[slot]);
 for(unsigned v=0;v<14;v++){auto &d=p.design[v];switch(slot){case 1:if(mpParamAvailable(v,MP_PITCH))d.p[MP_PITCH]=-5;if(mpParamAvailable(v,MP_DECAY))d.p[MP_DECAY]=125;break;case 2:if(mpParamAvailable(v,MP_DECAY))d.p[MP_DECAY]=65;if(mpParamAvailable(v,MP_CLICK))d.p[MP_CLICK]=135;break;case 3:if(mpParamAvailable(v,MP_TONE))d.p[MP_TONE]=5;if(mpParamAvailable(v,MP_DRIVE))d.p[MP_DRIVE]=120;break;case 4:if(mpParamAvailable(v,MP_TONE))d.p[MP_TONE]=-5;if(mpParamAvailable(v,MP_DECAY))d.p[MP_DECAY]=120;break;case 5:if(v>=7)d.p[MP_PAN]=(int(v)%2?35:-35);if(v>=7)d.p[MP_LEVEL]=115;break;case 6:if(v)d.p[MP_PAN]=(int(v)%2?55:-55);break;case 7:d.p[MP_LEVEL]=80;if(mpParamAvailable(v,MP_TONE))d.p[MP_TONE]=-3;if(mpParamAvailable(v,MP_DRIVE))d.p[MP_DRIVE]=75;break;}}
 return mpProjectValid(p);}
// Fixed format: magic/version/kind/reserved/length/CRC32; payload little endian.
static constexpr size_t MP_PAYLOAD_V1=24+4+9+4*14*64+4+2+4+14*10*2+2+16*2+1;
static constexpr size_t MP_RECORD_V1=16+MP_PAYLOAD_V1;
static constexpr size_t MP_PAYLOAD_V2=MP_PAYLOAD_V1+4*14*64+7;
static constexpr size_t MP_RECORD_V2=16+MP_PAYLOAD_V2;
static constexpr size_t MP_PAYLOAD=MP_PAYLOAD_V2+4*14+MP_LOCK_COUNT*5;
static constexpr size_t MP_RECORD=16+MP_PAYLOAD;
static inline uint32_t mpCRC(const uint8_t *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(int i=0;i<8;i++)c=(c>>1)^(0xedb88320u & (0u-(c&1u)));}return ~c;}
static inline void mpW16(uint8_t *&p,uint16_t v){*p++=v;*p++=v>>8;}
static inline void mpW32(uint8_t *&p,uint32_t v){mpW16(p,v);mpW16(p,v>>16);}
static inline uint16_t mpR16(const uint8_t *&p){uint16_t v=p[0]|uint16_t(p[1])<<8;p+=2;return v;}
static inline uint32_t mpR32(const uint8_t *&p){uint32_t lo=mpR16(p);return lo|(uint32_t(mpR16(p))<<16);}
static inline bool mpEncode(const MPProject &x,MPRecordKind kind,uint8_t *out,size_t n){if(n!=MP_RECORD||kind>MP_SONG||!mpProjectValid(x))return false;uint8_t *p=out+16;memcpy(p,x.name,24);p+=24;mpW16(p,x.settings.keys);mpW16(p,x.settings.tempo);for(auto v:{x.settings.section,x.settings.volume,x.settings.balance,x.settings.qu,x.settings.gu,x.settings.ta,x.settings.playing,x.settings.mode,uint8_t(0)})*p++=v;
 memcpy(p,x.pattern.cell,sizeof(x.pattern.cell));p+=sizeof(x.pattern.cell);memcpy(p,x.pattern.length,4);p+=4;*p++=x.pattern.swing;*p++=x.pattern.chain;mpW16(p,x.pattern.mute);mpW16(p,x.pattern.solo);for(auto &d:x.design)for(auto v:d.p)mpW16(p,uint16_t(v));*p++=x.song.enabled;*p++=x.song.count;for(auto e:x.song.entry){*p++=e.var;*p++=e.repeats;}*p++=x.variation;memcpy(p,x.pattern.perf,sizeof(x.pattern.perf));p+=sizeof(x.pattern.perf);*p++=x.fx.delay;*p++=x.fx.feedback;*p++=x.fx.phaser;*p++=x.fx.rate;*p++=x.fx.reverb;mpW16(p,x.fx.time);for(auto &v:x.pattern.trackLength)for(auto t:v)*p++=t;for(auto l:x.pattern.locks){*p++=l.v;*p++=l.t;*p++=l.s;*p++=l.level;*p++=l.pan;}if(size_t(p-out)!=n)return false;p=out;mpW32(p,0x34504d52);mpW16(p,3);*p++=kind;*p++=0;mpW32(p,MP_PAYLOAD);mpW32(p,mpCRC(out+16,MP_PAYLOAD));return true;}
static inline bool mpDecode(const uint8_t *in,size_t n,MPRecordKind kind,MPProject &x){if((n!=MP_RECORD&&n!=MP_RECORD_V1&&n!=MP_RECORD_V2)||kind>MP_SONG)return false;unsigned version=n==MP_RECORD_V1?1:n==MP_RECORD_V2?2:3;const uint8_t *p=in;if(mpR32(p)!=0x34504d52||mpR16(p)!=version||*p++!=kind||*p++!=0||mpR32(p)!=n-16||mpR32(p)!=mpCRC(in+16,n-16))return false;MPProject a{};memcpy(a.name,p,24);p+=24;a.settings.keys=mpR16(p);a.settings.tempo=mpR16(p);a.settings.section=*p++;a.settings.volume=*p++;a.settings.balance=*p++;a.settings.qu=*p++;a.settings.gu=*p++;a.settings.ta=*p++;a.settings.playing=*p++;a.settings.mode=*p++;if(*p++)return false;memcpy(a.pattern.cell,p,sizeof(a.pattern.cell));p+=sizeof(a.pattern.cell);memcpy(a.pattern.length,p,4);p+=4;a.pattern.swing=*p++;a.pattern.chain=*p++;a.pattern.mute=mpR16(p);a.pattern.solo=mpR16(p);for(auto &d:a.design)for(auto &v:d.p){uint16_t u=mpR16(p);v=int16_t(u<32768?int(u):int(u)-65536);}a.song.enabled=*p++;a.song.count=*p++;for(auto &e:a.song.entry){e.var=*p++;e.repeats=*p++;}a.variation=*p++;if(version>=2){memcpy(a.pattern.perf,p,sizeof(a.pattern.perf));p+=sizeof(a.pattern.perf);a.fx.delay=*p++;a.fx.feedback=*p++;a.fx.phaser=*p++;a.fx.rate=*p++;a.fx.reverb=*p++;a.fx.time=mpR16(p);}if(version>=3){for(auto &v:a.pattern.trackLength)for(auto &t:v)t=*p++;for(auto &l:a.pattern.locks){l.v=*p++;l.t=*p++;l.s=*p++;l.level=*p++;l.pan=*p++;}}if(size_t(p-in)!=n||!mpProjectValid(a))return false;x=a;return true;}
struct MPPrepared {MPProject project;mp_design_voice_t voices[14];};
static inline bool mpPrepareProject(const MPProject &p,MPPrepared &r){if(!mpProjectValid(p))return false;for(unsigned i=0;i<14;i++)if(!mpPrepareVoice(i,p.design[i],r.voices[i]))return false;r.project=p;return true;}
static inline void mpRecall(MPAdapter &a,const MPPrepared &r){const auto &p=r.project;a.seq.stop();mp_init(&a.engine);a.rightLP=0;a.seq.pattern=p.pattern;a.seq.song=p.song;a.seq.requested=p.variation;a.seq.variation=p.variation;a.seq.current=255;a.seq.steps=0;a.seq.songPos=0;a.seq.songRepeat=0;memcpy(a.designValues,p.design,sizeof(p.design));memcpy(a.design,r.voices,sizeof(r.voices));a.clearLocks();a.fx.reset();a.fx.set(p.fx);a.apply(p.settings);}

// Audio owner only, at a block boundary. Prepared coefficients are immutable.
// Structural voice edits use the established per-voice reset rule; mixer-only
// edits retain voice state and currently active per-step locks.
static inline void mpRecallKit(MPAdapter &a,const MPPrepared &r){
 const auto &p=r.project;
 for(unsigned v=0;v<14;v++){
  if(a.state.mode&&mpStructuralChange(a.designValues[v],p.design[v]))mp_reset_voice(&a.engine,v);
  a.designValues[v]=p.design[v];a.design[v]=r.voices[v];a.refreshVoice(v);
 }
 a.seq.pattern.mute=p.pattern.mute;a.seq.pattern.solo=p.pattern.solo;
 a.fx.setKit(p.fx);
 MPSettings s=a.state;mpKitSettings(s,p.settings);a.apply(s);
}

// Full live performance = new pattern bank + prepared kit at the same sample
// boundary. Preserve tempo/transport/clock, original rhythm and song state.
// STOP commits the pending bank and kit before the next queued command.
static inline bool mpQueuePerformance(MPAdapter &a,const MPPrepared &r){
 if(a.pendingPerformance||!a.seq.queuePattern(r.project.pattern,r.project.variation))return false;
 a.pendingPerformance=&r;a.performanceCommit=mpRecallKit;a.finishPerformance();return true;
}

// Same sample boundary as live PERF, but restart the new arrangement at entry 0.
// Do not call seq.start(): remaining, tempo, phase debt and clock stay intact.
static inline void mpRecallSongKit(MPAdapter &a,const MPPrepared &r){
 a.seq.song=r.project.song;a.seq.song.enabled=1;
 a.seq.songPos=0;a.seq.songRepeat=0;a.seq.firstBar=true;
 a.seq.requested=a.seq.song.entry[0].var;
 if(!a.seq.running){a.seq.variation=a.seq.requested;a.seq.activeLength=a.seq.pattern.length[a.seq.variation];}
 mpRecallKit(a,r);
}
static inline bool mpQueueSong(MPAdapter &a,const MPPrepared &r){
 if(a.pendingPerformance||!a.seq.queuePattern(r.project.pattern,r.project.song.entry[0].var))return false;
 a.pendingPerformance=&r;a.performanceCommit=mpRecallSongKit;a.finishPerformance();return true;
}

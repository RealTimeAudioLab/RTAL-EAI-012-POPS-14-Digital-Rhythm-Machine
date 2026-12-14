// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>
// User-approved spreadsheet: CC Wunsch, not the draft proposal.
enum MPMidiCC : uint8_t {
 CC_VOLUME=7,
 CC_BALANCE=86,
 CC_TAMBOURINE=89,
 CC_QUIJADA=90,
 CC_GUIRO=77,
 CC_SECTION=78,
 CC_VOICE=14,
 CC_PITCH=106,
 CC_DECAY=109,
 CC_DRIVE=110,
 CC_TONE=111,
 CC_CLICK=112,
 CC_BODY=115,
 CC_RATE=118,
 CC_JITTER=119,
 CC_LEVEL=75,
 CC_PAN=76,
 CC_TEMPO=28,
 CC_CHAIN=52,
 CC_SWING=29,
 CC_VARIATION=104,
 CC_MUTE=102,
 CC_SOLO=103,
 CC_TRANSPORT=105,
 CC_DELAY=20,
 CC_DELAY_TIME=22,
 CC_FEEDBACK=23,
 CC_PHASER=30,
 CC_PHASER_RATE=24,
 CC_REVERB=26,
 CC_BANK=32,
 CC_PANIC=120,
 CC_STOP_TAILS=123
};
static constexpr uint8_t MP_FIXED_CC[]={CC_VOLUME,CC_BALANCE,CC_TAMBOURINE,CC_QUIJADA,CC_GUIRO,CC_SECTION,CC_VOICE,CC_PITCH,CC_DECAY,CC_DRIVE,CC_TONE,CC_CLICK,CC_BODY,CC_RATE,CC_JITTER,CC_LEVEL,CC_PAN,CC_TEMPO,CC_CHAIN,CC_SWING,CC_VARIATION,CC_MUTE,CC_SOLO,CC_TRANSPORT,CC_DELAY,CC_DELAY_TIME,CC_FEEDBACK,CC_PHASER,CC_PHASER_RATE,CC_REVERB,CC_BANK,CC_PANIC,CC_STOP_TAILS};
static constexpr uint8_t MP_SOUND_CC[]={CC_PITCH,CC_DECAY,CC_DRIVE,CC_TONE,CC_CLICK,CC_BODY,CC_RATE,CC_JITTER,CC_LEVEL,CC_PAN};
static constexpr uint8_t MP_FX_CC[]={CC_DELAY,CC_DELAY_TIME,CC_FEEDBACK,CC_PHASER,CC_PHASER_RATE,CC_REVERB};
static inline bool mpFixedCC(unsigned cc){for(auto x:MP_FIXED_CC)if(x==cc)return true;return false;}
static inline int mpSoundCC(unsigned cc){for(unsigned i=0;i<10;i++)if(MP_SOUND_CC[i]==cc)return i;return -1;}
static inline int mpFXCC(unsigned cc){for(unsigned i=0;i<6;i++)if(MP_FX_CC[i]==cc)return i;return -1;}
// CC22/26: clamp physical range 4..105, normalize linearly to output range.
static inline unsigned mpLimitedCC(unsigned v){return v<=4?0:v>=105?101:v-4;}
static inline unsigned mpFXValue(unsigned i,unsigned v){if(i==1)return 20+(mpLimitedCC(v)*480+50)/101;if(i==5)return (mpLimitedCC(v)*100+50)/101;if(i==2)return (v*85+63)/127;return (v*100+63)/127;}
static inline unsigned mpMidiVoice(unsigned v){return v*14u/128u;}
// PC bank independent of mode; 2 -> MP_SONG (record kind 3), not PERF.
static inline int mpPCRecordKind(unsigned bank){return bank==0?0:bank==1?1:bank==2?3:-1;}
struct MPMidiInputState {
 uint8_t bank[2]{}, edge[2]{}; // per DIN / USB; shared OMNI edit selection
 bool selectBank(unsigned src,unsigned v){if(src<1||src>2||v>2)return false;bank[src-1]=v;return true;}
 int recordKind(unsigned src)const{return src>=1&&src<=2?mpPCRecordKind(bank[src-1]):-1;}
 bool rise(unsigned src,unsigned cc,unsigned value){if(src<1||src>2||(cc!=CC_MUTE&&cc!=CC_SOLO))return false;uint8_t bit=cc==CC_MUTE?1:2;auto &e=edge[src-1];bool rising=value>=64&&!(e&bit);if(value>=64)e|=bit;else e&=uint8_t(~bit);return rising;}
};

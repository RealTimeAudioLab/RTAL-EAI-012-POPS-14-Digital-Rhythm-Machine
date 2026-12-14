// SPDX-License-Identifier: GPL-3.0-only
// Control-side PAT geometry and presentation. No audio code or persistent data.
#pragma once
#include "MPSeq.h"
static constexpr uint8_t MP_GROUP_FIRST[]={0,4,7,11};
static constexpr uint8_t MP_GROUP_COUNT[]={4,3,4,3};
static inline unsigned mpPatGroup(unsigned t){return t<4?0:t<7?1:t<11?2:3;}
static inline int mpPatTrack(unsigned g,unsigned row){return g<4&&row<MP_GROUP_COUNT[g]?MP_GROUP_FIRST[g]+row:-1;}
static inline unsigned mpPatColumn(unsigned page,unsigned col){return page*16+col;}
static inline unsigned mpPatNextVelocity(unsigned v){return v<40?40:v<80?80:v<110?110:v<127?127:40;}
static inline uint8_t mpPatToggle(uint8_t cell,unsigned vel,bool accent){return cell?0:uint8_t(vel|(accent?128:0));}
static inline uint8_t mpPatVelocity(uint8_t cell){return cell?uint8_t((cell&128)|mpPatNextVelocity(cell&127)):0;}
static inline uint8_t mpPatAccent(uint8_t cell){return cell?uint8_t(cell^128):0;}
static inline uint8_t mpPatProbability(uint8_t f){return uint8_t((f&0xf0)|((f&15)==10?0:(f&15)+1));}
static inline uint8_t mpPatRatchet(uint8_t f){return uint8_t((f&15)|(((f>>4)+1)%4<<4));}
static inline bool mpPatPlayable(const MPPattern &p,unsigned v,unsigned t,unsigned s){return v<4&&t<14&&s<mpTrackLength(p,v,t);}
static inline bool mpPatPlayhead(const MPPattern &p,unsigned v,unsigned t,unsigned s,unsigned heardV,unsigned heardS,bool run){return run&&heardV==v&&heardS<64&&mpPatPlayable(p,v,t,s)&&heardS%mpTrackLength(p,v,t)==s;}
// PAT page-local coordinates (480 x 216). One 24px touch target per step,
// with larger 56x36 targets in EDIT. Every fourth column has a contrasting base.
struct MPPatRect{int x,y,w,h;};
static inline MPPatRect mpPatGridRect(unsigned r,unsigned c){return {60+int(c)*26,14+int(r)*27,24,25};}
static inline MPPatRect mpPatEditRect(unsigned c){return {4+int(c%8)*59,29+int(c/8)*39,56,36};}

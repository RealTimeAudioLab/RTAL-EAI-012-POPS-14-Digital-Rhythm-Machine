// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <math.h>
#include <stddef.h>
#include "MPDesignDSP.h"
// User values, not raw DSP coefficients. No floating-point math in render.
enum MPParam : uint8_t { MP_PITCH, MP_DECAY, MP_DRIVE, MP_TONE, MP_CLICK, MP_BODY, MP_RATE, MP_JITTER, MP_LEVEL, MP_PAN, MP_PARAM_COUNT };
struct MPParamInfo {const char *name; int16_t lo, hi, neutral;};
static constexpr MPParamInfo MP_PARAMS[MP_PARAM_COUNT]={
 {"PITCH",-12,12,0},{"DECAY",50,150,100},{"DRIVE",50,150,100},{"TONE",-12,12,0},
 {"CLICK",0,150,100},{"BODY",0,150,100},{"RATE",50,150,100},{"JITTER",0,150,100},
 {"LEVEL",0,150,100},{"PAN",-100,100,0}};
struct MPDesignValues {int16_t p[MP_PARAM_COUNT]={0,100,100,0,100,100,100,100,100,0};};
static inline bool mpParamAvailable(unsigned v,unsigned p){
 if(v>=MP_VOICES||p>=MP_PARAM_COUNT)return false;
 const auto &s=MP_SPEC[v];
 switch(p){case MP_PITCH:return s.r_gain!=0;case MP_DECAY:return s.life!=0;case MP_DRIVE:return s.kind==MP_DRUM||s.kind==MP_BELL;case MP_TONE:return s.kind==MP_NOISE||s.kind==MP_RATCHET;case MP_CLICK:return s.kind==MP_DRUM&&s.click!=0;case MP_BODY:return s.mix!=0;case MP_RATE:return s.kind==MP_RATCHET;case MP_JITTER:return s.jitter!=0;default:return true;}
}
static inline bool mpDesignValid(unsigned v,const MPDesignValues &d){if(v>=MP_VOICES)return false;for(unsigned p=0;p<MP_PARAM_COUNT;p++){if(d.p[p]<MP_PARAMS[p].lo||d.p[p]>MP_PARAMS[p].hi||(!mpParamAvailable(v,p)&&d.p[p]!=MP_PARAMS[p].neutral))return false;}return true;}
static inline int32_t mpScale(int32_t x,int v){return int32_t(int64_t(x)*v/100);}
// Recover the poles of the original Q28 resonator. Preserve the reference exactly at neutral.
static inline void mpResTune(int32_t &a1,int32_t &a2,int32_t &gain,int pitch,int decay){
 if(!gain||(pitch==0&&decay==100))return;
 constexpr double q=268435456.0, pi=3.14159265358979323846;
 const double r=sqrt(-double(a2)/q);
 double c=double(a1)/(2*r*q);if(c>1)c=1;if(c< -1)c=-1;
 const double theta=acos(c);
 double t=theta*exp2(pitch/12.0);if(t<0.0001)t=0.0001;if(t>pi*0.90)t=pi*0.90;
 double rr=pow(r,100.0/decay);if(rr>0.99995)rr=0.99995;
 a1=int32_t(llround(2*rr*cos(t)*q));a2=int32_t(llround(-rr*rr*q));
 // Maintain approximate resonant amplitude, including lower pitch.
 gain=int32_t(llround(gain*sin(t)/sin(theta)));
}
// Recover g and damping from the original TPT/SVF coefficients; constrain cutoff below Nyquist.
static inline void mpToneTune(mp_spec_t &s,int semitones){if(!semitones)return;
 constexpr double q=1073741824.0, pi=3.14159265358979323846;
 double a=double(s.b_a1)/q,g=double(s.b_a2)/s.b_a1,k=(1/a-1-g*g)/g;
 double t=atan(g)*exp2(semitones/12.0);if(t>pi*0.45)t=pi*0.45;if(t<0.0001)t=0.0001;
 g=tan(t);a=1/(1+g*(g+k));s.b_a1=int32_t(llround(a*q));s.b_a2=int32_t(llround(g*a*q));s.b_a3=int32_t(llround(g*g*a*q));
}
static inline mp_design_voice_t mpFactoryVoice(unsigned v){return {MP_SPEC[v],65536,65536};}
static inline bool mpPrepareVoice(unsigned v,const MPDesignValues &d,mp_design_voice_t &out){
 if(!mpDesignValid(v,d))return false;
 out=mpFactoryVoice(v);auto &s=out.spec;
 mpResTune(s.r_a1,s.r_a2,s.r_gain,d.p[MP_PITCH],d.p[MP_DECAY]);
 mpResTune(s.r2_a1,s.r2_a2,s.r2_gain,d.p[MP_PITCH],d.p[MP_DECAY]);
 if(d.p[MP_DECAY]!=100){s.life=mpScale(s.life,d.p[MP_DECAY]);if(s.env_mul!=1073741824)s.env_mul=int32_t(llround(pow(s.env_mul/1073741824.0,100.0/d.p[MP_DECAY])*1073741824.0));}
 if(d.p[MP_TONE])mpToneTune(s,d.p[MP_TONE]);
 s.drive=mpScale(s.drive,d.p[MP_DRIVE]);s.click=mpScale(s.click,d.p[MP_CLICK]);s.mix=mpScale(s.mix,d.p[MP_BODY]);s.jitter=mpScale(s.jitter,d.p[MP_JITTER]);s.gain=mpScale(s.gain,d.p[MP_LEVEL]);
 if(s.kind==MP_RATCHET)s.period=int32_t(int64_t(s.period)*100/d.p[MP_RATE]);
 const int pan=d.p[MP_PAN];out.left=65536*(100-(pan>0?pan:0))/100;out.right=65536*(100+(pan<0?pan:0))/100;return true;
}
// Mixer changes do not retrigger/cut a voice. Structural sound edits clear only that voice's tail.
static inline bool mpStructuralChange(const MPDesignValues &a,const MPDesignValues &b){for(unsigned p=0;p<MP_LEVEL;p++)if(a.p[p]!=b.p[p])return true;return false;}
struct MPDesignEdit {uint8_t voice=0;MPDesignValues values{};mp_design_voice_t prepared{};};
static inline bool mpMakeDesignEdit(unsigned v,const MPDesignValues &d,MPDesignEdit &e){if(!mpPrepareVoice(v,d,e.prepared))return false;e.voice=v;e.values=d;return true;}

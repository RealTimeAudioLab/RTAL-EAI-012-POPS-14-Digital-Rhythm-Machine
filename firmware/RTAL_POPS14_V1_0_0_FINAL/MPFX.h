// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>
#include <stddef.h>
struct MPFXSettings { uint8_t delay=0,feedback=35,phaser=0,rate=25,reverb=0; uint16_t time=240; };
static inline bool mpFXValid(const MPFXSettings &s){return s.delay<=100&&s.feedback<=85&&s.phaser<=100&&s.rate<=100&&s.reverb<=100&&s.time>=20&&s.time<=500;}
static inline int16_t mpFXClip(int32_t x){return x>32767?32767:x<-32768?-32768:int16_t(x);}
// External stereo delay storage, no allocation or floating-point math in render.
struct MPFX {
 static constexpr unsigned delayFrames=22050;
 MPFXSettings settings{}; int16_t *delayBuffer=nullptr;
 unsigned dp=0,age=0; uint32_t phase=0; int32_t ap[2][4]{},damp[2]{};
 static constexpr unsigned R=1499; int16_t rv[4][R]{}; unsigned rp[4]{},rage=0;
 void reset(){dp=age=phase=rage=0;for(auto &a:ap)for(auto &z:a)z=0;for(auto &z:damp)z=0;for(auto &z:rp)z=0;}
 void set(const MPFXSettings &s){if(!mpFXValid(s))return; if((!settings.delay&&s.delay)||(!settings.reverb&&s.reverb)||(!settings.phaser&&s.phaser))reset();settings=s;}
 // KIT recall does not clear unrelated running effects. Restart only a newly
 // enabled effect (old buffer contents are masked by age, as in reset()).
 void setKit(const MPFXSettings &s){if(!mpFXValid(s))return;
  if(!settings.delay&&s.delay){dp=age=0;for(auto &z:damp)z=0;}
  if(!settings.phaser&&s.phaser){phase=0;for(auto &a:ap)for(auto &z:a)z=0;}
  if(!settings.reverb&&s.reverb){rage=0;for(auto &z:rp)z=0;}
  settings=s;
 }
 void process(int32_t *p,unsigned n){auto s=settings;if(!s.delay&&!s.phaser&&!s.reverb)return;
  const unsigned dt=unsigned(s.time)*441/10; const uint32_t inc=9739u+uint32_t(s.rate)*3896u;
  const unsigned lens[4]={1103,1327,1217,1499};
  for(unsigned i=0;i<n;i++,p+=2){int32_t x[2]={mpFXClip(p[0]),mpFXClip(p[1])};
   if(s.phaser){phase+=inc;for(unsigned c=0;c<2;c++){uint32_t q=(phase+c*0x40000000u)>>16;int32_t tri=q<32768?q:65535-q;int32_t a=4096+tri*3/4;int32_t z=x[c];for(auto &v:ap[c]){int32_t y=v-(a*z)/32768;y=mpFXClip(y);v=z+(a*y)/32768;z=y;}x[c]=(x[c]*(100-s.phaser/2)+z*(s.phaser/2))/100;}}
   if(s.delay&&delayBuffer){unsigned rd=(dp+delayFrames-dt)%delayFrames;for(unsigned c=0;c<2;c++){int32_t wet=age>=dt?delayBuffer[2*rd+c]:0;damp[c]+=(wet-damp[c])/4;delayBuffer[2*dp+c]=mpFXClip(x[c]+damp[c]*s.feedback/100);x[c]=mpFXClip(x[c]+wet*s.delay/100);}if(++dp==delayFrames)dp=0;if(age<delayFrames)++age;}
   if(s.reverb){int32_t wet[2]={};for(unsigned k=0;k<4;k++){int32_t y=rage>=lens[k]?rv[k][rp[k]]:0;unsigned c=k/2;rv[k][rp[k]]=mpFXClip((x[c]*3+x[1-c])/8+y*65/100);if(++rp[k]==lens[k])rp[k]=0;wet[c]+=y;}if(rage<R)++rage;for(unsigned c=0;c<2;c++)x[c]=mpFXClip(x[c]+wet[c]*s.reverb/200);}
   p[0]=x[0];p[1]=x[1];
  }
 }
};

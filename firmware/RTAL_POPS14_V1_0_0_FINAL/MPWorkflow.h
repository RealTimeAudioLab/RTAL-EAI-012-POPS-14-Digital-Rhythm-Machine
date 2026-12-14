// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>
#include "MPAdapter.h"
struct MPWorkflow {
 uint32_t revision[4]{}; bool unsaved[4]{};
 void mark(unsigned k){++revision[k];unsaved[k]=true;}
 void kit(){mark(0);project();}
 void pattern(){mark(1);project();}
 void project(){mark(2);mark(3);}
 void clean(unsigned k){++revision[k];unsaved[k]=false;}
 void cleanAll(){for(unsigned i=0;i<4;i++)clean(i);}
 void saved(unsigned k,uint32_t snapshot){if(revision[k]==snapshot)unsaved[k]=false;}
};
// Same-mode press toggles RUN (or cancels pending external START); a different
// page starts its own engine, preserving the established ORIG/PAT behavior.
static inline MPSettings mpPageTransport(const MPSettings &s,uint8_t mode,bool waiting){MPSettings x=s;x.playing=mode!=s.mode||!(s.playing||waiting);x.mode=mode;return x;}
// Repeat ownership is separate from the single-action token. Only the four
// library browse buttons use it; no save, load, pad or transport auto-repeat.
struct MPBrowseHold {
 uintptr_t owner=0;uint32_t gesture=0;
 void reset(){owner=0;}
 bool begin(uintptr_t id,uint32_t stamp,bool allowed){reset();if(!id||!allowed)return false;owner=id;gesture=stamp;return true;}
 bool again(uintptr_t id,uint32_t stamp,bool held){if(!held||!owner||owner!=id||gesture!=stamp){reset();return false;}return true;}
};

// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <SD.h>
#include "MPPerformance.h"
#include "MPProject.h"
// Independent global map. No project recall changes controller assignments.
struct MPLearnStore {
 static constexpr size_t SIZE=140;
 static constexpr const char *path="/RTAL_POPS14/MIDI_LEARN.rtal",*bak="/RTAL_POPS14/MIDI_LEARN.bak",*tmp="/RTAL_POPS14/MIDI_LEARN.tmp";
 static bool valid(const MPLearn &m){for(unsigned c=0;c<128;c++){unsigned x=m.map[c];if(x&&(!mpLearnCC(c)||x>140||!mpParamAvailable((x-1)/10,(x-1)%10)))return false;}return true;}
 static bool encode(const MPLearn &m,uint8_t *b){if(!valid(m))return false;uint8_t *p=b;mpW32(p,0x4c504d52);mpW32(p,1);mpW32(p,mpCRC(m.map,128));memcpy(p,m.map,128);return true;}
 static bool read(const char *name,MPLearn &m,unsigned *removed=nullptr){uint8_t b[SIZE];File f=SD.open(name,FILE_READ);if(!f)return false;bool ok=f.size()==SIZE&&f.read(b,SIZE)==SIZE;f.close();if(!ok)return false;const uint8_t *p=b;if(mpR32(p)!=0x4c504d52||mpR32(p)!=1||mpR32(p)!=mpCRC(b+12,128))return false;MPLearn a;memcpy(a.map,p,128);unsigned dropped=0;for(unsigned c=0;c<128;c++){unsigned x=a.map[c];if(!x)continue;if(x>140||c<46||c>=120||!mpParamAvailable((x-1)/10,(x-1)%10))return false;if(!mpLearnCC(c)){if(!removed)return false;a.map[c]=0;++dropped;}}if(!valid(a))return false;m=a;if(removed)*removed=dropped;return true;}
 static bool load(MPLearn &m,unsigned *removed=nullptr){unsigned dropped=0;bool ok=read(path,m,&dropped)||read(bak,m,&dropped);if(removed)*removed=ok?dropped:0;return ok;}
 static bool save(const MPLearn &m){uint8_t b[SIZE];if(!encode(m,b))return false;if(SD.exists(tmp)&&!SD.remove(tmp))return false;File f=SD.open(tmp,FILE_WRITE);if(!f)return false;bool ok=f.write(b,SIZE)==SIZE;f.flush();f.close();MPLearn r;if(!ok||!read(tmp,r)||memcmp(m.map,r.map,128)){SD.remove(tmp);return false;}unsigned discarded=0;if(SD.exists(path)){if(read(path,r,&discarded)){if(SD.exists(bak)&&!SD.remove(bak)){SD.remove(tmp);return false;}if(!SD.rename(path,bak)){SD.remove(tmp);return false;}}else{if(!read(bak,r,&discarded)||!SD.remove(path)){SD.remove(tmp);return false;}}}if(!SD.rename(tmp,path)){SD.remove(tmp);return false;}return true;}
};

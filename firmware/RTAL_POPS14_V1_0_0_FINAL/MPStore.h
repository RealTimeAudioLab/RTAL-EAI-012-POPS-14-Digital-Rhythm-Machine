// SPDX-License-Identifier: GPL-3.0-only
// Adapted transaction strategy from RTAL DRUMTRONIQUE DT_KitStore.cpp:
// verified temporary file, validated backup, recovery without overwriting good backup.
#pragma once
#include <SD.h>
#include <stdio.h>
#include "MPProject.h"
class MPStore {
 uint8_t bytes[MP_RECORD]{}, expected[MP_RECORD]{}; MPProject check{};
 static constexpr const char *root="/RTAL_POPS14";
 static const char *folder(MPRecordKind k){const char *n[]={"KITS","PATTERNS","PERFORMANCES","SONGS"};return n[k];}
 static void path(MPRecordKind k,unsigned slot,const char *ext,char *out){snprintf(out,80,"%s/%s/%c%03u.%s",root,folder(k),"PBFS"[k],slot,ext);}
 bool read(const char *p,MPRecordKind k,MPProject &v){File f=SD.open(p,FILE_READ);if(!f)return false;size_t len=f.size();bool ok=len==MP_RECORD||len==MP_RECORD_V1||len==MP_RECORD_V2;for(size_t i=0;ok&&i<len;){size_t n=len-i;if(n>512)n=512;ok=f.read(bytes+i,n)==n;i+=n;}f.close();return ok&&mpDecode(bytes,len,k,v);}
 bool write(const char *p,MPRecordKind k,const MPProject &v){if(!mpEncode(v,k,bytes,MP_RECORD))return false;if(SD.exists(p)&&!SD.remove(p))return false;File f=SD.open(p,FILE_WRITE);if(!f)return false;bool ok=true;for(size_t i=0;ok&&i<MP_RECORD;){size_t n=MP_RECORD-i;if(n>512)n=512;ok=f.write(bytes+i,n)==n;i+=n;}f.flush();f.close();return ok;}
public:
 bool ready=false;
 bool begin(bool mounted){ready=false;if(!mounted)return false;if(!SD.exists(root)&&!SD.mkdir(root))return false;for(unsigned k=0;k<4;k++){char dir[64];snprintf(dir,sizeof(dir),"%s/%s",root,folder(MPRecordKind(k)));if(!SD.exists(dir)&&!SD.mkdir(dir))return false;}return ready=true;}
 enum Result { OK, FACTORY, BACKUP, EMPTY, INVALID, NO_SD, READ_ONLY, IO_ERROR };
 static const char *message(Result r){const char *s[]={"OK","FACTORY","BACKUP RECOVERY","EMPTY","INVALID / CORRUPT","NO SD","FACTORY READ ONLY","I/O ERROR"};return s[r];}
 Result load(MPRecordKind k,unsigned slot,MPProject &v){if(k>MP_SONG||slot>127)return INVALID;if(k==MP_KIT&&slot<MP_FACTORY_COUNT)return mpFactoryKit(slot,v)?FACTORY:INVALID;if(!ready)return NO_SD;char p[80],b[80];path(k,slot,"rtal",p);path(k,slot,"bak",b);bool a=SD.exists(p),z=SD.exists(b);if(a&&read(p,k,v))return OK;if(z&&read(b,k,v))return BACKUP;return a||z?INVALID:EMPTY;}
 Result save(MPRecordKind k,unsigned slot,const MPProject &v){if(k>MP_SONG||slot>127||!mpProjectValid(v))return INVALID;if(k==MP_KIT&&slot<MP_FACTORY_COUNT)return READ_ONLY;if(!ready)return NO_SD;char p[80],b[80],t[80];path(k,slot,"rtal",p);path(k,slot,"bak",b);path(k,slot,"tmp",t);
  if(!write(t,k,v)||!read(t,k,check)){SD.remove(t);return IO_ERROR;}
  // Re-encode input into a separate buffer for an exact byte comparison (read() retains tmp bytes).
  if(!mpEncode(v,k,expected,sizeof(expected))||memcmp(expected,bytes,MP_RECORD)){SD.remove(t);return IO_ERROR;}
  if(SD.exists(p)){if(read(p,k,check)){if(SD.exists(b)&&!SD.remove(b)){SD.remove(t);return IO_ERROR;}if(!SD.rename(p,b)){SD.remove(t);return IO_ERROR;}}else{if(!SD.exists(b)||!read(b,k,check)||!SD.remove(p)){SD.remove(t);return IO_ERROR;}}}
  if(!SD.rename(t,p)){SD.remove(t);return IO_ERROR;}return OK;
 }
};

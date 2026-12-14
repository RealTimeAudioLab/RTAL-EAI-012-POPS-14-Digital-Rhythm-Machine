// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "MPStore.h"
// Control-owned, PSRAM-resident lazy cache. Worker validates records using the
// original codec, never edits the cache. UNKNOWN is distinct from EMPTY.
struct MPNameEntry { char name[24]{}; uint8_t status=255; };
struct MPLibraryNames {
 MPNameEntry entries[4][128]{};
 static bool valid(MPStore::Result r){return r==MPStore::OK||r==MPStore::FACTORY||r==MPStore::BACKUP;}
 void put(MPRecordKind k,unsigned slot,MPStore::Result r,const MPProject &p){auto &e=entries[k][slot];e=MPNameEntry{};e.status=uint8_t(r);if(valid(r))memcpy(e.name,p.name,24);}
 void invalidate(){for(auto &row:entries)for(auto &e:row)e=MPNameEntry{};}
 const char *display(MPRecordKind k,unsigned slot)const{auto &e=entries[k][slot];return e.status==255?"READING...":valid(MPStore::Result(e.status))?e.name:MPStore::message(MPStore::Result(e.status));}
};

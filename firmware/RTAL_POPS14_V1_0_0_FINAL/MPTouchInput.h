// SPDX-License-Identifier: GPL-3.0-only
// RealTimeAudioLab MINI POPS: GT911 frame protocol and single-pointer policy.
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace MPTouch {
enum class Kind : uint8_t { NoData, Down, Up, Fault, Multiple };
struct Frame { Kind kind; uint16_t x=0,y=0; };
// Bus must implement bool read(uint16_t reg,uint8_t*,size_t) and bool ack().
// 0x814E bit 7 is the ready bit; only a ready report with count 0 is UP.
// Acknowledge only a ready report, after reading the payload. No dynamic memory.
template<class Bus> Frame readFrame(Bus &bus,uint16_t width,uint16_t height) {
    uint8_t status=0;
    if(!bus.read(0x814e,&status,1)) return {Kind::Fault};
    if(!(status&0x80)) return {Kind::NoData};
    const uint8_t count=status&15;
    Frame f{Kind::Fault};
    if(count<=5) {
        if(status&0x40) f.kind=Kind::Multiple; // palm / large contact
        else if(count==0) f.kind=Kind::Up;
        else if(count>1) f.kind=Kind::Multiple; // single-pointer UI
        else {
            uint8_t p[8];
            // No ACK on a short payload: let the next poll retry the frame.
            if(!bus.read(0x814f,p,sizeof(p))) return {Kind::Fault};
            const uint16_t x=uint16_t(p[1])|(uint16_t(p[2])<<8);
            const uint16_t y=uint16_t(p[3])|(uint16_t(p[4])<<8);
            // Original ROTATION_INVERTED maps coordinates unchanged.
            // Accept an inclusive panel boundary, not corrupt remote coordinates.
            if(width&&height&&x<=width&&y<=height)
                f={Kind::Down,uint16_t(x==width?width-1:x),uint16_t(y==height?height-1:y)};
        }
    }
    if(!bus.ack()) return {Kind::Fault};
    return f;
}
struct Stats {
    uint32_t polls=0,empty=0,rawDown=0,rawUp=0,faults=0,multiple=0;
    uint32_t presses=0,releases=0,merged=0,cancels=0,actions=0,blocked=0;
};
class Filter {
public:
    static constexpr uint32_t releaseMs=25;
    Stats stats{};
    bool pressed=false, rawPressed=false, pending=false, quarantine=false;
    uint16_t x=0,y=0;
    uint32_t lastChange=0;
    // Returns true if an active gesture was canceled; its action token is
    // invalidated before the normal LVGL release cleanup.
    bool suppress(uint32_t now,uint32_t settle=90) {
        const bool cancel=pressed;
        if(cancel){++stats.cancels;lastChange=now;}
        pressed=false;pending=false;armed=false;quarantine=true;
        quiet=false;settleMs=settle;
        return cancel;
    }
    bool update(Frame f,uint32_t now) {
        ++stats.polls;
        switch(f.kind){
        case Kind::NoData: ++stats.empty;break;
        case Kind::Down: ++stats.rawDown;rawPressed=true;break;
        case Kind::Up: ++stats.rawUp;rawPressed=false;break;
        case Kind::Multiple: ++stats.multiple;rawPressed=true;return suppress(now);
        case Kind::Fault:
            ++stats.faults;
            // A broken read is not a release. Cancel active/ambiguous gestures,
            // never turn them into a click. While idle just retry next poll.
            if(pressed||quarantine){rawPressed=true;return suppress(now);}
            armed=false;return false;
        }
        if(quarantine){
            // A known down (including a fault while held) requires a fresh UP.
            // If already idle, successful empty polls may settle a bench pause.
            if(rawPressed){quiet=false;return false;}
            if(!quiet){quiet=true;quietSince=now;}
            else if(uint32_t(now-quietSince)>=settleMs){quarantine=false;quiet=false;}
            return false;
        }
        if(f.kind==Kind::Down){
            if(pending){++stats.merged;pending=false;}
            x=f.x;y=f.y;
            if(!pressed){pressed=true;armed=true;++stats.presses;lastChange=now;}
        }else if(pressed){
            if(f.kind==Kind::Up&&!pending){pending=true;releaseSince=now;}
            // A successful no-data poll can finish a previously observed UP;
            // without a fresh UP, no-data can NEVER cause release.
            if(pending&&uint32_t(now-releaseSince)>=releaseMs){
                pressed=false;pending=false;++stats.releases;lastChange=now;
            }
        }
        return false;
    }
    // LVGL CLICKED arrives after REL, LONG_PRESSED while held. One token per
    // accepted press, shared by every discrete action; sliders are not gated.
    bool acceptAction(){
        if(!armed||quarantine){++stats.blocked;return false;}
        armed=false;++stats.actions;return true;
    }
    void resetStats(){stats=Stats{};} // never reset live gesture state
private:
    bool armed=false,quiet=false;
    uint32_t releaseSince=0,quietSince=0,settleMs=90;
};
} // namespace MPTouch

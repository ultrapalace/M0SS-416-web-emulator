#pragma once
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using u8=uint8_t;
using u16=uint16_t;
using u32=uint32_t;
using u64=uint64_t;
using s8=int8_t;
using s16=int16_t;
using s32=int32_t;
using boolean=bool;
#define TRUE true
#define FALSE false
#define HZ 100
#define PACKED __attribute__((packed))
#define LOGMODULE(...)
#define LOGNOTE(...)
#define LOGDBG(...)
#define LOGWARN(...)
#define LOGERR(...)
extern u64 web_clock;
struct CTimer {
    static CTimer *Get(){static CTimer timer;return &timer;}
    static u64 GetClockTicks64(){return web_clock;}
    static u32 GetClockTicks(){return web_clock;}
    unsigned GetTicks() const{return web_clock/10000;}
    void MsDelay(unsigned){}
    void usDelay(unsigned){}
    void RegisterPeriodicHandler(void (*)()){}
};
enum {LogDebug,LogNotice,LogWarning,LogError};
struct CLogger {
    static CLogger *Get(){static CLogger logger;return &logger;}
    void Write(const char *,int,const char *,...){}
};
enum {GPIOModeOutput,GPIOModeInput,GPIOModeInputPullUp};
struct CGPIOPin {
    CGPIOPin(unsigned,int){}
    void Write(unsigned){}
    unsigned Read() const{return 1;}
};
struct CInterruptSystem {};
struct CI2SSoundBaseDevice {};
struct CKY040 {};
inline void DataMemBarrier(){}
inline void EnterCritical(unsigned=0){}
inline void LeaveCritical(){}

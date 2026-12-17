#pragma once
#include <platform.h>
#include "mididevice.h"
#include "dexed.h"
#include "effect_platervbstereo.h"
#include "sysexfileloader.h"
#include "uservoicestore.h"

#define DEXED_OP_ENABLE (DEXED_OP_OSC_DETUNE + 1)

class CMiniDexed {
public:
    enum TParameter {
        ParameterCompressorEnable,ParameterReverbEnable,ParameterReverbSize,ParameterReverbHighDamp,
        ParameterReverbLowDamp,ParameterReverbLowPass,ParameterReverbDiffusion,ParameterReverbLevel,ParameterUnknown
    };
    enum TTGParameter {
        TGParameterVoiceBank,TGParameterVoiceBankMSB,TGParameterVoiceBankLSB,TGParameterProgram,
        TGParameterVolume,TGParameterPan,TGParameterMasterTune,TGParameterCutoff,TGParameterResonance,
        TGParameterMIDIChannel,TGParameterReverbSend,TGParameterPortamentoTime,TGParameterUnknown
    };

    struct BrowserDexed : Dexed { using Dexed::Dexed; using Dexed::getSamples; };
    BrowserDexed engine{16,48000};
    AudioEffectPlateReverb reverb{48000};
    CSysExFileLoader banks{"/sysex"};
    CUserVoiceStore users;
    int lastSlot=-1;

    void Init();
    void SetParameter(TParameter p,int value);
    int GetParameter(TParameter p){return global[p];}
    void SetTGParameter(TTGParameter p,int value,unsigned);
    int GetTGParameter(TTGParameter p,unsigned){return tg[p];}
    void SetVoiceParameter(uint8_t index,uint8_t value,unsigned op,unsigned);
    uint8_t GetVoiceParameter(uint8_t index,unsigned op,unsigned);
    bool SaveUserSlot(unsigned n,unsigned);
    bool LoadUserSlot(unsigned n,unsigned);
    bool IsUserSlotPopulated(unsigned n) const{return users.IsSlotPopulated(n);}
    CSysExFileLoader *GetSysExFileLoader(){return &banks;}
    void keydown(int note,unsigned velocity,unsigned){engine.keydown(note,velocity);}
    void keyup(int note,unsigned){engine.keyup(note);}
    void SetMIDIChannel(unsigned c,unsigned){tg[TGParameterMIDIChannel]=c;}
    void SetExpression(unsigned value,unsigned){expression=value;SetTGParameter(TGParameterVolume,tg[TGParameterVolume],0);}
    void ControllersRefresh(unsigned){engine.ControllersRefresh();}
    void setModWheel(unsigned value,unsigned){engine.setModWheel(value);}
    void setBreathController(unsigned value,unsigned){engine.setBreathController(value);}
    void setFootController(unsigned value,unsigned){engine.setFootController(value);}
    void setSustain(bool value,unsigned){engine.setSustain(value);}
    void setPortamentoMode(bool value,unsigned){engine.setPortamentoMode(value);}
    void setSostenuto(bool value,unsigned){engine.setSostenuto(value);}
    void setHoldMode(bool value,unsigned){engine.setHold(value);}
    void setMonoMode(bool value,unsigned){engine.setMonoMode(value);}
    void panic(unsigned,unsigned){engine.panic();}
    void notesOff(unsigned,unsigned){for(int note=0;note<128;note++)engine.keyup(note);}
    unsigned GetPerformanceSelectChannel(){return CMIDIDevice::Disabled;}
    void BankSelectMSBPerformance(unsigned){}
    void BankSelectLSBPerformance(unsigned){}
    bool DumpCurrentVoiceSysEx(unsigned);
    int GetMicrotuningScaleID(){return 0;}
    int GetNextMicrotuningScaleID(bool){return 0;}
    bool SetMicrotuningScale(unsigned n){return n==0;}
    const char *name();
    bool loadBuiltin(int index);
    unsigned route(unsigned cmd,unsigned a,unsigned b);
private:
    int global[ParameterUnknown]{};
    int tg[TGParameterUnknown]{};
    unsigned expression=127;
    unsigned opMask=63;
    char patchName[11]{};
    void loadVoice(uint8_t *voice);
};

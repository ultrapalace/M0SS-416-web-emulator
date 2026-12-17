#include "minidexed.h"
#include "buttons.h"
#include "rgb_led.h"
#include "ccmap.h"
#include "m0ssconfig.h"
#include <sys/stat.h>
#include <emscripten/emscripten.h>

extern u8 button_state[NUM_BUTTONS];
extern unsigned button_time[NUM_BUTTONS];
void process_buttons();
void buttons_init(CMiniDexed*);
void buttons_sysex_loaded();
void buttons_restore_persisted_patch();
void handle_encoder(bool);
static float audio[256];
static CMiniDexed synth;

static void install(const char *path,const uint8_t *data,size_t size){
    FILE *existing=fopen(path,"rb");
    if(existing){fclose(existing);return;}
    FILE *file=fopen(path,"wb");
    if(file){fwrite(data,1,size,file);fclose(file);}
}
#include "assets.h"

void CMiniDexed::Init(){
    engine.setEngineType(1);
    engine.activate();
    engine.setPBController(2,0);
    engine.setMWController(99,1,0);
    engine.setFCController(99,1,0);
    engine.setBCController(99,1,0);
    engine.setATController(99,1,0);
    SetTGParameter(TGParameterVolume,100,0);
    tg[TGParameterPan]=64;
    tg[TGParameterReverbSend]=99;
    tg[TGParameterMIDIChannel]=CMIDIDevice::OmniMode;
    SetParameter(ParameterReverbEnable,1);
    SetParameter(ParameterReverbSize,70);
    SetParameter(ParameterReverbHighDamp,50);
    SetParameter(ParameterReverbLowDamp,50);
    SetParameter(ParameterReverbLowPass,30);
    SetParameter(ParameterReverbDiffusion,65);
    SetParameter(ParameterReverbLevel,11);
    banks.Load();
    users.Initialize();
    loadBuiltin(0);
}
void CMiniDexed::SetParameter(TParameter p,int value){
    if(p==ParameterUnknown)return;
    global[p]=value;
    float v=value/99.0f;
    switch(p){
        case ParameterCompressorEnable:engine.setCompressor(value!=0);break;
        case ParameterReverbEnable:reverb.set_bypass(!value);break;
        case ParameterReverbSize:reverb.size(v);break;
        case ParameterReverbHighDamp:reverb.hidamp(v);break;
        case ParameterReverbLowDamp:reverb.lodamp(v);break;
        case ParameterReverbLowPass:reverb.lowpass(v);break;
        case ParameterReverbDiffusion:reverb.diffusion(v);break;
        case ParameterReverbLevel:reverb.level(v);break;
        default:break;
    }
}
void CMiniDexed::SetTGParameter(TTGParameter p,int value,unsigned){
    if(p==TGParameterUnknown)return;
    tg[p]=value;
    switch(p){
        case TGParameterVolume:engine.setGain(value*expression/(127.0f*127.0f));break;
        case TGParameterProgram:loadBuiltin(tg[TGParameterVoiceBank]*32+std::clamp(value,0,31));break;
        case TGParameterVoiceBankMSB:tg[TGParameterVoiceBank]=(value<<7)|tg[TGParameterVoiceBankLSB];break;
        case TGParameterVoiceBankLSB:tg[TGParameterVoiceBank]=(tg[TGParameterVoiceBankMSB]<<7)|value;break;
        case TGParameterMasterTune:engine.setMasterTune(value);break;
        case TGParameterCutoff:engine.setFilterCutoff(value/99.0f);break;
        case TGParameterResonance:engine.setFilterResonance(value/99.0f);break;
        case TGParameterPortamentoTime:engine.setPortamentoTime(value);break;
        default:break;
    }
}
void CMiniDexed::SetVoiceParameter(uint8_t index,uint8_t value,unsigned op,unsigned){
    if(op<6&&index==DEXED_OP_ENABLE){
        unsigned bit=1u<<(5-op);
        opMask=value?opMask|bit:opMask&~bit;
        engine.setOPAll(opMask);
        return;
    }
    engine.setVoiceDataElement(index+21*(op<6?5-op:6),value);
}
uint8_t CMiniDexed::GetVoiceParameter(uint8_t index,unsigned op,unsigned){
    if(op<6&&index==DEXED_OP_ENABLE)return (opMask>>(5-op))&1;
    return engine.getVoiceDataElement(index+21*(op<6?5-op:6));
}
void CMiniDexed::loadVoice(uint8_t *voice){
    engine.loadVoiceParameters(voice);
    opMask=63;
    engine.setOPAll(opMask);
    memcpy(patchName,voice+145,10);
    for(int i=9;i>=0&&patchName[i]==' ';i--)patchName[i]=0;
}
bool CMiniDexed::loadBuiltin(int index){
    if(index<0||index>=192||!banks.IsValidBank(index/32))return false;
    tg[TGParameterVoiceBank]=index/32;
    tg[TGParameterProgram]=index%32;
    uint8_t voice[156];
    banks.GetVoice(index/32,index%32,voice);
    loadVoice(voice);
    lastSlot=-1;
    return true;
}
bool CMiniDexed::SaveUserSlot(unsigned n,unsigned){
    uint8_t voice[156];engine.getVoiceData(voice);
    if(!users.SaveSlot(n,voice))return false;
    lastSlot=n;
    return true;
}
bool CMiniDexed::LoadUserSlot(unsigned n,unsigned){
    uint8_t voice[156];
    if(!users.LoadSlot(n,voice))return false;
    loadVoice(voice);
    lastSlot=n;
    load_user_slot_loaded=n;
    return true;
}
const char *CMiniDexed::name(){return patchName;}
bool CMiniDexed::DumpCurrentVoiceSysEx(unsigned){return false;}

extern "C" {
EMSCRIPTEN_KEEPALIVE int web_rate(){return 48000;}
EMSCRIPTEN_KEEPALIVE void web_init(){
    memset(button_state,1,NUM_BUTTONS);
    mkdir("/sd",0777);mkdir("/sysex",0777);
    mkdir("/sysex/voice",0777);
    install_assets();
    m0ss_config_init();
    synth.Init();
    synth.SetParameter(CMiniDexed::ParameterReverbLevel,m0ss_config_get_number("ReverbMix",11));
    synth.SetParameter(CMiniDexed::ParameterReverbSize,m0ss_config_get_number("ReverbTime",69));
    int channel=m0ss_config_get_number("MIDIChan",0);
    synth.SetMIDIChannel(channel>0?channel-1:CMIDIDevice::OmniMode,0);
    buttons_init(&synth);
    ccmap_init(&synth);
    led_init(&synth);
    led_stop_splash();
    buttons_sysex_loaded();
    buttons_restore_persisted_patch();
}
EMSCRIPTEN_KEEPALIVE float *web_audio(){
    float mono[128]{},left[128],right[128],sendL[128],sendR[128];
    synth.engine.getSamples(mono,128);
    int pan=synth.GetTGParameter(CMiniDexed::TGParameterPan,0);
    float balance=pan/127.0f;
    float l=std::sqrt(1-balance),r=std::sqrt(balance);
    float gain=synth.GetTGParameter(CMiniDexed::TGParameterReverbSend,0)/99.0f;
    for(int i=0;i<128;i++){sendL[i]=mono[i]*l*gain;sendR[i]=mono[i]*r*gain;}
    synth.reverb.doReverb(sendL,sendR,left,right,128);
    float wet=synth.reverb.get_level();
    for(int i=0;i<128;i++){
        audio[2*i]=std::clamp(mono[i]*l+left[i]*wet,-1.0f,1.0f);
        audio[2*i+1]=std::clamp(mono[i]*r+right[i]*wet,-1.0f,1.0f);
    }
    web_clock+=2667;
    process_pending_microtuning();
    ccmap_process_pending_save();
    m0ss_config_process_pending_save();
    return audio;
}
EMSCRIPTEN_KEEPALIVE void web_button(int n,int down){
    if(n<0||n>=NUM_BUTTONS)return;
    button_time[n]=CTimer::GetClockTicks()-BUTTON_DEBOUNCE_TIME-1;
    button_state[n]=!down;
    process_buttons();
}
EMSCRIPTEN_KEEPALIVE void web_turn(int up){handle_encoder(up!=0);}
EMSCRIPTEN_KEEPALIVE int web_channel(){
    auto c=synth.GetTGParameter(CMiniDexed::TGParameterMIDIChannel,0);
    return c<16?c+1:0;
}
EMSCRIPTEN_KEEPALIVE void web_midi(int a,int b,int c){
    auto cmd=a>>4;
    int channel=a&15;
    if(cmd==11&&ccmap_capture_learn_cc(b))return;
    auto ch=synth.GetTGParameter(CMiniDexed::TGParameterMIDIChannel,0);
    if(ch!=16&&ch!=channel)return;
    switch(cmd){
        case 8:synth.keyup(b,0);break;
        case 9:if(c)synth.keydown(b,c,0);else synth.keyup(b,0);break;
        case 11:{
            if(b==120||b==123){synth.engine.panic();break;}
            static u8 channelMap=0,previous=0;
            ccmap_apply_cc(b,c,0,channel,&channelMap,&previous);
            break;
        }
        case 12:synth.loadBuiltin(synth.GetTGParameter(CMiniDexed::TGParameterVoiceBank,0)*32+b);break;
        case 13:synth.engine.setAftertouch(b);synth.engine.ControllersRefresh();break;
        case 14:synth.engine.setPitchbend((u8)b,(u8)c);break;
    }
}
EMSCRIPTEN_KEEPALIVE void web_play(int down,int pitch,int velocity){if(down)synth.keydown(pitch,velocity,0);else synth.keyup(pitch,0);}
EMSCRIPTEN_KEEPALIVE void web_panic(){synth.engine.panic();}
EMSCRIPTEN_KEEPALIVE void web_refresh_leds(){render_leds();}
EMSCRIPTEN_KEEPALIVE int web_selected(){return param_active==PARAM_NONE?-100:param_active;}
EMSCRIPTEN_KEEPALIVE float web_value(int n){
    switch(n){
        case PARAM_VOLUME:return synth.GetTGParameter(CMiniDexed::TGParameterVolume,0);
        case PARAM_REVERB_LEVEL:return synth.GetParameter(CMiniDexed::ParameterReverbLevel);
        case PARAM_REVERB_SIZE:return synth.GetParameter(CMiniDexed::ParameterReverbSize);
        case PARAM_MIDI_CHANNEL:return web_channel();
        case PARAM_MICROTUNING:return synth.GetMicrotuningScaleID();
        default:return n>=0&&n<=OP_ENABLE?synth.GetVoiceParameter(params[n].idx,params[n].is_global?OP_CODE_GLOBAL:op_active,0):0;
    }
}
EMSCRIPTEN_KEEPALIVE float web_min(int){return 0;}
EMSCRIPTEN_KEEPALIVE float web_max(int n){
    if(n==PARAM_VOLUME)return 127;
    if(n==PARAM_MIDI_CHANNEL)return 16;
    return n>=0&&n<=OP_ENABLE?params[n].max:99;
}
EMSCRIPTEN_KEEPALIVE int web_mode(){return ccmap_is_learning()?3:ui_mode;}
EMSCRIPTEN_KEEPALIVE int web_operator(){return op_active;}
EMSCRIPTEN_KEEPALIVE int web_slot(){return synth.lastSlot;}
EMSCRIPTEN_KEEPALIVE const char *web_patch_name(){return synth.name();}
EMSCRIPTEN_KEEPALIVE int web_load(int n){return n>=0&&n<100&&synth.LoadUserSlot(n,0);}
EMSCRIPTEN_KEEPALIVE int web_save(int n){return n>=0&&n<100&&synth.SaveUserSlot(n,0);}
EMSCRIPTEN_KEEPALIVE int web_builtin(int n){return synth.loadBuiltin(n);}
EMSCRIPTEN_KEEPALIVE int web_builtin_index(){
    return synth.lastSlot>=0?-1:synth.GetTGParameter(CMiniDexed::TGParameterVoiceBank,0)*32+
        synth.GetTGParameter(CMiniDexed::TGParameterProgram,0);
}
}

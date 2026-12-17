#include <circle/logger.h>
#include <circle/util.h>
#include "strings.h"
#include <circle/timer.h>
#include <circle/gpiopin.h>

#include "buttons.h"
#include "ccmap.h"
#include "m0ssconfig.h"
#include "minidexed.h"
#include "rgb_led.h"

static const char FromButtons[] = "buttons";

CGPIOPin mux_a0(2, GPIOModeOutput);
CGPIOPin mux_a1(3, GPIOModeOutput);
CGPIOPin mux_a2(4, GPIOModeOutput);
CGPIOPin mux_1(5, GPIOModeInput);
CGPIOPin mux_2(6, GPIOModeInput);
CGPIOPin mux_3(12, GPIOModeInput);
CGPIOPin button1(17, GPIOModeInputPullUp);
CGPIOPin button2(20, GPIOModeInputPullUp);
CGPIOPin button3(25, GPIOModeInputPullUp);
CGPIOPin button4(26, GPIOModeInputPullUp);
CGPIOPin button5(27, GPIOModeInputPullUp);
CGPIOPin button6(24, GPIOModeInputPullUp);

static CMiniDexed *minidexed = nullptr;

u8 button_pushes[NUM_BUTTONS]               = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
u8 button_state[NUM_BUTTONS]                = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
unsigned int button_time[NUM_BUTTONS]       = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

const u8 mux_code[8][3] = {
    {0,0,0},
    {0,0,1},
    {0,1,0},
    {0,1,1},
    {1,0,0},
    {1,0,1},
    {1,1,0},
    {1,1,1}
};

bool alt_held(){
    return button_state[BUTTON_NUM_ALT] == 0;
}

int param_active = PARAM_NONE;
int op_active = 0;
int ui_mode = UI_MODE_PLAY;
int load_source_mode = LOAD_SOURCE_USERSLOT;
int load_preset_bank_display = 1;
int load_user_slot_selected = 0;
int load_user_slot_loaded = -1;

static int s_PresetBanks[6] = {0, 1, 2, 3, 4, 5};
static int s_PresetBankCount = 0;
static int s_PresetBankPos = 0;
static volatile int s_MicrotuningEncoderDelta = 0;
static bool s_EncoderMiddleCDown = false;
static bool s_VoiceDumpChordFired = false;

static const int EncoderPreviewNote = 60; // Middle C
static const uint8_t EncoderPreviewVelocity = 100;
static const unsigned EncoderPreviewTG = 0;

static unsigned midi_channel_to_display(unsigned nChannel)
{
    return nChannel == CMIDIDevice::OmniMode ? 0 : (nChannel < CMIDIDevice::Channels ? nChannel + 1 : 0);
}

static uint8_t display_to_midi_channel(int nValue)
{
    if (nValue <= 0) {
        return CMIDIDevice::OmniMode;
    }
    if (nValue > 16) {
        nValue = 16;
    }
    return (uint8_t) (nValue - 1);
}

static void persist_current_patch(void)
{
    if (ui_mode == UI_MODE_LOAD && load_source_mode == LOAD_SOURCE_PRESET) {
        m0ss_config_set_number("CurBank", load_preset_bank_display);
        m0ss_config_set_number("CurPatch", minidexed->GetTGParameter(CMiniDexed::TGParameterProgram, 0));
    } else if (ui_mode == UI_MODE_LOAD && load_source_mode == LOAD_SOURCE_USERSLOT) {
        m0ss_config_set_number("CurBank", 0);
        m0ss_config_set_number("CurPatch", load_user_slot_selected);
    }
}

static void encoder_preview_note_on(void)
{
    if (minidexed != nullptr && !s_EncoderMiddleCDown) {
        minidexed->keydown(EncoderPreviewNote, EncoderPreviewVelocity, EncoderPreviewTG);
        s_EncoderMiddleCDown = true;
    }
}

static void encoder_preview_note_off(void)
{
    if (minidexed != nullptr && s_EncoderMiddleCDown) {
        minidexed->keyup(EncoderPreviewNote, EncoderPreviewTG);
        s_EncoderMiddleCDown = false;
    }
}

static void refresh_preset_bank_cache(void)
{
    s_PresetBankCount = 0;
    s_PresetBankPos = 0;
    load_preset_bank_display = 1;

    CSysExFileLoader *loader = minidexed->GetSysExFileLoader();
    if (loader == nullptr) {
        return;
    }

    const unsigned highest = loader->GetNumHighestBank();
    for (unsigned b = 0; b <= highest && s_PresetBankCount < 6; b++) {
        if (loader->IsValidBank(b)) {
            s_PresetBanks[s_PresetBankCount++] = (int) b;
        }
    }

    if (s_PresetBankCount > 0) {
        int current_bank = minidexed->GetTGParameter(CMiniDexed::TGParameterVoiceBank, 0);
        for (int i = 0; i < s_PresetBankCount; i++) {
            if (s_PresetBanks[i] == current_bank) {
                s_PresetBankPos = i;
                break;
            }
        }
        load_preset_bank_display = s_PresetBankPos + 1;
    }

}

static bool has_populated_user_slots(void)
{
    for (unsigned s = 0; s < 100; s++) {
        if (minidexed->IsUserSlotPopulated(s)) {
            return true;
        }
    }
    return false;
}

static int find_next_populated_user_slot(int from, bool up)
{
    if (up) {
        for (int s = from + 1; s < 100; s++) {
            if (minidexed->IsUserSlotPopulated((unsigned) s)) {
                return s;
            }
        }
    } else {
        for (int s = from - 1; s >= 0; s--) {
            if (minidexed->IsUserSlotPopulated((unsigned) s)) {
                return s;
            }
        }
    }
    return -1;
}

static void align_preset_mode_selection(void)
{
    if (s_PresetBankCount <= 0) {
        return;
    }

    int program = minidexed->GetTGParameter(CMiniDexed::TGParameterProgram, 0);
    if (program < 0) program = 0;
    if (program >= (int) CSysExFileLoader::VoicesPerBank) {
        program = CSysExFileLoader::VoicesPerBank - 1;
    }

    minidexed->SetTGParameter(CMiniDexed::TGParameterVoiceBank, s_PresetBanks[s_PresetBankPos], 0);
    minidexed->SetTGParameter(CMiniDexed::TGParameterProgram, program, 0);
    load_preset_bank_display = s_PresetBankPos + 1;
}

static void enter_load_mode(void)
{
    ui_mode = UI_MODE_LOAD;

    if (load_source_mode == LOAD_SOURCE_USERSLOT && !has_populated_user_slots()) {
        load_source_mode = LOAD_SOURCE_PRESET;
    }

    if (load_source_mode == LOAD_SOURCE_PRESET) {
        if (s_PresetBankCount > 0) {
            int current_bank = minidexed->GetTGParameter(CMiniDexed::TGParameterVoiceBank, 0);
            for (int i = 0; i < s_PresetBankCount; i++) {
                if (s_PresetBanks[i] == current_bank) {
                    s_PresetBankPos = i;
                    break;
                }
            }
            load_preset_bank_display = s_PresetBankPos + 1;
        }
    } else if (!minidexed->IsUserSlotPopulated((unsigned) load_user_slot_selected)) {
        int first = find_next_populated_user_slot(load_user_slot_selected, true);
        if (first >= 0) {
            load_user_slot_selected = first;
        }
    }
}

static bool load_selected_patch(void)
{
    if (load_source_mode == LOAD_SOURCE_PRESET) {
        if (s_PresetBankCount <= 0) {
            return false;
        }

        align_preset_mode_selection();
        persist_current_patch();
        return true;
    }

    if (load_user_slot_selected >= 0 && load_user_slot_selected <= 99
        && minidexed->IsUserSlotPopulated((unsigned) load_user_slot_selected)
        && minidexed->LoadUserSlot((unsigned) load_user_slot_selected, 0)) {
        load_user_slot_loaded = load_user_slot_selected;
        persist_current_patch();
        return true;
    }

    return false;
}

static bool handle_encoder_press(void)
{
    if (ui_mode == UI_MODE_SAVE) {
        minidexed->SaveUserSlot((unsigned) load_user_slot_selected, 0);
        ui_mode = UI_MODE_PLAY;
        CLogger::Get ()->Write (FromButtons, LogDebug, "save slot %d and exit UI_MODE_SAVE", load_user_slot_selected);
        return true;
    }

    return false;
}

static bool handle_voice_dump_chord(int num)
{
    if (s_VoiceDumpChordFired) {
        return num == BUTTON_NUM_ALT || num == BUTTON_NUM_FMODE;
    }

    if ((num == BUTTON_NUM_ALT || num == BUTTON_NUM_FMODE)
        && alt_held()
        && button_pushes[BUTTON_NUM_FMODE] == 1) {
        s_VoiceDumpChordFired = true;
        if (minidexed->DumpCurrentVoiceSysEx(0)) {
            led_request_flash_success();
            CLogger::Get ()->Write (FromButtons, LogDebug, "sent current voice sysex dump");
        } else {
            led_request_flash_failure();
            CLogger::Get ()->Write (FromButtons, LogWarning, "failed to send current voice sysex dump");
        }
        return true;
    }

    return false;
}

void process_pending_microtuning(void)
{
    int delta = s_MicrotuningEncoderDelta;
    s_MicrotuningEncoderDelta = 0;

    while (delta != 0) {
        bool up = delta > 0;
        unsigned current = minidexed->GetMicrotuningScaleID();
        unsigned next = minidexed->GetNextMicrotuningScaleID(up);
        if (next == current) {
            break;
        }
        if (!minidexed->SetMicrotuningScale(next)) {
            led_request_flash_failure();
            break;
        }
        delta += up ? -1 : 1;
    }
}

void handle_encoder(bool up){
    // CLogger::Get ()->Write (FromButtons, LogDebug, "handle_encoder %s", up ? "up" : "down");
    static u64 last_encoder_click = 0;
    CLogger::Get ()->Write (FromButtons, LogDebug, "ui_mode is %d", ui_mode);
    
    if(ui_mode == UI_MODE_PLAY){
        if(param_active == PARAM_NONE){
            return;
        } else if(param_active == PARAM_MICROTUNING) {
            int delta = s_MicrotuningEncoderDelta;
            if (up && delta < 99) {
                s_MicrotuningEncoderDelta = delta + 1;
            } else if (!up && delta > -99) {
                s_MicrotuningEncoderDelta = delta - 1;
            }
            return;
        } else if(param_active == PARAM_VOLUME){
            int val = minidexed->GetTGParameter(CMiniDexed::TGParameterVolume, 0);
            if(up){
                val += (val < 127);
            } else {
                val -= (val > 0);
            }
            minidexed->SetTGParameter(CMiniDexed::TGParameterVolume, val, 0);
            return;
        } else if(param_active == PARAM_MIDI_CHANNEL){
            int val = (int) midi_channel_to_display(minidexed->GetTGParameter(CMiniDexed::TGParameterMIDIChannel, 0));
            if(up){
                val += (val < 16);
            } else {
                val -= (val > 0);
            }
            minidexed->SetMIDIChannel(display_to_midi_channel(val), 0);
            m0ss_config_set_number("MIDIChan", val);
            return;
        } else if(param_active == PARAM_REVERB_LEVEL){
            int val = minidexed->GetParameter(CMiniDexed::ParameterReverbLevel);
            if(up){
                val += (val < 99);
            } else {
                val -= (val > 0);
            }
            minidexed->SetParameter(CMiniDexed::ParameterReverbLevel, val);
            m0ss_config_set_number("ReverbMix", val);
            return;
        } else if(param_active == PARAM_REVERB_SIZE){
            int val = minidexed->GetParameter(CMiniDexed::ParameterReverbSize);
            if(up){
                val += (val < 99);
            } else {
                val -= (val > 0);
            }
            minidexed->SetParameter(CMiniDexed::ParameterReverbSize, val);
            m0ss_config_set_number("ReverbTime", val);
            return;
        } else {
            struct param_t param = params[param_active];
            uint8_t op_code = param.is_global ? OP_CODE_GLOBAL : op_active;
            uint8_t val = minidexed->GetVoiceParameter(param.idx, op_code, 0);
            CLogger::Get ()->Write (FromButtons, LogDebug, "change param");
            if(up){
                val += val < param.max;
            } else {
                val -= val > 0;
            }
            minidexed->SetVoiceParameter(param.idx, val, op_code, 0);
        }
    } else if (ui_mode == UI_MODE_LOAD){
        if (load_source_mode == LOAD_SOURCE_PRESET) {
            if (s_PresetBankCount <= 0) {
                return;
            }

            int program = minidexed->GetTGParameter(CMiniDexed::TGParameterProgram, 0);
            bool changed = false;
            if (up) {
                program++;
                if (program >= (int) CSysExFileLoader::VoicesPerBank) {
                    if (s_PresetBankPos < s_PresetBankCount - 1) {
                        program = 0;
                        s_PresetBankPos++;
                        changed = true;
                    } else {
                        // already at last bank and last voice: no-op
                        return;
                    }
                } else {
                    changed = true;
                }
            } else {
                program--;
                if (program < 0) {
                    if (s_PresetBankPos > 0) {
                        program = (int) CSysExFileLoader::VoicesPerBank - 1;
                        s_PresetBankPos--;
                        changed = true;
                    } else {
                        // already at first bank and first voice: no-op
                        return;
                    }
                } else {
                    changed = true;
                }
            }

            if (!changed) {
                return;
            }
            minidexed->SetTGParameter(CMiniDexed::TGParameterVoiceBank, s_PresetBanks[s_PresetBankPos], 0);
            minidexed->SetTGParameter(CMiniDexed::TGParameterProgram, program, 0);
            load_preset_bank_display = s_PresetBankPos + 1;
            persist_current_patch();
        } else {
            int next = find_next_populated_user_slot(load_user_slot_selected, up);
            if (next >= 0) {
                load_user_slot_selected = next;
                if (minidexed->LoadUserSlot((unsigned) load_user_slot_selected, 0)) {
                    load_user_slot_loaded = load_user_slot_selected;
                    persist_current_patch();
                }
            }
        }
    } else if (ui_mode == UI_MODE_SAVE) {
        if (up) {
            if (load_user_slot_selected < 99) {
                load_user_slot_selected++;
            }
        } else {
            if (load_user_slot_selected > 0) {
                load_user_slot_selected--;
            }
        }
    }


    // u64 passed = now - last_encoder_click;
    // last_encoder_click = now;
    // int click_multiplier = passed > 100000 ? 1 : passed > 50000 ? 4 : passed > 10000 ? 10 : 30;
}


void handle_button_press(int num){
    if (handle_voice_dump_chord(num)) {
        return;
    }

    if (ccmap_is_learning()) {
        if (num == BUTTON_NUM_ALT) {
            ccmap_alt_pressed();
            return;
        }

        if (!ccmap_is_waiting_for_parameter()) {
            return;
        }

        if (alt_held()) {
            ccmap_cancel_alt_exit();
        }

        const char *pTarget = ccmap_target_for_button((unsigned) num, alt_held());
        if (pTarget != nullptr) {
            ccmap_select_learn_target(pTarget);
        } else {
            led_request_flash_failure();
        }
        return;
    }

    switch(num){
        case BUTTON_NUM_PEG_RATE_1:
            param_active = alt_held() ? PEG_RATE_1 : PEG_LVL_1;
            break;
        case BUTTON_NUM_PEG_RATE_2:
            param_active = alt_held() ? PEG_RATE_2 : PEG_LVL_2;
            break;
        case BUTTON_NUM_PEG_RATE_3:
            param_active = alt_held() ? PEG_RATE_3 : PEG_LVL_3;
            break;
        case BUTTON_NUM_PEG_RATE_4:
            param_active = alt_held() ? PEG_RATE_4 : PEG_LVL_4;
            break;
        case BUTTON_NUM_FB:
            if(alt_held()){
                param_active = FB;
            } else {
                param_active = PARAM_VOLUME;
            }
            break;
        case BUTTON_NUM_PATCH:
            if (ui_mode == UI_MODE_SAVE) {
                ui_mode = UI_MODE_PLAY;
                CLogger::Get ()->Write (FromButtons, LogDebug, "exit UI_MODE_SAVE");
            } else if (alt_held()) {
                ui_mode = UI_MODE_SAVE;
                if (load_user_slot_selected < 0) {
                    load_user_slot_selected = 0;
                } else if (load_user_slot_selected > 99) {
                    load_user_slot_selected = 99;
                }
                CLogger::Get ()->Write (FromButtons, LogDebug, "set UI_MODE_SAVE");
            } else {
                    load_source_mode = LOAD_SOURCE_USERSLOT;
                    enter_load_mode();
                    load_selected_patch();
                    CLogger::Get ()->Write (FromButtons, LogDebug,
                                            load_source_mode == LOAD_SOURCE_USERSLOT
                                                ? "load source USER SLOT"
                                                : "load source PRESET");
            }
            break;
        case BUTTON_NUM_LIB:
            if (alt_held()) {
                param_active = PARAM_MICROTUNING;
            } else {
                load_source_mode = LOAD_SOURCE_PRESET;
                enter_load_mode();
                load_selected_patch();
                CLogger::Get ()->Write (FromButtons, LogDebug, "load source PRESET");
            }
            break;
        case BUTTON_NUM_KEY_SYNC:{
            if(alt_held()){
                param_active = TRANSPOSE;
            } else if (m0ss_config_get_hardware_revision() >= 1) {
                bool key_sync = minidexed->GetVoiceParameter(params[KEY_SYNC].idx, OP_CODE_GLOBAL, 0);
                key_sync = !key_sync;
                minidexed->SetVoiceParameter(params[KEY_SYNC].idx, key_sync, OP_CODE_GLOBAL, 0);
            } else {
                param_active = KEY_SYNC;
            }
            break;
        }
        case BUTTON_NUM_LFO_FRQ:
            param_active = alt_held() ? DLY : FRQ;
            break;
        case BUTTON_NUM_LFO_AMD:
            param_active = alt_held() ? AMD : PMD;
            break;
        case BUTTON_NUM_LFO_SYNC:{
            if(alt_held()){
                param_active = PMS;
            } else {
                bool lfo_sync = minidexed->GetVoiceParameter(params[LFO_SYNC].idx, OP_CODE_GLOBAL, 0);
                lfo_sync = !lfo_sync;
                minidexed->SetVoiceParameter(params[LFO_SYNC].idx, lfo_sync, OP_CODE_GLOBAL, 0);
            }
            break;
        }
        case BUTTON_NUM_LFO_WAV:{
            if(alt_held()){
                ccmap_enter_learn();
                break;
            }
            struct param_t param = params[LFO_WAVE];
            uint8_t lfo_wave = minidexed->GetVoiceParameter(param.idx, OP_CODE_GLOBAL, 0);
            lfo_wave = lfo_wave < param.max ? lfo_wave + 1 : 0;
            minidexed->SetVoiceParameter(param.idx, lfo_wave, OP_CODE_GLOBAL, 0);
            break;
        }
        case BUTTON_NUM_OP:{
            if(alt_held()){
                param_active = ALGO;
                // struct param_t param = params[ALGO];
                // uint8_t algo = minidexed->GetVoiceParameter(param.idx, OP_CODE_GLOBAL, 0);
                // algo = algo < param.max ? algo + 1 : 0;
                // minidexed->SetVoiceParameter(param.idx, algo, OP_CODE_GLOBAL, 0);
            } else {
                op_active = op_active < 5 ? op_active + 1 : 0;
            }
            break;
        }
        case BUTTON_NUM_FMODE:{
            struct param_t param = params[F_MODE];
            uint8_t f_mode = minidexed->GetVoiceParameter(param.idx, op_active, 0);
            f_mode = f_mode < param.max ? f_mode + 1 : 0;
            minidexed->SetVoiceParameter(param.idx, f_mode, op_active, 0);
            break;
        }
        case BUTTON_NUM_LEVEL:
            if (alt_held()) {
                struct param_t param = params[OP_ENABLE];
                uint8_t op_enable = minidexed->GetVoiceParameter(param.idx, op_active, 0);
                op_enable = op_enable == 0 ? 1 : 0;
                minidexed->SetVoiceParameter(param.idx, op_enable, op_active, 0);
            } else {
                param_active = LVL;
            }
            break;
        case BUTTON_NUM_KVEL:
            param_active = alt_held() ? A_MOD : K_VEL;
            break;
        case BUTTON_NUM_TUNE:
            param_active = alt_held() ? R_SCALE : TUNE;
            break;
        case BUTTON_NUM_COARSE:
            param_active = alt_held() ? FINE : COARSE;
            break;
        case BUTTON_NUM_LCURVE: {
            if(alt_held()){
                param_active = PARAM_REVERB_LEVEL;
                break;
            }
            struct param_t param = params[L_CURVE];
            uint8_t l_curve = minidexed->GetVoiceParameter(param.idx, op_active, 0);
            l_curve = l_curve < param.max ? l_curve + 1 : 0;
            minidexed->SetVoiceParameter(param.idx, l_curve, op_active, 0);
            break;
        }
        case BUTTON_NUM_RCURVE: {
            if(alt_held()){
                param_active = PARAM_REVERB_SIZE;
                break;
            }
            struct param_t param = params[R_CURVE];
            uint8_t r_curve = minidexed->GetVoiceParameter(param.idx, op_active, 0);
            r_curve = r_curve < param.max ? r_curve + 1 : 0;
            minidexed->SetVoiceParameter(param.idx, r_curve, op_active, 0);
            break;
        }
        case BUTTON_NUM_BRKP:
            param_active = alt_held() ? PARAM_MIDI_CHANNEL : BRK_P;
            break;
        case BUTTON_NUM_DPTHL:
            param_active = alt_held() ? R_DEPTH : L_DEPTH;
            break;
        case BUTTON_NUM_ALT:
            // handle alt
            break;
        case BUTTON_NUM_AEG_RATE_1:
            param_active = alt_held() ? AMP_EG_RATE_1 : AMP_EG_LVL_1;
            break;
        case BUTTON_NUM_AEG_RATE_2:
            param_active = alt_held() ? AMP_EG_RATE_2 : AMP_EG_LVL_2;
            break;
        case BUTTON_NUM_AEG_RATE_3:
            param_active = alt_held() ? AMP_EG_RATE_3 : AMP_EG_LVL_3;
            break;
        case BUTTON_NUM_AEG_RATE_4:
            param_active = alt_held() ? AMP_EG_RATE_4 : AMP_EG_LVL_4;
            break;
        default: break;
    }
    if(num != BUTTON_NUM_PATCH && (num != BUTTON_NUM_LIB || alt_held())){
        if(ui_mode != UI_MODE_PLAY){
            CLogger::Get ()->Write (FromButtons, LogDebug, "set UI_MODE_PLAY");
        }
        ui_mode = UI_MODE_PLAY;
    }
    CLogger::Get ()->Write (FromButtons, LogDebug, "handle_button_press %d", num);
}

void process_buttons(void){
    for (int i =0; i< NUM_BUTTONS; i++)
    {
        bool state = button_state[i];
        unsigned int now = CTimer::GetClockTicks ();
        if(button_pushes[i] == 0) // was not pushed
        {
            if(state == 0) // maybe pushed ( 0 is low so maybe pressed )
            {
                if( (now - button_time[i]) > BUTTON_DEBOUNCE_TIME ) // confirm pressed
                {
                    button_pushes[i] = 1;
                    button_state[i] = 0;
                    button_time[i] = now;
                    if(i == BUTTON_NUM_ENCODER){
                        CLogger::Get ()->Write (FromButtons, LogDebug, "encoder pushed");
                        if (!handle_encoder_press()) {
                            encoder_preview_note_on();
                        }
                    } else {
                        CLogger::Get ()->Write (FromButtons, LogDebug, "button %d pushed", i);
                        handle_button_press(i);
                    }
                }
            }
        }
        
        // check for releases
        else if(button_pushes[i] == 1) // was pushed
        {
            if(state == 1) // maybe released ( 1 is high so released)
            {
                unsigned int now = CTimer::GetClockTicks ();
                if( (now - button_time[i]) > BUTTON_DEBOUNCE_TIME ) // confirm released
                {
                    button_pushes[i] = 0;
                    button_state[i] = 1;
                    button_time[i] = now;
                    if(i == BUTTON_NUM_ENCODER){
                        CLogger::Get ()->Write (FromButtons, LogDebug, "encoder released");
                        encoder_preview_note_off();
                    } else {
                        CLogger::Get ()->Write (FromButtons, LogDebug, "button %d released", i);
                        if (i == BUTTON_NUM_ALT || i == BUTTON_NUM_FMODE) {
                            s_VoiceDumpChordFired = false;
                        }
                        if(i == BUTTON_NUM_ALT){
                            ccmap_alt_released();
                        }
                    }
                }
            }
        }
    }
}

void scan_buttons(void){
    CTimer* const pTimer = CTimer::Get();
    for(u8 i=0; i<8; i++) // 8 pins per mux
    {
        // set the mux bits
        mux_a0.Write(mux_code[i][0]);
        mux_a1.Write(mux_code[i][1]);
        mux_a2.Write(mux_code[i][2]);

        pTimer->usDelay(5);
        
        // read the pins
        button_state[i * 3 + 0] = mux_1.Read();
        button_state[i * 3 + 1] = mux_2.Read();
        button_state[i * 3 + 2] = mux_3.Read();
    }
    button_state[24] = button1.Read();
    button_state[25] = button2.Read();
    button_state[26] = button3.Read();
    button_state[27] = button4.Read();
    button_state[28] = button5.Read();
    button_state[29] = button6.Read();
}

void buttons_init(CMiniDexed *_miniDexed){
    minidexed = _miniDexed;
}

void buttons_sysex_loaded(void)
{
    refresh_preset_bank_cache();
}

void buttons_restore_persisted_patch(void)
{
    int bank = -1;
    int patch = -1;
    if (!m0ss_config_get_number("CurBank", &bank) || !m0ss_config_get_number("CurPatch", &patch)) {
        return;
    }

    if (bank == 0) {
        if (patch >= 0 && patch <= 99 && minidexed->IsUserSlotPopulated((unsigned) patch)) {
            load_source_mode = LOAD_SOURCE_USERSLOT;
            load_user_slot_selected = patch;
            if (minidexed->LoadUserSlot((unsigned) load_user_slot_selected, 0)) {
                load_user_slot_loaded = load_user_slot_selected;
            }
        }
        return;
    }

    if (bank >= 1 && bank <= s_PresetBankCount && patch >= 0
        && patch < (int) CSysExFileLoader::VoicesPerBank) {
        load_source_mode = LOAD_SOURCE_PRESET;
        s_PresetBankPos = bank - 1;
        load_preset_bank_display = bank;
        minidexed->SetTGParameter(CMiniDexed::TGParameterVoiceBank, s_PresetBanks[s_PresetBankPos], 0);
        minidexed->SetTGParameter(CMiniDexed::TGParameterProgram, patch, 0);
    }
}

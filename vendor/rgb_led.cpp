// #include <WS28XX/ws28xxstripe.h>
#include <WS28XX/ws2812oversmi.h>
#include <circle/logger.h>
#include <circle/util.h>
#include <circle/timer.h>
#include "strings.h"

#include "minidexed.h"
#include "rgb_led.h"
#include "buttons.h"
#include "ccmap.h"
#include "m0ssconfig.h"

static const char FromLED[] = "LED";

// CWS28XXStripe led_strip(SK6812, NUM_LED, 4000000, 0);
static CWS2812OverSMI *led_strip = nullptr;
static CMiniDexed *minidexed = nullptr;

LOGMODULE ("rgb");

static struct Pixel Red = {
    .red = 8, 
    .green = 0,
    .blue = 0
};
static struct Pixel Green = {
    .red = 0, 
    .green = 10,
    .blue = 0
};
static struct Pixel Blue = {
    .red = 0, 
    .green = 0,
    .blue = 12
};
static struct Pixel LightBlue = {
    .red = 1,
    .green = 7,
    .blue = 12
};
static struct Pixel LightPink = {
    .red = 12,
    .green = 2,
    .blue = 8
};
static struct Pixel On = {
    .red = 4, 
    .green = 3,
    .blue = 1
};
static struct Pixel Off = {
    .red = 0, 
    .green = 0,
    .blue = 0
};
static unsigned s_SaveBlinkCounter = 0;
static int s_FlashColor = 0;   // 0=none, 1=green, 2=red
static unsigned s_FlashCounter = 0;
static const unsigned s_FlashPhaseTicks = 35;

static const u64 SplashIntervalUs = 100000ULL;
static u64 s_SplashLastUpdateUs = 0;
static u32 s_SplashRNG = 1;
static boolean s_SplashRunning = FALSE;

static const unsigned TensRowLEDs[10] = {42, 39, 38, 35, 34, 31, 30, 27, 26, 23};
static const unsigned OnesRowLEDs[10] = {41, 40, 37, 36, 33, 32, 29, 28, 25, 24};

static void set_led(unsigned int idx, struct Pixel pixel){
    assert(led_strip != nullptr);
    led_strip->SetLED(2, idx, pixel.red, pixel.green, pixel.blue);
}

static struct Pixel pixel_fade(float val){
    struct Pixel pixel = {
        .red = (u8)(10.0 * val),
        .green = (u8)(150.0 * val),
        .blue = (u8)(50.0 * val)
    };
    return pixel;
}

static u32 splash_rand(void)
{
    s_SplashRNG = s_SplashRNG * 1664525U + 1013904223U;
    return s_SplashRNG;
}

static void splash_tick(void)
{
    if (!s_SplashRunning || led_strip == nullptr) {
        return;
    }

    u64 now_us = CTimer::GetClockTicks64();
    if (now_us - s_SplashLastUpdateUs < SplashIntervalUs) {
        return;
    }
    s_SplashLastUpdateUs = now_us;

    for (unsigned i = 0; i < NUM_LED; i++) {
        set_led(i, Off);
    }

    unsigned led = (unsigned) (splash_rand() % NUM_LED);
    set_led(led, On);
    led_strip->Update();
}

static void led_start_splash(void)
{
    if (s_SplashRunning) {
        return;
    }

    CTimer::Get()->RegisterPeriodicHandler(splash_tick);
    s_SplashRunning = TRUE;
    s_SplashLastUpdateUs = CTimer::GetClockTicks64();
    s_SplashRNG = (u32) s_SplashLastUpdateUs;
}

void set_number_display(uint8_t val, struct Pixel on_pixel){
    uint8_t tens = val / 10;
    uint8_t ones = val % 10;
    uint8_t overflow_tens = tens > 9 ? tens - 9 : 0;

    set_led(23, overflow_tens >= 10 ? Blue : (tens >= 9 ? on_pixel : Off)); // 90 / 190+
    set_led(24, ones >= 9 ? on_pixel : Off); // 9
    set_led(25, ones >= 8 ? on_pixel : Off);
    set_led(26, overflow_tens >= 9 ? Blue : (tens >= 8 ? on_pixel : Off)); // 80 / 180+
    set_led(27, overflow_tens >= 8 ? Blue : (tens >= 7 ? on_pixel : Off)); // 70 / 170+
    set_led(28, ones >= 7 ? on_pixel : Off);
    set_led(29, ones >= 6 ? on_pixel : Off);
    set_led(30, overflow_tens >= 7 ? Blue : (tens >= 6 ? on_pixel : Off)); // 60 / 160+
    set_led(31, overflow_tens >= 6 ? Blue : (tens >= 5 ? on_pixel : Off)); // 50 / 150+
    set_led(32, ones >= 5 ? on_pixel : Off);
    set_led(33, ones >= 4 ? on_pixel : Off);
    set_led(34, overflow_tens >= 5 ? Blue : (tens >= 4 ? on_pixel : Off)); // 40 / 140+
    set_led(35, overflow_tens >= 4 ? Blue : (tens >= 3 ? on_pixel : Off)); // 30 / 130+
    set_led(36, ones >= 3 ? on_pixel : Off);
    set_led(37, ones >= 2 ? on_pixel : Off);
    set_led(38, overflow_tens >= 3 ? Blue : (tens >= 2 ? on_pixel : Off)); // 20 / 120+
    set_led(39, overflow_tens >= 2 ? Blue : (tens >= 1 ? on_pixel : Off)); // 10 / 110+
    set_led(40, ones >= 1 ? on_pixel : Off);
    set_led(41, ones >= 0 ? on_pixel : Off);
    set_led(42, overflow_tens >= 1 ? Blue : (tens >= 0 ? on_pixel : Off)); // 0 / 100+
}

static void set_tens_row(uint8_t tens, struct Pixel on_pixel)
{
    for (unsigned d = 0; d < 10; d++) {
        set_led(TensRowLEDs[d], tens >= d ? on_pixel : Off);
    }
}

static void set_ones_digit(uint8_t digit, struct Pixel pixel)
{
    if (digit < 10) {
        set_led(OnesRowLEDs[digit], pixel);
    }
}

void led_request_flash_success(void)
{
    s_FlashColor = 1;
    s_FlashCounter = 0;
}

void led_request_flash_failure(void)
{
    s_FlashColor = 2;
    s_FlashCounter = 0;
}

bool render_leds(void){
    if (s_FlashColor != 0) {
        unsigned phase = s_FlashCounter / s_FlashPhaseTicks; // 0..3 = on/off/on/off
        if (phase >= 4) {
            s_FlashColor = 0;
        } else {
            bool bOn = (phase % 2) == 0;
            struct Pixel flashPixel = (s_FlashColor == 1) ? Green : Red;
            for (unsigned i = 0; i < NUM_LED; i++) {
                set_led(i, bOn ? flashPixel : Off);
            }
            s_FlashCounter++;
            led_strip->Update();
            return true;
        }
    }

    if (ccmap_is_waiting_for_parameter() || ccmap_is_waiting_for_cc()) {
        struct Pixel learnPixel = ccmap_is_waiting_for_parameter() ? LightBlue : LightPink;
        for (unsigned i = 0; i < NUM_LED; i++) {
            set_led(i, learnPixel);
        }
        led_strip->Update();
        return true;
    }

    // operator row also acts as preset-bank indicator in preset load mode.
    if (ui_mode == UI_MODE_LOAD && load_source_mode == LOAD_SOURCE_PRESET) {
        for (unsigned i = 0; i < 6; i++) {
            set_led(i, Off);
        }
        if (load_preset_bank_display >= 1 && load_preset_bank_display <= 6) {
            // Match panel labels 1..6 (right-to-left across existing OP LEDs).
            set_led(6 - (unsigned) load_preset_bank_display, On);
        }
    } else {
        for (unsigned op = 0; op < 6; op++) {
            uint8_t op_enabled = minidexed->GetVoiceParameter(params[OP_ENABLE].idx, op, 0);
            struct Pixel op_pixel = (op_active == (int) op) ? On : (op_enabled ? Off : Blue);
            set_led(5 - op, op_pixel); // OP1..OP6 map to LED7..LED2
        }
    }

    // lfo waveform
    uint8_t lfo_wav = minidexed->GetVoiceParameter(params[LFO_WAVE].idx, OP_CODE_GLOBAL, 0);
    set_led(6, lfo_wav == 0 ? On : Off);
    set_led(7, lfo_wav == 1 ? On : Off);
    set_led(8, lfo_wav == 2 ? On : Off);
    set_led(9, lfo_wav == 3 ? On : Off);
    set_led(10, lfo_wav == 4 ? On : Off);
    set_led(11, lfo_wav == 5 ? On : Off);
    
    // lfo-sync // bodged over in v0.2
    uint8_t lfo_sync = minidexed->GetVoiceParameter(params[LFO_SYNC].idx, OP_CODE_GLOBAL, 0);
    set_led(12, lfo_sync ? On : Off);

    // key-sync
    uint8_t key_sync = minidexed->GetVoiceParameter(params[KEY_SYNC].idx, OP_CODE_GLOBAL, 0);
    // v1.0 errata: keep the KEY_SYNC LED off.
    set_led(13, m0ss_config_get_hardware_revision() >= 1 && key_sync ? On : Off);
    
    // f-mode
    uint8_t f_mode = minidexed->GetVoiceParameter(params[F_MODE].idx, op_active, 0);
    set_led(14, f_mode ? On : Off);
    
    // curves (if selected operator is disabled, flood curve LEDs blue to indicate disable state)
    uint8_t selected_op_enabled = minidexed->GetVoiceParameter(params[OP_ENABLE].idx, op_active, 0);
    if (!selected_op_enabled) {
        for (unsigned i = 14; i <= 21; i++) {
            set_led(i, Blue);
        }
    } else {
        uint8_t l_curve = minidexed->GetVoiceParameter(params[L_CURVE].idx, op_active, 0);
        uint8_t r_curve = minidexed->GetVoiceParameter(params[R_CURVE].idx, op_active, 0);
        set_led(15, r_curve == 0 ? On : Off);
        set_led(16, l_curve == 0 ? On : Off);
        set_led(17, l_curve == 1 ? On : Off);
        set_led(18, r_curve == 1 ? On : Off);
        set_led(19, r_curve == 2 ? On : Off);
        set_led(20, l_curve == 2 ? On : Off);
        set_led(21, l_curve == 3 ? On : Off);
        set_led(22, r_curve == 3 ? On : Off);
    }

    // led bars
    if(ui_mode == UI_MODE_PLAY){
        if(param_active == PARAM_NONE){
            for(unsigned i = 23; i< NUM_LED; i++){
                set_led(i, Off);
            }
        } else if(param_active == PARAM_VOLUME) {
            uint8_t val = (uint8_t) minidexed->GetTGParameter(CMiniDexed::TGParameterVolume, 0);
            set_number_display(val, On);
        } else if(param_active == PARAM_MICROTUNING) {
            set_number_display((uint8_t) minidexed->GetMicrotuningScaleID(), On);
        } else if(param_active == PARAM_MIDI_CHANNEL) {
            int channel = minidexed->GetTGParameter(CMiniDexed::TGParameterMIDIChannel, 0);
            uint8_t display = channel == CMIDIDevice::OmniMode ? 0 : (channel < CMIDIDevice::Channels ? channel + 1 : 0);
            set_number_display(display, On);
        } else if(param_active == PARAM_REVERB_LEVEL) {
            set_number_display((uint8_t) minidexed->GetParameter(CMiniDexed::ParameterReverbLevel), On);
        } else if(param_active == PARAM_REVERB_SIZE) {
            set_number_display((uint8_t) minidexed->GetParameter(CMiniDexed::ParameterReverbSize), On);
        } else {
            param_t param = params[param_active];
            uint8_t val = minidexed->GetVoiceParameter(param.idx, param.is_global ? OP_CODE_GLOBAL : op_active, 0);
            set_number_display(val, On);
        }
    } else if(ui_mode == UI_MODE_LOAD){
        if (load_source_mode == LOAD_SOURCE_PRESET) {
            unsigned program = minidexed->GetTGParameter(CMiniDexed::TGParameterProgram, 0);
            if (program >= CSysExFileLoader::VoicesPerBank) {
                program = CSysExFileLoader::VoicesPerBank - 1;
            }
            set_number_display((uint8_t) program, On);
        } else {
            set_number_display((uint8_t) load_user_slot_selected, Blue);
        }
    } else if (ui_mode == UI_MODE_SAVE) {
        int slot = load_user_slot_selected;
        if (slot < 0) {
            slot = 0;
        } else if (slot > 99) {
            slot = 99;
        }

        uint8_t tens = (uint8_t) (slot / 10);
        uint8_t ones = (uint8_t) (slot % 10);
        set_tens_row(tens, Blue);

        // Ones row shows occupancy for this decade.
        for (uint8_t d = 0; d < 10; d++) {
            unsigned nSlot = (unsigned) (tens * 10 + d);
            set_ones_digit(d, minidexed->IsUserSlotPopulated(nSlot) ? Blue : Off);
        }

        // Loaded user voice slot glows yellow when visible in this decade.
        if (load_user_slot_loaded >= 0 && (load_user_slot_loaded / 10) == (int) tens) {
            set_ones_digit((uint8_t) (load_user_slot_loaded % 10), Green);
        }

        // Cursor blinks red when on; when off keep base occupancy color unchanged.
        if (((s_SaveBlinkCounter++) % 300) < 150) {
            set_ones_digit(ones, Red);
        }
    }

    // led_strip.m_SPIMaster.SetClock(6400000);
    led_strip->Update();
    return true;
}

bool led_init(CMiniDexed *_miniDexed){
    if (_miniDexed != nullptr) {
        minidexed = _miniDexed;
    }
    // led_strip.Initialize();
    if (led_strip == nullptr) {
        led_strip = new CWS2812OverSMI(1 << 2, NUM_LED);
        assert(led_strip != nullptr);
    }

    for(int i=0; i<NUM_LED; i++){
        set_led(i, Off);
        // set_led(i, On); // for testing LEDs
    }
    // led_strip.m_SPIMaster.SetClock(4000000);
    led_strip->Update();
    led_start_splash();
    return true;
}

void led_stop_splash(void)
{
    s_SplashRunning = FALSE;
}

#ifndef BUTTONS_H
#define BUTTONS_H

#include "minidexed.h"

#define NUM_BUTTONS (24 + 6) // 24 in the mux, 6 direct to GPIO
#define BUTTON_DEBOUNCE_TIME 50000 // 50 ms (tick perios is 10ms)

#define BUTTON_NUM_ALT          25
#define BUTTON_NUM_ENCODER      29
#define BUTTON_NUM_PEG_RATE_1   26  // 26
#define BUTTON_NUM_PEG_RATE_2   18  // 18
#define BUTTON_NUM_PEG_RATE_3   3   // 3
#define BUTTON_NUM_PEG_RATE_4   15  // 15
#define BUTTON_NUM_FB           0   // 0
#define BUTTON_NUM_PATCH        12  // 12
#define BUTTON_NUM_LIB          28  // 28
#define BUTTON_NUM_KEY_SYNC     9   // 9
#define BUTTON_NUM_LFO_FRQ      19  // 19
#define BUTTON_NUM_LFO_AMD      1   // 1
#define BUTTON_NUM_LFO_SYNC     21  // 21
#define BUTTON_NUM_LFO_WAV      7   // 7
#define BUTTON_NUM_OP           13  // 13
#define BUTTON_NUM_FMODE        6   // 6
#define BUTTON_NUM_LEVEL        23  // 23
#define BUTTON_NUM_KVEL         17  // 17
#define BUTTON_NUM_TUNE         5   // 5
#define BUTTON_NUM_COARSE       11  // 11
#define BUTTON_NUM_LCURVE       10  // 10
#define BUTTON_NUM_RCURVE       4   // 4
#define BUTTON_NUM_BRKP         16  // 16
#define BUTTON_NUM_DPTHL        22  // 22
#define BUTTON_NUM_AEG_RATE_1   14  // 14
#define BUTTON_NUM_AEG_RATE_2   8   // 8
#define BUTTON_NUM_AEG_RATE_3   20  // 20
#define BUTTON_NUM_AEG_RATE_4   2   // 2
#define OP_CODE_GLOBAL 6

#define UI_MODE_PLAY 0
#define UI_MODE_LOAD 1
#define UI_MODE_SAVE 2

#define LOAD_SOURCE_PRESET 0
#define LOAD_SOURCE_USERSLOT 1

#define PARAM_VOLUME -2
#define PARAM_MICROTUNING -3
#define PARAM_MIDI_CHANNEL -4
#define PARAM_REVERB_LEVEL -5
#define PARAM_REVERB_SIZE -6
#define PARAM_NONE -1

// global
#define PEG_RATE_1 0
#define PEG_RATE_2 1
#define PEG_RATE_3 2
#define PEG_RATE_4 3
#define PEG_LVL_1 4
#define PEG_LVL_2 5
#define PEG_LVL_3 6
#define PEG_LVL_4 7
#define ALGO 8
#define FB 9
#define KEY_SYNC 10
#define FRQ 11
#define DLY 12
#define PMD 13
#define AMD 14
#define LFO_SYNC 15
#define LFO_WAVE 16
#define PMS 17
#define TRANSPOSE 18

// operators
#define AMP_EG_RATE_1 19
#define AMP_EG_RATE_2 20
#define AMP_EG_RATE_3 21
#define AMP_EG_RATE_4 22
#define AMP_EG_LVL_1 23
#define AMP_EG_LVL_2 24
#define AMP_EG_LVL_3 25
#define AMP_EG_LVL_4 26
#define BRK_P 27
#define L_DEPTH 28
#define R_DEPTH 29
#define L_CURVE 30
#define R_CURVE 31
#define R_SCALE 32
#define A_MOD 33
#define K_VEL 34
#define LVL 35
#define F_MODE 36
#define COARSE 37
#define FINE 38
#define TUNE 39
#define OP_ENABLE 40

extern int param_active;
extern int op_active;
extern int ui_mode;
extern int load_source_mode;
extern int load_preset_bank_display;
extern int load_user_slot_selected;
extern int load_user_slot_loaded;

struct param_t {
    u8 max;
    u8 idx;
    bool is_global;
};

const struct param_t params[] = {
    // globals
    {99, 0, true},    // DEXED_PITCH_EG_R1
    {99, 1, true},    // DEXED_PITCH_EG_R2
    {99, 2, true},    // DEXED_PITCH_EG_R3
    {99, 3, true},    // DEXED_PITCH_EG_R4
    {99, 4, true},    // DEXED_PITCH_EG_L1
    {99, 5, true},    // DEXED_PITCH_EG_L2
    {99, 6, true},    // DEXED_PITCH_EG_L3
    {99, 7, true},    // DEXED_PITCH_EG_L4
    {31, 8, true},    // DEXED_ALGORITHM
    {7, 9, true},     // DEXED_FEEDBACK
    {1, 10, true},    // DEXED_OSC_KEY_SYNC
    {99, 11, true},   // DEXED_LFO_SPEED
    {99, 12, true},   // DEXED_LFO_DELAY
    {99, 13, true},   // DEXED_LFO_PITCH_MOD_DEP
    {99, 14, true},   // DEXED_LFO_AMP_MOD_DEP
    {1, 15, true},    // DEXED_LFO_SYNC
    {5, 16, true},    // DEXED_LFO_WAVE
    {7, 17, true},    // DEXED_LFO_PITCH_MOD_SENS
    {48, 18, true},   // DEXED_TRANSPOSE

    // operators
    // {99, 19, false},    // DEXED_OP_EG_R1
    // {99, 20, false},    // DEXED_OP_EG_R2
    // {99, 21, false},    // DEXED_OP_EG_R3
    // {99, 22, false},    // DEXED_OP_EG_R4
    // {99, 23, false},    // DEXED_OP_EG_L1
    // {99, 24, false},    // DEXED_OP_EG_L2
    // {99, 25, false},    // DEXED_OP_EG_L3
    // {99, 26, false},    // DEXED_OP_EG_L4
    // {99, 27, false},    // DEXED_OP_LEV_SCL_BRK_PT
    // {99, 28, false},    // DEXED_OP_SCL_LEFT_DEPTH
    // {99, 29, false},    // DEXED_OP_SCL_RGHT_DEPTH
    // {3, 30, false},	    // DEXED_OP_SCL_LEFT_CURVE
    // {3, 31, false},	    // DEXED_OP_SCL_RGHT_CURVE
    // {7, 32, false},     // DEXED_OP_OSC_RATE_SCALE
    // {3, 33, false},     // DEXED_OP_AMP_MOD_SENS
    // {7, 34, false},     // DEXED_OP_KEY_VEL_SENS
    // {99, 35, false},    // DEXED_OP_OUTPUT_LEV
    // {1, 36, false},	    // DEXED_OP_OSC_MODE
    // {31, 37, false},    // DEXED_OP_FREQ_COARSE
    // {99, 38, false},    // DEXED_OP_FREQ_FINE
    // {14, 39, false},	// DEXED_OP_OSC_DETUNE
    // {1, 40, false}		// DEXED_OP_ENABLE
    {99, 0, false},    // DEXED_OP_EG_R1
    {99, 1, false},    // DEXED_OP_EG_R2
    {99, 2, false},    // DEXED_OP_EG_R3
    {99, 3, false},    // DEXED_OP_EG_R4
    {99, 4, false},    // DEXED_OP_EG_L1
    {99, 5, false},    // DEXED_OP_EG_L2
    {99, 6, false},    // DEXED_OP_EG_L3
    {99, 7, false},    // DEXED_OP_EG_L4
    {99, 8, false},    // DEXED_OP_LEV_SCL_BRK_PT
    {99, 9, false},    // DEXED_OP_SCL_LEFT_DEPTH
    {99, 10, false},    // DEXED_OP_SCL_RGHT_DEPTH
    {3, 11, false},	    // DEXED_OP_SCL_LEFT_CURVE
    {3, 12, false},	    // DEXED_OP_SCL_RGHT_CURVE
    {7, 13, false},     // DEXED_OP_OSC_RATE_SCALE
    {3, 14, false},     // DEXED_OP_AMP_MOD_SENS
    {7, 15, false},     // DEXED_OP_KEY_VEL_SENS
    {99, 16, false},    // DEXED_OP_OUTPUT_LEV
    {1, 17, false},	    // DEXED_OP_OSC_MODE
    {31, 18, false},    // DEXED_OP_FREQ_COARSE
    {99, 19, false},    // DEXED_OP_FREQ_FINE
    {14, 20, false},	// DEXED_OP_OSC_DETUNE
    {1, 21, false}		// DEXED_OP_ENABLE
};

void scan_buttons(void);
void process_buttons(void);
void process_pending_microtuning(void);
void handle_encoder(bool up);
void buttons_init(CMiniDexed *_miniDexed);
void buttons_sysex_loaded(void);
void buttons_restore_persisted_patch(void);

#endif

#include "ccmap.h"

#include <circle/logger.h>
#include <circle/util.h>
#include <fatfs/ff.h>
#include <assert.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

#include "buttons.h"
#include "midi.h"
#include "mididevice.h"
#include "minidexed.h"
#include "rgb_led.h"

LOGMODULE ("ccmap");

static const char MapPath[] = "SD:/m0ss-cc-map.txt";

enum TLearnState
{
	LearnOff,
	LearnWaitingForParameter,
	LearnWaitingForCC
};

enum TTargetKind
{
	TargetVoice,
	TargetTG,
	TargetGlobal,
	TargetController,
	TargetAction,
	TargetMicrotuning
};

enum TControllerTarget
{
	ControllerNone,
	ControllerModWheel,
	ControllerBreath,
	ControllerFoot
};

enum TActionTarget
{
	TargetActionNone,
	ActionSustain,
	ActionPortamentoMode,
	ActionSostenuto,
	ActionHold2,
	ActionAllSoundOff,
	ActionAllNotesOff,
	ActionOmniModeOff,
	ActionOmniModeOn,
	ActionMonoModeOn,
	ActionPolyModeOn
};

struct TTarget
{
	const char *pName;
	TTargetKind Kind;
	bool bLearnable;
	int nMin;
	int nMax;
	unsigned nVoiceParam;
	bool bGlobalVoice;
	CMiniDexed::TTGParameter TGParam;
	CMiniDexed::TParameter GlobalParam;
	TControllerTarget Controller;
	TActionTarget Action;
};

#define VOICE_TARGET(name, id, global, learnable) \
	{ name, TargetVoice, learnable, 0, params[id].max, params[id].idx, global, CMiniDexed::TGParameterUnknown, CMiniDexed::ParameterUnknown, ControllerNone, TargetActionNone }

#define TG_TARGET(name, param, minv, maxv, learnable) \
	{ name, TargetTG, learnable, minv, maxv, 0, false, param, CMiniDexed::ParameterUnknown, ControllerNone, TargetActionNone }

#define GLOBAL_TARGET(name, param, minv, maxv, learnable) \
	{ name, TargetGlobal, learnable, minv, maxv, 0, false, CMiniDexed::TGParameterUnknown, param, ControllerNone, TargetActionNone }

#define CONTROLLER_TARGET(name, controller) \
	{ name, TargetController, false, 0, 127, 0, false, CMiniDexed::TGParameterUnknown, CMiniDexed::ParameterUnknown, controller, TargetActionNone }

#define ACTION_TARGET(name, action, minv, maxv) \
	{ name, TargetAction, false, minv, maxv, 0, false, CMiniDexed::TGParameterUnknown, CMiniDexed::ParameterUnknown, ControllerNone, action }

static const TTarget s_Targets[] = {
	VOICE_TARGET("PitchEGRATE1", PEG_RATE_1, true, true),
	VOICE_TARGET("PitchEGRATE2", PEG_RATE_2, true, true),
	VOICE_TARGET("PitchEGRATE3", PEG_RATE_3, true, true),
	VOICE_TARGET("PitchEGRATE4", PEG_RATE_4, true, true),
	VOICE_TARGET("PitchEGLVL1", PEG_LVL_1, true, true),
	VOICE_TARGET("PitchEGLVL2", PEG_LVL_2, true, true),
	VOICE_TARGET("PitchEGLVL3", PEG_LVL_3, true, true),
	VOICE_TARGET("PitchEGLVL4", PEG_LVL_4, true, true),
	VOICE_TARGET("Algorithm", ALGO, true, true),
	VOICE_TARGET("Feedback", FB, true, true),
	VOICE_TARGET("KeySync", KEY_SYNC, true, true),
	VOICE_TARGET("LFOSpeed", FRQ, true, true),
	VOICE_TARGET("LFODelay", DLY, true, true),
	VOICE_TARGET("LFOPMD", PMD, true, true),
	VOICE_TARGET("LFOAMD", AMD, true, true),
	VOICE_TARGET("LFOSync", LFO_SYNC, true, true),
	VOICE_TARGET("LFOWave", LFO_WAVE, true, true),
	VOICE_TARGET("LFOPMS", PMS, true, true),
	VOICE_TARGET("Transpose", TRANSPOSE, true, true),
	VOICE_TARGET("AmpEGRATE1", AMP_EG_RATE_1, false, true),
	VOICE_TARGET("AmpEGRATE2", AMP_EG_RATE_2, false, true),
	VOICE_TARGET("AmpEGRATE3", AMP_EG_RATE_3, false, true),
	VOICE_TARGET("AmpEGRATE4", AMP_EG_RATE_4, false, true),
	VOICE_TARGET("AmpEGLVL1", AMP_EG_LVL_1, false, true),
	VOICE_TARGET("AmpEGLVL2", AMP_EG_LVL_2, false, true),
	VOICE_TARGET("AmpEGLVL3", AMP_EG_LVL_3, false, true),
	VOICE_TARGET("AmpEGLVL4", AMP_EG_LVL_4, false, true),
	VOICE_TARGET("BreakPoint", BRK_P, false, true),
	VOICE_TARGET("LDepth", L_DEPTH, false, true),
	VOICE_TARGET("RDepth", R_DEPTH, false, true),
	VOICE_TARGET("LCurve", L_CURVE, false, true),
	VOICE_TARGET("RCurve", R_CURVE, false, true),
	VOICE_TARGET("RateScale", R_SCALE, false, true),
	VOICE_TARGET("AmpModSens", A_MOD, false, true),
	VOICE_TARGET("KeyVelSens", K_VEL, false, true),
	VOICE_TARGET("OutputLevel", LVL, false, true),
	VOICE_TARGET("FMode", F_MODE, false, true),
	VOICE_TARGET("Coarse", COARSE, false, true),
	VOICE_TARGET("Fine", FINE, false, true),
	VOICE_TARGET("Tune", TUNE, false, true),
	VOICE_TARGET("OpEnable", OP_ENABLE, false, true),

	TG_TARGET("Volume", CMiniDexed::TGParameterVolume, 0, 127, true),
	{ "Microtuning", TargetMicrotuning, true, 0, 99, 0, false, CMiniDexed::TGParameterUnknown, CMiniDexed::ParameterUnknown, ControllerNone, TargetActionNone },
	GLOBAL_TARGET("CompressorEnable", CMiniDexed::ParameterCompressorEnable, 0, 1, true),
	GLOBAL_TARGET("ReverbEnable", CMiniDexed::ParameterReverbEnable, 0, 1, true),
	GLOBAL_TARGET("ReverbHighDamp", CMiniDexed::ParameterReverbHighDamp, 0, 99, true),
	GLOBAL_TARGET("ReverbLowDamp", CMiniDexed::ParameterReverbLowDamp, 0, 99, true),
	GLOBAL_TARGET("ReverbLowPass", CMiniDexed::ParameterReverbLowPass, 0, 99, true),
	GLOBAL_TARGET("ReverbDiffusion", CMiniDexed::ParameterReverbDiffusion, 0, 99, true),
	GLOBAL_TARGET("ReverbMix", CMiniDexed::ParameterReverbLevel, 0, 99, true),
	GLOBAL_TARGET("ReverbTime", CMiniDexed::ParameterReverbSize, 0, 99, true),

	TG_TARGET("BankSelectMSB", CMiniDexed::TGParameterVoiceBankMSB, 0, 127, false),
	TG_TARGET("BankSelectLSB", CMiniDexed::TGParameterVoiceBankLSB, 0, 127, false),
	TG_TARGET("Pan", CMiniDexed::TGParameterPan, 0, 127, false),
	TG_TARGET("Expression", CMiniDexed::TGParameterUnknown, 0, 127, false),
	TG_TARGET("PortamentoTime", CMiniDexed::TGParameterPortamentoTime, 0, 99, false),
	TG_TARGET("Resonance", CMiniDexed::TGParameterResonance, 0, 99, false),
	TG_TARGET("Cutoff", CMiniDexed::TGParameterCutoff, 0, 99, false),
	TG_TARGET("ReverbSend", CMiniDexed::TGParameterReverbSend, 0, 99, false),
	TG_TARGET("MasterTune", CMiniDexed::TGParameterMasterTune, -99, 99, false),
	CONTROLLER_TARGET("ModWheel", ControllerModWheel),
	CONTROLLER_TARGET("BreathController", ControllerBreath),
	CONTROLLER_TARGET("FootController", ControllerFoot),
	ACTION_TARGET("Sustain", ActionSustain, 0, 1),
	ACTION_TARGET("PortamentoMode", ActionPortamentoMode, 0, 1),
	ACTION_TARGET("Sostenuto", ActionSostenuto, 0, 1),
	ACTION_TARGET("Hold2", ActionHold2, 0, 1),
	ACTION_TARGET("AllSoundOff", ActionAllSoundOff, 0, 127),
	ACTION_TARGET("AllNotesOff", ActionAllNotesOff, 0, 127),
	ACTION_TARGET("OmniModeOff", ActionOmniModeOff, 0, 127),
	ACTION_TARGET("OmniModeOn", ActionOmniModeOn, 0, 127),
	ACTION_TARGET("MonoModeOn", ActionMonoModeOn, 0, 127),
	ACTION_TARGET("PolyModeOn", ActionPolyModeOn, 0, 127)
};

static CMiniDexed *s_pSynthesizer = 0;
static const TTarget *s_CCMap[128];
static const TTarget *s_pLearnTarget = 0;
static TLearnState s_LearnState = LearnOff;
static bool s_bAltExitCandidate = false;
static volatile bool s_bSavePending = false;
static volatile bool s_bLearnSavePending = false;

static const TTarget *find_target(const char *pName)
{
	if (pName == 0 || *pName == '\0')
	{
		return 0;
	}

	for (unsigned i = 0; i < sizeof s_Targets / sizeof s_Targets[0]; i++)
	{
		if (strcmp(s_Targets[i].pName, pName) == 0)
		{
			return &s_Targets[i];
		}
	}

	return 0;
}

static int clamp_value(u8 ucValue, int nMin, int nMax)
{
	int nValue = ucValue;
	if (nValue < nMin)
	{
		return nMin;
	}
	if (nValue > nMax)
	{
		return nMax;
	}
	return nValue;
}

static void set_default(unsigned nCC, const char *pName)
{
	assert(nCC < 128);
	s_CCMap[nCC] = find_target(pName);
	if (s_CCMap[nCC] == 0)
	{
		LOGWARN("Default CC target not found: %s", pName);
	}
}

static void load_defaults(void)
{
	for (unsigned nCC = 0; nCC < 128; nCC++)
	{
		s_CCMap[nCC] = 0;
	}

	set_default(MIDI_CC_BANK_SELECT_MSB, "BankSelectMSB");
	set_default(MIDI_CC_MODULATION, "ModWheel");
	set_default(MIDI_CC_BREATH_CONTROLLER, "BreathController");
	set_default(MIDI_CC_FOOT_PEDAL, "FootController");
	set_default(MIDI_CC_PORTAMENTO_TIME, "PortamentoTime");
	set_default(MIDI_CC_VOLUME, "Volume");
	set_default(MIDI_CC_PAN_POSITION, "Pan");
	set_default(MIDI_CC_EXPRESSION, "Expression");
	set_default(MIDI_CC_BANK_SELECT_LSB, "BankSelectLSB");
	set_default(MIDI_CC_SUSTAIN, "Sustain");
	set_default(MIDI_CC_PORTAMENTO, "PortamentoMode");
	set_default(MIDI_CC_SOSTENUTO, "Sostenuto");
	set_default(MIDI_CC_HOLD2, "Hold2");
	set_default(MIDI_CC_RESONANCE, "Resonance");
	set_default(MIDI_CC_FREQUENCY_CUTOFF, "Cutoff");
	set_default(MIDI_CC_REVERB_LEVEL, "ReverbSend");
	set_default(MIDI_CC_DETUNE_LEVEL, "MasterTune");
	set_default(MIDI_CC_ALL_SOUND_OFF, "AllSoundOff");
	set_default(MIDI_CC_ALL_NOTES_OFF, "AllNotesOff");
	set_default(MIDI_CC_OMNI_MODE_OFF, "OmniModeOff");
	set_default(MIDI_CC_OMNI_MODE_ON, "OmniModeOn");
	set_default(MIDI_CC_MONO_MODE_ON, "MonoModeOn");
	set_default(MIDI_CC_POLY_MODE_ON, "PolyModeOn");
}

static bool write_map(void)
{
	FIL File;
	FRESULT Result = f_open(&File, MapPath, FA_WRITE | FA_CREATE_ALWAYS);
	if (Result != FR_OK)
	{
		LOGWARN("Cannot write %s (%d)", MapPath, Result);
		return false;
	}

	for (unsigned nCC = 0; nCC < 128; nCC++)
	{
		char Line[64];
		const char *pName = s_CCMap[nCC] ? s_CCMap[nCC]->pName : "";
		unsigned nLen = snprintf(Line, sizeof Line, "CC%u=%s\n", nCC, pName);
		unsigned nWritten = 0;
		Result = f_write(&File, Line, nLen, &nWritten);
		if (Result != FR_OK || nWritten != nLen)
		{
			LOGWARN("Cannot write CC map line %u (%d)", nCC, Result);
			f_close(&File);
			return false;
		}
	}

	f_close(&File);
	return true;
}

static char *trim(char *pText)
{
	while (*pText && isspace((unsigned char)*pText))
	{
		pText++;
	}

	char *pEnd = pText + strlen(pText);
	while (pEnd > pText && isspace((unsigned char)pEnd[-1]))
	{
		*--pEnd = '\0';
	}

	return pText;
}

static void parse_map_line(char *Line)
{
	char *pLine = trim(Line);
	if (*pLine == '\0' || *pLine == '#')
	{
		return;
	}

	if (strncmp(pLine, "CC", 2) != 0)
	{
		LOGWARN("Ignoring invalid CC map line: %s", pLine);
		return;
	}

	char *pEquals = strchr(pLine, '=');
	if (pEquals == 0)
	{
		LOGWARN("Ignoring invalid CC map line: %s", pLine);
		return;
	}

	*pEquals = '\0';
	int nCC = atoi(pLine + 2);
	if (nCC < 0 || nCC > 127)
	{
		LOGWARN("Ignoring out-of-range CC map line: %s", pLine);
		return;
	}

	char *pName = trim(pEquals + 1);
	if (*pName == '\0')
	{
		s_CCMap[nCC] = 0;
		return;
	}

	const TTarget *pTarget = find_target(pName);
	if (pTarget == 0)
	{
		LOGWARN("Unknown CC target for CC%d: %s", nCC, pName);
		s_CCMap[nCC] = 0;
		return;
	}

	s_CCMap[nCC] = pTarget;
}

static bool load_map(void)
{
	FIL File;
	FRESULT Result = f_open(&File, MapPath, FA_READ);
	if (Result != FR_OK)
	{
		return false;
	}

	for (unsigned nCC = 0; nCC < 128; nCC++)
	{
		s_CCMap[nCC] = 0;
	}

	char Line[96];
	unsigned nPos = 0;
	for (;;)
	{
		char Ch;
		unsigned nRead = 0;
		Result = f_read(&File, &Ch, 1, &nRead);
		if (Result != FR_OK || nRead == 0)
		{
			break;
		}

		if (Ch == '\n' || nPos >= sizeof Line - 1)
		{
			Line[nPos] = '\0';
			nPos = 0;
			parse_map_line(Line);
		}
		else if (Ch != '\r')
		{
			Line[nPos++] = Ch;
		}
	}

	if (nPos > 0)
	{
		Line[nPos] = '\0';
		parse_map_line(Line);
	}

	f_close(&File);
	return true;
}

void ccmap_init(CMiniDexed *pSynthesizer)
{
	s_pSynthesizer = pSynthesizer;

	if (!load_map())
	{
		LOGNOTE("Creating default %s", MapPath);
		load_defaults();
		write_map();
	}
	else
	{
		write_map();
	}
}

void ccmap_process_pending_save(void)
{
	if (!s_bSavePending)
	{
		return;
	}

	bool bLearnSave = s_bLearnSavePending;
	s_bSavePending = false;
	s_bLearnSavePending = false;

	if (write_map())
	{
		if (bLearnSave)
		{
			led_request_flash_success();
		}
	}
	else
	{
		led_request_flash_failure();
	}
}

bool ccmap_is_learning(void)
{
	return s_LearnState != LearnOff;
}

bool ccmap_is_waiting_for_parameter(void)
{
	return s_LearnState == LearnWaitingForParameter;
}

bool ccmap_is_waiting_for_cc(void)
{
	return s_LearnState == LearnWaitingForCC;
}

void ccmap_enter_learn(void)
{
	s_pLearnTarget = 0;
	s_bAltExitCandidate = false;
	s_LearnState = LearnWaitingForParameter;
	LOGNOTE("MIDI learn: waiting for parameter");
}

void ccmap_exit_learn(void)
{
	s_pLearnTarget = 0;
	s_bAltExitCandidate = false;
	s_LearnState = LearnOff;
	LOGNOTE("MIDI learn: exit");
}

void ccmap_alt_pressed(void)
{
	if (ccmap_is_learning())
	{
		s_bAltExitCandidate = true;
	}
}

void ccmap_alt_released(void)
{
	if (ccmap_is_learning() && s_bAltExitCandidate)
	{
		ccmap_exit_learn();
	}
	s_bAltExitCandidate = false;
}

void ccmap_cancel_alt_exit(void)
{
	s_bAltExitCandidate = false;
}

bool ccmap_select_learn_target(const char *pName)
{
	const TTarget *pTarget = find_target(pName);
	if (pTarget == 0 || !pTarget->bLearnable)
	{
		LOGWARN("MIDI learn target not learnable: %s", pName ? pName : "");
		led_request_flash_failure();
		return false;
	}

	s_pLearnTarget = pTarget;
	s_LearnState = LearnWaitingForCC;
	LOGNOTE("MIDI learn: selected %s", pTarget->pName);
	return true;
}

bool ccmap_capture_learn_cc(u8 ucCC)
{
	if (s_LearnState != LearnWaitingForCC || s_pLearnTarget == 0)
	{
		return false;
	}

	if (ucCC >= 128)
	{
		return false;
	}

	s_CCMap[ucCC] = s_pLearnTarget;
	LOGNOTE("MIDI learn: CC%u=%s", ucCC, s_pLearnTarget->pName);
	s_pLearnTarget = 0;
	s_LearnState = LearnWaitingForParameter;
	s_bSavePending = true;
	s_bLearnSavePending = true;
	return true;
}

static bool apply_target(const TTarget *pTarget, u8 ucValue, unsigned nTG, u8 ucChannel,
			 u8 *pChannelMap, u8 *pPreviousChannelMap)
{
	if (pTarget == 0 || s_pSynthesizer == 0)
	{
		return false;
	}

	int nValue = clamp_value(ucValue, pTarget->nMin, pTarget->nMax);

	switch (pTarget->Kind)
	{
	case TargetVoice:
		s_pSynthesizer->SetVoiceParameter(pTarget->nVoiceParam, (uint8_t)nValue,
						   pTarget->bGlobalVoice ? OP_CODE_GLOBAL : op_active,
						   nTG);
		return true;

	case TargetTG:
		if (strcmp(pTarget->pName, "Expression") == 0)
		{
			s_pSynthesizer->SetExpression(nValue, nTG);
		}
		else if (pTarget->TGParam == CMiniDexed::TGParameterVoiceBankMSB)
		{
			unsigned nPerfCh = s_pSynthesizer->GetPerformanceSelectChannel();
			if (nPerfCh != CMIDIDevice::Disabled
			    && (ucChannel == nPerfCh || nPerfCh == CMIDIDevice::OmniMode))
			{
				s_pSynthesizer->BankSelectMSBPerformance(nValue);
			}
			else
			{
				s_pSynthesizer->SetTGParameter(pTarget->TGParam, nValue, nTG);
			}
		}
		else if (pTarget->TGParam == CMiniDexed::TGParameterVoiceBankLSB)
		{
			unsigned nPerfCh = s_pSynthesizer->GetPerformanceSelectChannel();
			if (nPerfCh != CMIDIDevice::Disabled
			    && (ucChannel == nPerfCh || nPerfCh == CMIDIDevice::OmniMode))
			{
				s_pSynthesizer->BankSelectLSBPerformance(nValue);
			}
			else
			{
				s_pSynthesizer->SetTGParameter(pTarget->TGParam, nValue, nTG);
			}
		}
		else
		{
			s_pSynthesizer->SetTGParameter(pTarget->TGParam, nValue, nTG);
		}
		return true;

	case TargetGlobal:
		s_pSynthesizer->SetParameter(pTarget->GlobalParam, nValue);
		return true;

	case TargetController:
		switch (pTarget->Controller)
		{
		case ControllerModWheel:
			s_pSynthesizer->setModWheel(nValue, nTG);
			s_pSynthesizer->ControllersRefresh(nTG);
			return true;
		case ControllerBreath:
			s_pSynthesizer->setBreathController(nValue, nTG);
			s_pSynthesizer->ControllersRefresh(nTG);
			return true;
		case ControllerFoot:
			s_pSynthesizer->setFootController(nValue, nTG);
			s_pSynthesizer->ControllersRefresh(nTG);
			return true;
		default:
			return false;
		}

	case TargetAction:
		switch (pTarget->Action)
		{
		case ActionSustain:
			s_pSynthesizer->setSustain(nValue != 0, nTG);
			return true;
		case ActionPortamentoMode:
			s_pSynthesizer->setPortamentoMode(nValue != 0, nTG);
			return true;
		case ActionSostenuto:
			s_pSynthesizer->setSostenuto(nValue != 0, nTG);
			return true;
		case ActionHold2:
			s_pSynthesizer->setHoldMode(nValue != 0, nTG);
			return true;
		case ActionAllSoundOff:
			s_pSynthesizer->panic(ucValue, nTG);
			return true;
		case ActionAllNotesOff:
			if (pChannelMap == 0 || pChannelMap[nTG] != CMIDIDevice::OmniMode)
			{
				s_pSynthesizer->notesOff(ucValue, nTG);
			}
			return true;
		case ActionOmniModeOff:
			if (pChannelMap != 0 && pChannelMap[nTG] == CMIDIDevice::OmniMode)
			{
				u8 ucRestore = pPreviousChannelMap && pPreviousChannelMap[nTG] != CMIDIDevice::Disabled
					? pPreviousChannelMap[nTG] : ucChannel;
				s_pSynthesizer->SetMIDIChannel(ucRestore, nTG);
			}
			return true;
		case ActionOmniModeOn:
			s_pSynthesizer->SetMIDIChannel(CMIDIDevice::OmniMode, nTG);
			return true;
		case ActionMonoModeOn:
			s_pSynthesizer->setMonoMode(1, nTG);
			return true;
		case ActionPolyModeOn:
			s_pSynthesizer->setMonoMode(0, nTG);
			return true;
		default:
			return false;
		}

	case TargetMicrotuning:
		if (!s_pSynthesizer->SetMicrotuningScale((unsigned)nValue))
		{
			led_request_flash_failure();
		}
		return true;
	}

	return false;
}

bool ccmap_apply_global_cc(u8 ucCC, u8 ucValue, u8 ucChannel)
{
	if (ucCC >= 128)
	{
		return false;
	}

	const TTarget *pTarget = s_CCMap[ucCC];
	if (pTarget == 0 || s_pSynthesizer == 0)
	{
		return false;
	}

	if (pTarget->Kind == TargetTG
	    && (pTarget->TGParam == CMiniDexed::TGParameterVoiceBankMSB
		|| pTarget->TGParam == CMiniDexed::TGParameterVoiceBankLSB))
	{
		unsigned nPerfCh = s_pSynthesizer->GetPerformanceSelectChannel();
		if (nPerfCh != CMIDIDevice::Disabled
		    && (ucChannel == nPerfCh || nPerfCh == CMIDIDevice::OmniMode))
		{
			int nValue = clamp_value(ucValue, pTarget->nMin, pTarget->nMax);
			if (pTarget->TGParam == CMiniDexed::TGParameterVoiceBankMSB)
			{
				s_pSynthesizer->BankSelectMSBPerformance(nValue);
			}
			else
			{
				s_pSynthesizer->BankSelectLSBPerformance(nValue);
			}
			return true;
		}
	}

	return false;
}

bool ccmap_apply_cc(u8 ucCC, u8 ucValue, unsigned nTG, u8 ucChannel,
		    u8 *pChannelMap, u8 *pPreviousChannelMap)
{
	if (ucCC >= 128)
	{
		return false;
	}

	return apply_target(s_CCMap[ucCC], ucValue, nTG, ucChannel, pChannelMap, pPreviousChannelMap);
}

const char *ccmap_target_for_button(unsigned nButton, bool bAltHeld)
{
	switch (nButton)
	{
	case BUTTON_NUM_PEG_RATE_1:	return bAltHeld ? "PitchEGRATE1" : "PitchEGLVL1";
	case BUTTON_NUM_PEG_RATE_2:	return bAltHeld ? "PitchEGRATE2" : "PitchEGLVL2";
	case BUTTON_NUM_PEG_RATE_3:	return bAltHeld ? "PitchEGRATE3" : "PitchEGLVL3";
	case BUTTON_NUM_PEG_RATE_4:	return bAltHeld ? "PitchEGRATE4" : "PitchEGLVL4";
	case BUTTON_NUM_FB:		return bAltHeld ? "Feedback" : "Volume";
	case BUTTON_NUM_LIB:		return bAltHeld ? "Microtuning" : 0;
	case BUTTON_NUM_KEY_SYNC:	return bAltHeld ? "Transpose" : "KeySync";
	case BUTTON_NUM_LFO_FRQ:	return bAltHeld ? "LFODelay" : "LFOSpeed";
	case BUTTON_NUM_LFO_AMD:	return bAltHeld ? "LFOAMD" : "LFOPMD";
	case BUTTON_NUM_LFO_SYNC:	return bAltHeld ? "LFOPMS" : "LFOSync";
	case BUTTON_NUM_LFO_WAV:	return "LFOWave";
	case BUTTON_NUM_OP:		return bAltHeld ? "Algorithm" : 0;
	case BUTTON_NUM_FMODE:		return "FMode";
	case BUTTON_NUM_LEVEL:	return bAltHeld ? "OpEnable" : "OutputLevel";
	case BUTTON_NUM_KVEL:		return bAltHeld ? "AmpModSens" : "KeyVelSens";
	case BUTTON_NUM_TUNE:		return bAltHeld ? "RateScale" : "Tune";
	case BUTTON_NUM_COARSE:	return bAltHeld ? "Fine" : "Coarse";
	case BUTTON_NUM_LCURVE:	return bAltHeld ? "ReverbMix" : "LCurve";
	case BUTTON_NUM_RCURVE:	return bAltHeld ? "ReverbTime" : "RCurve";
	case BUTTON_NUM_BRKP:		return bAltHeld ? 0 : "BreakPoint";
	case BUTTON_NUM_DPTHL:		return bAltHeld ? "RDepth" : "LDepth";
	case BUTTON_NUM_AEG_RATE_1:	return bAltHeld ? "AmpEGRATE1" : "AmpEGLVL1";
	case BUTTON_NUM_AEG_RATE_2:	return bAltHeld ? "AmpEGRATE2" : "AmpEGLVL2";
	case BUTTON_NUM_AEG_RATE_3:	return bAltHeld ? "AmpEGRATE3" : "AmpEGLVL3";
	case BUTTON_NUM_AEG_RATE_4:	return bAltHeld ? "AmpEGRATE4" : "AmpEGLVL4";
	default:			return 0;
	}
}

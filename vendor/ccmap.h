#ifndef _ccmap_h
#define _ccmap_h

#include <circle/types.h>

class CMiniDexed;

void ccmap_init(CMiniDexed *pSynthesizer);
void ccmap_process_pending_save(void);

bool ccmap_is_learning(void);
bool ccmap_is_waiting_for_parameter(void);
bool ccmap_is_waiting_for_cc(void);
void ccmap_enter_learn(void);
void ccmap_exit_learn(void);
void ccmap_alt_pressed(void);
void ccmap_alt_released(void);
void ccmap_cancel_alt_exit(void);
bool ccmap_select_learn_target(const char *pName);
bool ccmap_capture_learn_cc(u8 ucCC);

bool ccmap_apply_global_cc(u8 ucCC, u8 ucValue, u8 ucChannel);
bool ccmap_apply_cc(u8 ucCC, u8 ucValue, unsigned nTG, u8 ucChannel,
		    u8 *pChannelMap, u8 *pPreviousChannelMap);

const char *ccmap_target_for_button(unsigned nButton, bool bAltHeld);

#endif

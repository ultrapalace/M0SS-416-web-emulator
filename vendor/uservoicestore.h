//
// uservoicestore.h
//
// MiniDexed - User voice slot storage
//

#ifndef _uservoicestore_h
#define _uservoicestore_h

#include <stdint.h>
#include <string>

class CUserVoiceStore
{
public:
	static const unsigned NumSlots = 100;
	static const unsigned VoiceSize = 156;

	CUserVoiceStore (void);

	// Initializes /user directory and loads populated slots into RAM.
	bool Initialize (void);

	// Saves a single slot to RAM + disk.
	bool SaveSlot (unsigned nSlot, const uint8_t *pVoiceData);

	// Loads a slot from RAM to output buffer. Returns false for empty slot.
	bool LoadSlot (unsigned nSlot, uint8_t *pVoiceData) const;

	bool IsSlotPopulated (unsigned nSlot) const;

private:
	bool ParseVoiceText (const std::string &Text, uint8_t *pVoiceData) const;
	std::string FormatVoiceText (const uint8_t *pVoiceData) const;
	std::string GetSlotPath (unsigned nSlot) const;
	int ParseSlotFromFileName (const char *pFileName) const;

private:
	bool m_bPopulated[NumSlots];
	uint8_t m_Voices[NumSlots][VoiceSize];
};

#endif

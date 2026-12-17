//
// uservoicestore.cpp
//
// MiniDexed - User voice slot storage
//

#include "uservoicestore.h"
#include <fatfs/ff.h>
#include <circle/logger.h>
#include <assert.h>
#include <ctype.h>
#include <string.h>
#include <stdio.h>

LOGMODULE ("uservoice");

static const char UserVoiceDir[] = "SD:/user";

CUserVoiceStore::CUserVoiceStore (void)
{
	for (unsigned i = 0; i < NumSlots; i++)
	{
		m_bPopulated[i] = false;
		memset (m_Voices[i], 0, sizeof m_Voices[i]);
	}
}

bool CUserVoiceStore::Initialize (void)
{
	for (unsigned i = 0; i < NumSlots; i++)
	{
		m_bPopulated[i] = false;
		memset (m_Voices[i], 0, sizeof m_Voices[i]);
	}

	DIR Dir;
	FRESULT Result = f_opendir (&Dir, UserVoiceDir);
	if (Result == FR_OK)
	{
		f_closedir (&Dir);
	}
	else if (Result == FR_NO_PATH)
	{
		Result = f_mkdir (UserVoiceDir);
		if (Result != FR_OK)
		{
			LOGWARN ("Cannot create user voice directory %s (err=%d)", UserVoiceDir, (int) Result);
			return false;
		}
	}
	else
	{
		LOGWARN ("Cannot access user voice directory %s (err=%d)", UserVoiceDir, (int) Result);
		return false;
	}

	FILINFO FileInfo;
	unsigned nLoaded = 0;
	Result = f_findfirst (&Dir, &FileInfo, UserVoiceDir, "*");
	while (Result == FR_OK && FileInfo.fname[0])
	{
		if ((FileInfo.fattrib & AM_DIR) == 0)
		{
			int nSlot = ParseSlotFromFileName (FileInfo.fname);
			if (0 <= nSlot && nSlot < (int) NumSlots)
			{
				std::string Path = std::string (UserVoiceDir) + "/" + FileInfo.fname;

				FIL File;
				Result = f_open (&File, Path.c_str (), FA_READ);
				if (Result == FR_OK)
				{
					std::string Text;
					char Buffer[256];
					UINT nRead = 0;
					do
					{
						Result = f_read (&File, Buffer, sizeof Buffer, &nRead);
						if (Result == FR_OK && nRead > 0)
						{
							Text.append (Buffer, nRead);
						}
					} while (Result == FR_OK && nRead > 0);
					f_close (&File);

					if (Result == FR_OK && ParseVoiceText (Text, m_Voices[nSlot]))
					{
						m_bPopulated[nSlot] = true;
						nLoaded++;
					}
					else
					{
						LOGWARN ("Invalid user voice data in %s", Path.c_str ());
					}
				}
				else
				{
					LOGWARN ("Cannot open user voice slot file %s (err=%d)", Path.c_str (), (int) Result);
				}
			}
		}

		Result = f_findnext (&Dir, &FileInfo);
	}

	f_closedir (&Dir);

	LOGNOTE ("Loaded %u user voice slots", nLoaded);
	return true;
}

bool CUserVoiceStore::SaveSlot (unsigned nSlot, const uint8_t *pVoiceData)
{
	if (nSlot >= NumSlots || pVoiceData == nullptr)
	{
		return false;
	}

	memcpy (m_Voices[nSlot], pVoiceData, VoiceSize);
	m_bPopulated[nSlot] = true;

	const std::string Path = GetSlotPath (nSlot);
	FIL File;
	FRESULT Result = f_open (&File, Path.c_str (), FA_WRITE | FA_CREATE_ALWAYS);
	if (Result != FR_OK)
	{
		LOGWARN ("Cannot save user slot %u to %s (err=%d)", nSlot, Path.c_str (), (int) Result);
		return false;
	}

	std::string Text = FormatVoiceText (m_Voices[nSlot]);
	UINT nWritten = 0;
	Result = f_write (&File, Text.c_str (), Text.length (), &nWritten);
	const bool bWriteOK = (Result == FR_OK && nWritten == Text.length ());
	f_close (&File);

	if (!bWriteOK)
	{
		LOGWARN ("Failed writing user slot %u to %s", nSlot, Path.c_str ());
		return false;
	}

	return true;
}

bool CUserVoiceStore::LoadSlot (unsigned nSlot, uint8_t *pVoiceData) const
{
	if (nSlot >= NumSlots || pVoiceData == nullptr)
	{
		return false;
	}

	if (!m_bPopulated[nSlot])
	{
		return false;
	}

	memcpy (pVoiceData, m_Voices[nSlot], VoiceSize);
	return true;
}

bool CUserVoiceStore::IsSlotPopulated (unsigned nSlot) const
{
	if (nSlot >= NumSlots)
	{
		return false;
	}

	return m_bPopulated[nSlot];
}

bool CUserVoiceStore::ParseVoiceText (const std::string &Text, uint8_t *pVoiceData) const
{
	assert (pVoiceData);

	unsigned nIndex = 0;
	size_t i = 0;
	while (i < Text.length ())
	{
		while (i < Text.length () && isspace ((unsigned char) Text[i]))
		{
			i++;
		}
		if (i >= Text.length ())
		{
			break;
		}

		char Token[3] = {0, 0, 0};
		unsigned nTokLen = 0;
		while (i < Text.length () && !isspace ((unsigned char) Text[i]))
		{
			if (nTokLen < 2)
			{
				Token[nTokLen++] = Text[i];
			}
			else
			{
				// Token too long for a byte.
				return false;
			}
			i++;
		}

		if (nTokLen != 2)
		{
			return false;
		}

		unsigned nValue = 0;
		if (sscanf (Token, "%2X", &nValue) != 1)
		{
			return false;
		}

		if (nIndex >= VoiceSize)
		{
			return false;
		}
		pVoiceData[nIndex++] = (uint8_t) nValue;
	}

	return nIndex == VoiceSize;
}

std::string CUserVoiceStore::FormatVoiceText (const uint8_t *pVoiceData) const
{
	static const char Hex[] = "0123456789ABCDEF";
	std::string Text;
	Text.reserve (VoiceSize * 3);

	for (unsigned i = 0; i < VoiceSize; i++)
	{
		Text += Hex[(pVoiceData[i] >> 4) & 0x0F];
		Text += Hex[pVoiceData[i] & 0x0F];
		if (i + 1 < VoiceSize)
		{
			Text += " ";
		}
	}
	Text += "\n";

	return Text;
}

std::string CUserVoiceStore::GetSlotPath (unsigned nSlot) const
{
	return std::string (UserVoiceDir) + "/" + std::to_string (nSlot) + ".uvx";
}

int CUserVoiceStore::ParseSlotFromFileName (const char *pFileName) const
{
	if (pFileName == nullptr || !isdigit ((unsigned char) pFileName[0]))
	{
		return -1;
	}

	unsigned nSlot = 0;
	unsigned i = 0;
	while (isdigit ((unsigned char) pFileName[i]))
	{
		nSlot = (nSlot * 10) + (unsigned) (pFileName[i] - '0');
		i++;
		if (nSlot >= NumSlots)
		{
			return -1;
		}
	}

	return (int) nSlot;
}

#include "m0ssconfig.h"

#include <fatfs/ff.h>
#include <circle/logger.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>

LOGMODULE ("m0ssconfig");

static const char ConfigPath[] = "SD:/m0ss-config.txt";
static const char ConfigTempPath[] = "SD:/m0ss-config.tmp";

static std::string s_ConfigText;
static bool s_bLoaded = false;
static int s_HardwareRevision = 0;
static volatile bool s_bDirty = false;
static volatile unsigned s_nSaveDelayTicks = 0;
static const unsigned SaveDelayTicks = 500;

static std::string trim(const std::string &Value)
{
	size_t Begin = 0;
	while (Begin < Value.length() && isspace((unsigned char)Value[Begin]))
	{
		Begin++;
	}

	size_t End = Value.length();
	while (End > Begin && isspace((unsigned char)Value[End-1]))
	{
		End--;
	}

	return Value.substr(Begin, End-Begin);
}

static bool read_text_file(const char *pPath, std::string *pText)
{
	pText->clear();
	FIL File;
	FRESULT Result = f_open(&File, pPath, FA_READ);
	if (Result != FR_OK)
	{
		return false;
	}

	char Buffer[512];
	UINT Read = 0;
	do
	{
		Result = f_read(&File, Buffer, sizeof Buffer, &Read);
		if (Result == FR_OK && Read > 0)
		{
			pText->append(Buffer, Read);
		}
	} while (Result == FR_OK && Read > 0);

	f_close(&File);
	return Result == FR_OK;
}

void m0ss_config_init(void)
{
	if (!read_text_file(ConfigPath, &s_ConfigText))
	{
		s_ConfigText = "MTSScale=0\n";
		s_bDirty = true;
		s_nSaveDelayTicks = SaveDelayTicks;
	}
	s_bLoaded = true;
	s_HardwareRevision = m0ss_config_get_number("HardwareRevision", 0);
}

int m0ss_config_get_hardware_revision(void)
{
	if (!s_bLoaded)
	{
		m0ss_config_init();
	}
	return s_HardwareRevision;
}

bool m0ss_config_get_number(const char *pName, int *pValue)
{
	if (!s_bLoaded)
	{
		m0ss_config_init();
	}

	const std::string Prefix = std::string(pName) + "=";
	size_t Position = 0;
	while (Position <= s_ConfigText.length())
	{
		size_t End = s_ConfigText.find('\n', Position);
		if (End == std::string::npos)
		{
			End = s_ConfigText.length();
		}

		std::string Line = trim(s_ConfigText.substr(Position, End-Position));
		if (Line.compare(0, Prefix.length(), Prefix) == 0)
		{
			std::string Value = trim(Line.substr(Prefix.length()));
			char *pEnd = nullptr;
			long Number = strtol(Value.c_str(), &pEnd, 10);
			if (pEnd != nullptr && *pEnd == '\0')
			{
				*pValue = (int)Number;
				return true;
			}
			return false;
		}

		if (End == s_ConfigText.length())
		{
			break;
		}
		Position = End + 1;
	}

	return false;
}

int m0ss_config_get_number(const char *pName, int nDefault)
{
	int Value = nDefault;
	return m0ss_config_get_number(pName, &Value) ? Value : nDefault;
}

void m0ss_config_set_number(const char *pName, int nValue)
{
	if (!s_bLoaded)
	{
		m0ss_config_init();
	}

	char ValueBuffer[32];
	snprintf(ValueBuffer, sizeof ValueBuffer, "%d", nValue);
	const std::string Prefix = std::string(pName) + "=";
	const std::string Setting = Prefix + ValueBuffer;
	std::string Output;
	bool Replaced = false;
	bool Changed = false;

	size_t Position = 0;
	while (Position < s_ConfigText.length())
	{
		size_t End = s_ConfigText.find('\n', Position);
		bool HasNewline = End != std::string::npos;
		if (!HasNewline)
		{
			End = s_ConfigText.length();
		}

		std::string Line = s_ConfigText.substr(Position, End-Position);
		if (trim(Line).compare(0, Prefix.length(), Prefix) == 0)
		{
			if (Line != Setting)
			{
				Changed = true;
			}
			Output += Setting;
			Replaced = true;
		}
		else
		{
			Output += Line;
		}
		Output += "\n";
		Position = HasNewline ? End + 1 : End;
	}

	if (!Replaced)
	{
		Output += Setting + "\n";
		Changed = true;
	}

	if (Changed)
	{
		s_ConfigText = Output;
		s_bDirty = true;
		s_nSaveDelayTicks = SaveDelayTicks;
	}
}

bool m0ss_config_save_now(void)
{
	if (!s_bLoaded)
	{
		m0ss_config_init();
	}

	FIL File;
	FRESULT Result = f_open(&File, ConfigTempPath, FA_WRITE | FA_CREATE_ALWAYS);
	if (Result != FR_OK)
	{
		LOGWARN("Cannot write %s (err=%d)", ConfigTempPath, (int)Result);
		return false;
	}

	UINT Written = 0;
	Result = f_write(&File, s_ConfigText.c_str(), s_ConfigText.length(), &Written);
	f_close(&File);
	if (Result != FR_OK || Written != s_ConfigText.length())
	{
		f_unlink(ConfigTempPath);
		LOGWARN("Cannot save %s", ConfigPath);
		return false;
	}

	f_unlink(ConfigPath);
	Result = f_rename(ConfigTempPath, ConfigPath);
	if (Result != FR_OK)
	{
		f_unlink(ConfigTempPath);
		LOGWARN("Cannot replace %s (err=%d)", ConfigPath, (int)Result);
		return false;
	}

	s_bDirty = false;
	return true;
}

void m0ss_config_process_pending_save(void)
{
	if (!s_bDirty)
	{
		return;
	}

	if (s_nSaveDelayTicks > 0)
	{
		s_nSaveDelayTicks--;
		return;
	}

	m0ss_config_save_now();
}

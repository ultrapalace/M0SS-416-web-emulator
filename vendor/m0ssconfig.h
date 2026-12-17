#ifndef _m0ssconfig_h
#define _m0ssconfig_h

void m0ss_config_init(void);
// 0 (including an absent setting) = v1.0; 1 = v1.1. Read at startup.
int m0ss_config_get_hardware_revision(void);
bool m0ss_config_get_number(const char *pName, int *pValue);
int m0ss_config_get_number(const char *pName, int nDefault);
void m0ss_config_set_number(const char *pName, int nValue);
void m0ss_config_process_pending_save(void);
bool m0ss_config_save_now(void);

#endif

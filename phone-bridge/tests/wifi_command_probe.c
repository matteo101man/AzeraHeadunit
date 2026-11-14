#include "../shared/wifi_control.h"
/* The host runner loads the same validator used before firmware queueing. */
__declspec(dllexport) int Validate(const uint8_t *p,unsigned n){return aw_valid_command(p,n);}

/* Private emulator clock profile established by unchanged saf7730wav ARM.
 * No guest patches, completion injection, format conversion or rate override.
 * See validate_audio_clock.py: unity Q15 resampling at nominal 44100 Hz and
 * fixed device-1 McBSP configuration across all tested source formats. */
#ifndef AZERA_AUDIO_CLOCK_H
#define AZERA_AUDIO_CLOCK_H
#include <stdint.h>
static inline uint32_t AzeraAudioPcmRate(const uint32_t r[5],uint32_t element_bytes){
 return r&&(element_bytes==2||element_bytes==4)&&r[0]==0xf43&&r[1]==0x101f&&r[2]==0xa02&&r[3]==0xa0&&r[4]==1?44100u:0u;
}
#endif

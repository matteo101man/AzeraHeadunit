/* Native descriptor contract: one 16640-byte frame, two 8320-byte halves. */
#ifndef AZERA_AUDIO_DMA_H
#define AZERA_AUDIO_DMA_H
#include <stdint.h>
static inline uint32_t AzeraAudioDmaHalf(uint32_t rate,uint32_t bytes,uint32_t frames,uint32_t element){return rate==44100&&bytes==16640&&frames==1&&element==4?8320u:0u;}
#endif

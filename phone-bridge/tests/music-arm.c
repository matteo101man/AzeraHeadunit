#include "../ce/music-wire.c"
static GM_MUSIC_CLIENT client;
uint32_t Begin(uint32_t e,uint32_t t,uint8_t*out){return gm_music_begin(&client,e,t,out);}
uint32_t PCM(uint32_t t,const uint8_t*p,uint32_t frames,uint8_t*out){return gm_music_pcm(&client,71,t,p,frames,out,32768);}
uint32_t Reply(const uint8_t*p,uint32_t n){return gm_music_reply(&client,p,n);}
uint32_t End(uint8_t*out){return gm_music_end(&client,71,out);}
uint32_t State(void){return (uint32_t)&client;}

#include "../mirror-rgb565.c"
static CP_MIRROR_RGB565 c;static uint8_t pixels[1024],body[600];
static uint32_t checks;
#define CHECK(x) do{checks++;if(!(x))return __LINE__;}while(0)
static void word(unsigned at,uint32_t v){unsigned i;for(i=0;i<4;i++)body[at+i]=(uint8_t)(v>>(8*i));}
static void packet(unsigned off,unsigned n,unsigned stamp){unsigned i;word(0,3);word(4,16);word(8,16);word(12,stamp);word(16,0);word(20,off);for(i=0;i<n;i++)body[24+i]=(uint8_t)(off+i);}
static unsigned zero(void){unsigned i;for(i=0;i<sizeof pixels;i++)if(pixels[i])return 0;return 1;}
uint32_t Run(void){unsigned i;
 CHECK(cp_mirror_rgb565_begin(&c,71,pixels,sizeof pixels)==0);
 packet(0,256,1);CHECK(cp_mirror_rgb565_feed(&c,72,body,280,100)==CP_MIRROR_STALE);CHECK(c.used==0);
 CHECK(cp_mirror_rgb565_feed(&c,71,body,280,0xfffffff0)==0);CHECK(!c.ready&&c.used==256);
 packet(256,256,1);CHECK(cp_mirror_rgb565_feed(&c,71,body,280,0x10)==0);CHECK(c.ready&&c.frames==1);
 for(i=0;i<512;i++)CHECK(pixels[i]==(uint8_t)i);
 CHECK(cp_mirror_rgb565_feed(&c,71,body,280,0x11)==CP_MIRROR_WAIT);
 CHECK(cp_mirror_rgb565_consume(&c,71,0x11)==0&&zero());
 packet(0,512,1);CHECK(cp_mirror_rgb565_feed(&c,71,body,536,20)==CP_MIRROR_INVALID);CHECK(!c.active&&zero());
 CHECK(cp_mirror_rgb565_begin(&c,71,pixels,sizeof pixels)==0);packet(0,256,1);CHECK(cp_mirror_rgb565_feed(&c,71,body,280,100)==0);
 packet(0,512,2);CHECK(cp_mirror_rgb565_feed(&c,71,body,536,110)==0&&c.ready&&c.stamp==2);CHECK(cp_mirror_rgb565_consume(&c,71,111)==0);
 packet(0,256,3);CHECK(cp_mirror_rgb565_feed(&c,71,body,280,200)==0);packet(255,256,3);CHECK(cp_mirror_rgb565_feed(&c,71,body,280,201)==CP_MIRROR_INVALID&&zero());
 CHECK(cp_mirror_rgb565_begin(&c,71,pixels,sizeof pixels)==0);packet(0,512,1);word(4,801);CHECK(cp_mirror_rgb565_feed(&c,71,body,536,100)==CP_MIRROR_INVALID&&zero());
 CHECK(cp_mirror_rgb565_begin(&c,71,pixels,sizeof pixels)==0);packet(0,512,1);CHECK(cp_mirror_rgb565_feed(&c,71,body,536,100)==0);CHECK(cp_mirror_rgb565_consume(&c,71,10101)==CP_MIRROR_INVALID&&zero());
 CHECK(cp_mirror_rgb565_begin(&c,71,pixels,sizeof pixels)==0);packet(0,256,1);CHECK(cp_mirror_rgb565_feed(&c,71,body,280,100)==0);packet(256,256,1);CHECK(cp_mirror_rgb565_feed(&c,71,body,280,10101)==CP_MIRROR_INVALID&&zero());
 CHECK(cp_mirror_rgb565_begin(&c,71,pixels,sizeof pixels)==0);CHECK(cp_mirror_rgb565_feed(&c,71,pixels,50,0)==CP_MIRROR_INVALID&&zero());
 CHECK(cp_mirror_rgb565_begin(&c,71,pixels,sizeof pixels)==0);packet(0,512,1);CHECK(cp_mirror_rgb565_feed(&c,71,body,536,100)==0);cp_mirror_rgb565_stop(&c);CHECK(!c.active&&!c.pixels&&zero());
 return 0;
}
uint32_t Count(void){return checks;}

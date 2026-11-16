/* Host harness: renders every G Market UI sound (ui/ui-sounds.c synthesis,
 * unchanged) to WAV files so they can be auditioned on a PC.
 *   zig cc -O2 tests/render-ui-sounds.c -o build/render-ui-sounds.exe && build\render-ui-sounds.exe build\ui-sounds */
#include <stdio.h>
#include <string.h>
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)u##s)
static H GetModuleHandleW(const W*n){(void)n;return 0;}
static void*oemexport(H m,const W*n){(void)m;(void)n;return 0;}
static void logline(const W*s){(void)s;}
enum {GM_SPEECH_IDLE,GM_SPEECH_ACQUIRING,GM_SPEECH_GRANTED,GM_SPEECH_RELEASING,GM_SPEECH_RELEASED,GM_SPEECH_UNKNOWN,GM_SPEECH_DETACHED};
#define GM_ACCEPTED 1
static U32 gm_runtime_tone(int r){(void)r;return 0;}
static U32 gm_runtime_tone_phase(void){return GM_SPEECH_DETACHED;}
#include "../ui/ui-sounds.c"
static void put32(FILE*f,U32 v){fputc(v&255,f);fputc(v>>8&255,f);fputc(v>>16&255,f);fputc(v>>24&255,f);}
static void put16(FILE*f,U32 v){fputc(v&255,f);fputc(v>>8&255,f);}
int main(int argc,char**argv){static const char*names[]={0,"tick","select","back","open","warn","done","disconnect","connect","error","startup"};
 const char*dir=argc>1?argv[1]:".";char path[512];U32 id,i;gm_sfx_tables();
 for(id=1;id<GM_SFX_COUNT;id++){FILE*f;gm_sfx_make(id);snprintf(path,sizeof path,"%s/%02u-%s.wav",dir,id,names[id]);f=fopen(path,"wb");if(!f)return 1;
  fwrite("RIFF",1,4,f);put32(f,36+gm_sfx_frames*2);fwrite("WAVEfmt ",1,8,f);put32(f,16);put16(f,1);put16(f,1);put32(f,GM_SFX_RATE);put32(f,GM_SFX_RATE*2);put16(f,2);put16(f,16);
  fwrite("data",1,4,f);put32(f,gm_sfx_frames*2);for(i=0;i<gm_sfx_frames;i++)put16(f,(U32)(unsigned short)gm_sfx_pcm[i]);fclose(f);
  {int peak=0;for(i=0;i<gm_sfx_frames;i++){int a=gm_sfx_pcm[i]<0?-gm_sfx_pcm[i]:gm_sfx_pcm[i];if(a>peak)peak=a;}printf("%-11s %5u ms  peak %5d\n",names[id],gm_sfx_frames*1000/GM_SFX_RATE,peak);}}
 return 0;}

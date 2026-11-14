/* Read-only multimedia capability queries. Never opens capture/playback streams
 * or changes OEM audio ownership. Device counts do not prove working routing. */
extern U32 waveOutGetNumDevs(void);
extern U32 waveInGetNumDevs(void);
extern U32 waveOutGetDevCaps(U32,void*,U32);
extern U32 waveInGetDevCaps(U32,void*,U32);
static U32 audio_word(const unsigned char *p){return p[0]|((U32)p[1]<<8)|((U32)p[2]<<16)|((U32)p[3]<<24);}
static void audio_probe(void){U32 count[2],kind,i,result;unsigned char caps[84] __attribute__((aligned(8)));W text[180],*out;int j;
 count[0]=waveOutGetNumDevs();count[1]=waveInGetNumDevs();
 out=controller_copy(text,L("PCM device counts: output="));out=controller_number(out,count[0]);out=controller_copy(out,L(" input="));controller_number(out,count[1]);logline(text);
 for(kind=0;kind<2;kind++)for(i=0;i<count[kind]&&i<8;i++){
  for(j=0;j<84;j++)caps[j]=0;
  result=kind?waveInGetDevCaps(i,caps,80):waveOutGetDevCaps(i,caps,84);
  out=controller_copy(text,kind?L("PCM input device="):L("PCM output device="));out=controller_number(out,i);out=controller_copy(out,L(" capsResult="));out=controller_number(out,result);
  if(!result){out=controller_copy(out,L(" formatMask="));out=controller_number(out,audio_word(caps+72));out=controller_copy(out,L(" channels="));out=controller_number(out,caps[76]|((U32)caps[77]<<8));out=controller_copy(out,L(" name="));for(j=0;j<32;j++){W c=(W)(caps[8+j*2]|((U32)caps[9+j*2]<<8));if(!c)break;*out++=c;}*out=0;}
  logline(text);
 }
 logline(L("PCM capability query only. No microphone capture or audio-route change."));
}

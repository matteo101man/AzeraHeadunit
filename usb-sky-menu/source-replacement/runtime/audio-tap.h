/* AzeraAudio.Tap.v1: the most recent mono samples G Market's own players are
 * sending to the speakers (USB music, iPhone mirror sound, karaoke), so the
 * K.K. visualizer can react to exactly what plays. One writer at a time
 * (whichever player is active); readers never block it.
 *   write   monotonic count of frames written (ring index = write % TAP_RING)
 *   latency frames between "written" and "heard" (queued output), so a reader
 *           analyses write-latency to stay in step with the sound
 *   heartbeat GetTickCount() of the last write; stale after ~300 ms */
#ifndef AZERA_AUDIO_TAP_H
#define AZERA_AUDIO_TAP_H
#define AZERA_TAP_NAME_LIT "AzeraAudio.Tap.v1"
#define AZERA_TAP_MAGIC 0x31504154u
#define AZERA_TAP_RING 131072u   /* > the deepest player queue (8 x 8192 frames) plus one window */
typedef struct{
 unsigned magic,size,rate;volatile unsigned write,latency,heartbeat;unsigned reserved[4];
 short ring[AZERA_TAP_RING];
} AZERA_TAP;
/* Writer helper: mix interleaved PCM16 to mono and append. */
static void azera_tap_write(AZERA_TAP*t,const short*pcm,unsigned frames,unsigned channels,unsigned rate,unsigned latency,unsigned now){unsigned i,w;
 if(!t)return;if(t->magic!=AZERA_TAP_MAGIC||t->size!=sizeof(AZERA_TAP)){t->magic=AZERA_TAP_MAGIC;t->size=sizeof(AZERA_TAP);t->write=0;}
 t->rate=rate;w=t->write;
 for(i=0;i<frames;i++){int s=pcm[i*channels];if(channels==2)s=(s+pcm[i*channels+1])/2;t->ring[(w+i)%AZERA_TAP_RING]=(short)s;}
 t->latency=latency;t->write=w+frames;t->heartbeat=now|1u;}
#endif

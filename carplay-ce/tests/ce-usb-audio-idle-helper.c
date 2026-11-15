/* Private USB regression: bind the real receiver, with no factory or mic grant.
 * This cannot start native audio and does not change /info advertisement. */
static CP_AUDIO_RECEIVER usb_audio_receiver;
static CP_AUDIO_SESSION usb_audio_session;
static uint8_t usb_audio_plain[CP_AUDIO_UDP_PCM];
static int usb_audio_idle_pump(void){U32 r;
 if(usb_audio_gate.active){r=cp_audio_resource_gate_step(&usb_audio_gate);if(r!=CP_AUDIO_OK&&r!=CP_AUDIO_WAIT&&r!=CP_AUDIO_STALE)return 0;}
 if(usb_audio_factory_lease||usb_audio_input_lease||usb_audio_gate.output_lease||usb_audio_receiver.playback.active||usb_audio_session.audio.active)return 0;
 r=cp_audio_receiver_step(&usb_audio_receiver,GetTickCount());return r==CP_CHANNEL_OK||r==CP_CHANNEL_WAIT||r==CP_CHANNEL_CLOSED;
}
static void usb_audio_idle_after_stop(void){U32 state[32],i;for(i=0;i<32;i++)state[i]=0;
 state[0]=0x49415a41;state[1]=1;state[2]=epoch;
 state[3]=!usb_audio_receiver.bound&&!usb_audio_receiver.closing&&!usb_audio_receiver.session&&!usb_audio_receiver.control&&!usb_audio_receiver.playback.active;
 state[4]=!usb_audio_session.bound&&!usb_audio_session.closing&&!usb_audio_session.audio.owned&&!usb_audio_session.audio.active&&!usb_audio_session.audio.closing;
 state[5]=usb_audio_factory_lease;state[6]=usb_audio_input_lease;state[7]=usb_audio_gate.output_lease;state[8]=usb_audio_receiver.submitted;
 state[9]=!store_erased(usb_audio_plain,sizeof usb_audio_plain);state[10]=usb_audio_receiver.error;
 save_cycle(L("\\DiskB\\usb-audio-idle-"),state);
}

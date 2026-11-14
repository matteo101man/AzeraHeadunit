
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
static int controller_authority=1,controller_band=-1,controller_frequency=-1,controller_active_source=-1;
static int controller_seek_active,controller_seek_direction=-1,controller_volume=-1,controller_mute=-1,controller_basic_received;
static void logline(const W*s){}
static W *controller_copy(W*out,const W*src){while(*src)*out++=*src++;*out=0;return out;}
static W *controller_number(W*out,U32 value){W tmp[10];int n=0;do{tmp[n++]=(W)('0'+value%10);value/=10;}while(value);while(n)*out++=tmp[--n];*out=0;return out;}
static W *controller_signed_number(W*out,int value){if(value<0){*out++='-';value=-value;}return controller_number(out,(U32)value);}
static U32 GetTickCount(void){return 1234;}
static H GetModuleHandleW(const W*s){return (H)1;}
static unsigned char packet[259];static int reads,lastslot,missing;
static const unsigned char *Get(int slot){reads++;lastslot=slot;return missing?0:packet;}
static void *oemexport(H h,const W*s){return Get;}
/* Read-only observer of original Media's queued protocol ring notifications.
 * Include after controller helpers. Never calls any OEM receive/decoder/send.
 * LibComm owns 80 slots (constructor10197C) of259 bytes; GetProtocol validates
 * slot and returns its pointer. Copy selected scalar fields during callback. */
typedef const unsigned char *(*OBSERVERGET)(int);
static OBSERVERGET observer_get;
static int observer_radio_valid,observer_volume_valid,observer_mute_valid,observer_basic;
static int observer_band,observer_frequency,observer_seeking,observer_volume,observer_mute;
static U32 observer_radio_at,observer_sound_at,observer_packets;
static int observer_logged,observer_logged_band,observer_logged_frequency,observer_logged_seek,observer_logged_volume,observer_logged_mute,observer_logged_basic;
static void observer_log(U32 op,U32 slot,U32 now){
 W text[180],*out;
 if(observer_logged&&observer_logged_band==observer_band&&observer_logged_frequency==observer_frequency&&observer_logged_seek==observer_seeking&&observer_logged_volume==observer_volume&&observer_logged_mute==observer_mute&&observer_logged_basic==observer_basic)return;
 observer_logged=1;observer_logged_band=observer_band;observer_logged_frequency=observer_frequency;observer_logged_seek=observer_seeking;observer_logged_volume=observer_volume;observer_logged_mute=observer_mute;observer_logged_basic=observer_basic;
 out=controller_copy(text,L("Status observer: read-only OEM B003 op="));out=controller_number(out,op);
 out=controller_copy(out,L(" slot="));out=controller_number(out,slot);
 out=controller_copy(out,L(" at="));out=controller_number(out,now);
 out=controller_copy(out,L(" band="));out=controller_signed_number(out,observer_radio_valid?observer_band:-1);
 out=controller_copy(out,L(" frequency="));out=controller_signed_number(out,observer_radio_valid?observer_frequency:-1);
 out=controller_copy(out,L(" seeking="));out=controller_signed_number(out,observer_radio_valid?observer_seeking:-1);
 out=controller_copy(out,L(" volume="));out=controller_signed_number(out,observer_volume_valid?observer_volume:-1);
 out=controller_copy(out,L(" mute="));controller_signed_number(out,observer_mute_valid?observer_mute:-1);logline(text);
}
static void controller_observer_init(void){
 observer_radio_valid=observer_volume_valid=observer_mute_valid=observer_basic=0;
 observer_radio_at=observer_sound_at=observer_packets=0;observer_logged=0;
 observer_band=observer_frequency=observer_seeking=observer_volume=observer_mute=-1;
}
static int observer_mute_decode(unsigned int raw,int *out){
 if(raw==1)*out=-1;else if(raw==0||raw==2)*out=-2;
 else if(raw==0x99)*out=-3;else return 0;return 1;
}
static void controller_observe(U32 message,U32 event){
 const unsigned char *p;unsigned int device,length,op,band,channel,half,freq;
 int decoded;U32 now;
 if(message!=0xb003||event>0xffffu||((event>>8)&255)>=80)return;
 device=event&255;
 if(!((device>=0x70&&device<=0x83)||device==0xd0))return;
 if(!observer_get)observer_get=(OBSERVERGET)oemexport(GetModuleHandleW(L("LibComm.dll")),L("lCommGetProtocol"));
 if(!observer_get)return;
 p=observer_get((int)((event>>8)&255));if(!p||p[0]!=device)return;
 length=p[1];if(length<1)return;op=p[2];now=GetTickCount();
 if(device!=0xd0){
  /* Native basic59 reads payload0..14. Reject truncated records, unsupported
     band families rather than invent state. Outer device may be a radio
     family address; native decoder selects the record by payload band. */
  if(op!=0x59||length<16)return;band=p[3];
  if(!(band==0x71||band==0x81||band==0x82))return;
  channel=p[4];half=(p[6]>>1)&1;
  freq=band==0x71?(53+channel)*10:(1750+channel*4+half)*5;
  if((band==0x71&&(freq<100||freq>3000))||(band!=0x71&&(freq<6500||freq>12000)))return;
  observer_band=(int)band;observer_frequency=(int)freq;
  observer_seeking=(p[5]>>4)==4||(p[5]>>4)==5;
  observer_radio_valid=1;observer_radio_at=now;
 }else if(op==0xb1&&length>=2){
  observer_volume=p[3]&63;observer_volume_valid=1;observer_sound_at=now;
  /* Native B1 also clears ordinary mute; only after an observed mute enum
     has established the prior state. Recognition mute-3 remains intact. */
  if(observer_mute_valid&&observer_mute>-3)observer_mute=-1;
 }else if(op==0xb2&&length>=2){
  if(!observer_mute_decode(p[3],&decoded))return;
  observer_mute=decoded;observer_mute_valid=1;observer_sound_at=now;
 }else if(op==0x59&&length>=13){
  if(p[3]<=63){observer_volume=p[3];observer_volume_valid=1;}
  if(observer_mute_decode(p[4],&decoded)){observer_mute=decoded;observer_mute_valid=1;}
  observer_basic=1;observer_sound_at=now;
 }else return;
 observer_packets++;observer_log(op,(event>>8)&255,now);
}
static void controller_observer_apply(void){
 /* Active source authority remains the original OEM getter. Old radio
    records may arrive while another source is active; never select radio
    from those records or retain a previous radio session on reentry. */
 if(controller_authority==1&&observer_radio_valid){
  controller_band=observer_band;controller_frequency=observer_frequency;
  controller_active_source=observer_band==0x71?0:1;
  controller_seek_active=observer_seeking;controller_seek_direction=-1;
 }else if(controller_authority!=1)observer_radio_valid=0;
 if(observer_volume_valid)controller_volume=observer_volume;
 if(observer_mute_valid)controller_mute=observer_mute;
 if(observer_basic)controller_basic_received=1;
}

void Init(void){controller_observer_init();reads=0;controller_band=controller_frequency=controller_volume=controller_mute=-1;controller_basic_received=0;controller_authority=1;}
void Observe(unsigned int m,unsigned int e){controller_observe(m,e);}
void Apply(void){controller_observer_apply();}

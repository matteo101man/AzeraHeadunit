#include "ams-fixture.h"
#include "firmware/main/ams_client.c"
#define CHECK(v) do{if(!(v))return __LINE__;if(fixture_failure)return 10000+fixture_failure;}while(0)
static uint8_t golden[AN_BYTES],golden_utf8[AN_BYTES];
static const struct ble_gatt_error ok={0,0},done={BLE_HS_EDONE,0},att_fail={0x0105,0};
static void Gap(uint8_t type,uint16_t conn,int status){struct ble_gap_event e;memset(&e,0,sizeof(e));e.type=type;
 if(type==BLE_GAP_EVENT_ENC_CHANGE){e.enc_change.status=status;e.enc_change.conn_handle=conn;}else{e.disconnect.reason=status;e.disconnect.conn.conn_handle=conn;}
 listener->fn(&e,listener->arg);}
static void Secure(uint16_t conn,bool enc,bool auth,bool bonded){fixture_conn=conn;memset(&fixture_desc,0,sizeof(fixture_desc));
 fixture_desc.sec_state.encrypted=enc;fixture_desc.sec_state.authenticated=auth;fixture_desc.sec_state.bonded=bonded;Gap(BLE_GAP_EVENT_ENC_CHANGE,conn,0);}
static void Notify(uint16_t conn,uint16_t handle,uint8_t entity,uint8_t attr,uint8_t flags,const void *v,unsigned n){
 static struct os_mbuf m;struct ble_gap_event e;memset(&e,0,sizeof(e));m.data[0]=entity;m.data[1]=attr;m.data[2]=flags;memcpy(m.data+3,v,n);m.len=(uint16_t)(n+3);
 e.type=BLE_GAP_EVENT_NOTIFY_RX;e.notify_rx.conn_handle=conn;e.notify_rx.attr_handle=handle;e.notify_rx.om=&m;listener->fn(&e,listener->arg);}
static void Text(uint16_t conn,uint8_t entity,uint8_t attr,const char *s){Notify(conn,0x25,entity,attr,0,s,(unsigned)strlen(s));}
static bool Valid(const uint8_t *p){return !memcmp(p,"AZNP",4)&&p[4]==1&&ab_u32(p+188)==ab_crc(p,188);}
static uint32_t Gen(void){uint8_t p[AN_BYTES];ams_client_snapshot(p);return ab_u32(p+8);}
static struct ble_gatt_chr Chr(uint16_t def,const ble_uuid128_t *u,uint8_t props){struct ble_gatt_chr c;memset(&c,0,sizeof(c));c.def_handle=def;c.val_handle=(uint16_t)(def+1);c.properties=props;c.uuid.u128=*u;return c;}
/* Drive discovery to the subscribed state on conn. */
static unsigned Discover(uint16_t conn){static const ble_uuid128_t remote=BLE_UUID128_INIT(0xc2,0x51,0xca,0xf7,0x56,0x0e,0xdf,0xb8,0x8a,0x4a,0xb1,0x57,0xd8,0x81,0x3c,0x9b);
 static const ble_uuid128_t attribute=BLE_UUID128_INIT(0xd7,0xd5,0xbb,0x70,0xa8,0xa3,0xab,0xa6,0xd8,0x46,0xab,0x23,0x8c,0xf3,0xb2,0xc6);
 struct ble_gatt_svc s;struct ble_gatt_chr c;struct ble_gatt_dsc d;unsigned w=write_calls;
 memset(&s,0,sizeof(s));s.start_handle=0x20;s.end_handle=0x30;
 if(svc_cb(conn,&ok,&s,0)||svc_cb(conn,&done,0,0))return 1;
 if(chr_calls<1||range_start!=0x20||range_end!=0x30)return 2;
 c=Chr(0x21,&remote,BLE_GATT_CHR_PROP_WRITE|BLE_GATT_CHR_PROP_NOTIFY);chr_cb(conn,&ok,&c,0);
 c=Chr(0x24,&ams_update_uuid,BLE_GATT_CHR_PROP_WRITE|BLE_GATT_CHR_PROP_NOTIFY);chr_cb(conn,&ok,&c,0);
 c=Chr(0x27,&attribute,BLE_GATT_CHR_PROP_WRITE);chr_cb(conn,&ok,&c,0);chr_cb(conn,&done,0,0);
 if(range_start!=0x25||range_end!=0x26)return 3;
 memset(&d,0,sizeof(d));d.handle=0x26;d.uuid.u16.u.type=BLE_UUID_TYPE_16;d.uuid.u16.value=0x2902;dsc_cb(conn,&ok,0x25,&d,0);dsc_cb(conn,&done,0x25,0,0);
 if(write_calls!=w+1||write_handle!=0x26||write_len!=2||write_value[0]!=1||write_value[1])return 4;
 write_cb(conn,&ok,0,0);
 if(write_calls!=w+2||write_handle!=0x25||write_len!=4||memcmp(write_value,"\x02\x00\x02\x03",4))return 5;
 write_cb(conn,&ok,0,0);
 if(write_calls!=w+3||write_handle!=0x25||write_len!=2||memcmp(write_value,"\x00\x01",2))return 6;
 Text(conn,AMS_TRACK,AMS_TRACK_TITLE,"Early");    /* may arrive before the last write response */
 write_cb(conn,&ok,0,0);
 return write_calls==w+3&&ams_step==AMS_READY?0:7;}
__declspec(dllexport) void Golden(uint8_t *out,unsigned which){memcpy(out,which?golden_utf8:golden,AN_BYTES);}
__declspec(dllexport) unsigned Run(void){uint8_t p[AN_BYTES];char long_title[120];uint32_t g;unsigned i;
 /* init: published empty mailbox; listener registered from the host queue after sync */
 CHECK(ams_client_init());ams_client_snapshot(p);CHECK(Valid(p)&&p[5]==0&&p[6]==AN_UNKNOWN&&ab_u32(p+8)==1&&!p[28]&&!p[29]);
 synced_after=3;task_fn(0);CHECK(delays==3&&deletes==1&&fixture_eventq.pending&&!listener);
 fixture_eventq.pending->fn(fixture_eventq.pending);CHECK(listener&&registers==1);
 /* encryption without bonding/authentication starts nothing */
 Secure(3,true,false,true);Secure(3,true,true,false);Secure(3,false,true,true);fixture_conn=3;Gap(BLE_GAP_EVENT_ENC_CHANGE,3,5);CHECK(!svc_calls);
 Secure(3,true,true,true);CHECK(svc_calls==1&&gatt_conn==3&&!memcmp(svc_uuid.value,ams_service_uuid.value,16)&&svc_uuid.value[15]==0x89&&svc_uuid.value[0]==0xdc);
 Secure(3,true,true,true);CHECK(svc_calls==1);
 i=Discover(3);CHECK(!i);ams_client_snapshot(p);CHECK(Valid(p)&&(p[5]&(AN_SUBSCRIBED|AN_TRACK))==(AN_SUBSCRIBED|AN_TRACK)&&p[28]==5&&!memcmp(p+32,"Early",5));
 /* track and player attributes */
 Text(3,AMS_TRACK,AMS_TRACK_TITLE,"Bohemian Rhapsody");Text(3,AMS_TRACK,AMS_TRACK_ARTIST,"Queen");Text(3,AMS_TRACK,AMS_TRACK_DURATION,"354.947");
 now_us=5000000;Text(3,AMS_PLAYER,AMS_PLAYER_PLAYBACK_INFO,"1,1.000,12.5");now_us=7250000;
 ams_client_snapshot(golden);CHECK(Valid(golden)&&golden[5]==(AN_SUBSCRIBED|AN_TRACK|AN_PLAYER)&&golden[6]==AN_PLAYING);
 CHECK(ab_u32(golden+12)==354947&&ab_u32(golden+16)==12500&&ab_u32(golden+20)==1000&&ab_u32(golden+24)==2250);
 CHECK(golden[28]==17&&!memcmp(golden+32,"Bohemian Rhapsody",17)&&golden[32+17]==0&&golden[29]==5&&!memcmp(golden+112,"Queen",5));
 /* each accepted update advances the generation; rejected ones do not */
 g=Gen();Text(3,AMS_PLAYER,AMS_PLAYER_PLAYBACK_INFO,"x,1,2");Text(3,AMS_PLAYER,AMS_PLAYER_PLAYBACK_INFO,"1,1");Text(3,AMS_PLAYER,AMS_PLAYER_PLAYBACK_INFO,"1,1,2,3");
 Text(3,AMS_TRACK,AMS_TRACK_DURATION,"abc");Text(3,AMS_TRACK,AMS_TRACK_DURATION,"12.5s");Text(3,AMS_TRACK,1,"Album");Text(3,AMS_QUEUE,0,"1");
 Notify(3,0x25,AMS_TRACK,AMS_TRACK_TITLE,0,"",0);g++;CHECK(Gen()==g);
 Notify(3,0x25,AMS_TRACK,AMS_TRACK_TITLE,0,0,0);Text(3,AMS_TRACK,AMS_TRACK_TITLE,"Bohemian Rhapsody");g+=2;
 Text(4,AMS_TRACK,AMS_TRACK_TITLE,"other link");Notify(3,0x22,AMS_TRACK,AMS_TRACK_TITLE,0,"wrong handle",12);
 {static struct os_mbuf m;struct ble_gap_event e;memset(&e,0,sizeof(e));m.len=2;e.type=BLE_GAP_EVENT_NOTIFY_RX;e.notify_rx.conn_handle=3;e.notify_rx.attr_handle=0x25;e.notify_rx.om=&m;listener->fn(&e,0);}
 CHECK(Gen()==g);
 Text(3,AMS_PLAYER,AMS_PLAYER_PLAYBACK_INFO,"2,-1.0,30.25");ams_client_snapshot(p);CHECK(p[6]==AN_REWINDING&&(int32_t)ab_u32(p+20)==-1000&&ab_u32(p+16)==30250&&ab_u32(p+24)==0);
 Text(3,AMS_PLAYER,AMS_PLAYER_PLAYBACK_INFO,"7,0.0,-4");ams_client_snapshot(p);CHECK(p[6]==AN_UNKNOWN&&(p[5]&AN_PLAYER)&&!ab_u32(p+16));
 Text(3,AMS_PLAYER,AMS_PLAYER_PLAYBACK_INFO,"");ams_client_snapshot(p);CHECK(!(p[5]&AN_PLAYER)&&p[6]==AN_UNKNOWN&&!ab_u32(p+16)&&!ab_u32(p+20)&&!ab_u32(p+24));
 Text(3,AMS_TRACK,AMS_TRACK_DURATION,"");ams_client_snapshot(p);CHECK(!ab_u32(p+12));
 Text(3,AMS_TRACK,AMS_TRACK_DURATION,"99999999999.9");ams_client_snapshot(p);CHECK(ab_u32(p+12)==0xffffffffu);
 /* text limits: mailbox truncation at UTF-8 boundaries; iPhone truncation flag kept; control bytes blanked */
 memset(long_title,'t',sizeof(long_title));Notify(3,0x25,AMS_TRACK,AMS_TRACK_TITLE,0,long_title,sizeof(long_title));
 ams_client_snapshot(p);CHECK(p[28]==80&&(p[5]&AN_TITLE_CUT)&&p[111]=='t');
 memset(long_title,'a',79);long_title[79]=(char)0xc3;long_title[80]=(char)0xa9;long_title[81]='z';
 Notify(3,0x25,AMS_TRACK,AMS_TRACK_TITLE,0,long_title,82);ams_client_snapshot(p);CHECK(p[28]==79&&(p[5]&AN_TITLE_CUT)&&!p[32+79]);
 Notify(3,0x25,AMS_TRACK,AMS_TRACK_ARTIST,AMS_FLAG_TRUNCATED,"Sigur R\xc3\xb3s \xe2\x82",13);ams_client_snapshot(p);CHECK(p[29]==11&&(p[5]&AN_ARTIST_CUT)&&!memcmp(p+112,"Sigur R\xc3\xb3s ",11));
 Text(3,AMS_TRACK,AMS_TRACK_ARTIST,"Bj\xc3\xb6rk\tLive\x7f");ams_client_snapshot(p);CHECK(p[29]==12&&!(p[5]&AN_ARTIST_CUT)&&!memcmp(p+112,"Bj\xc3\xb6rk Live ",12));
 Text(3,AMS_TRACK,AMS_TRACK_TITLE,"Ag\xc3\xa6tis byrjun");ams_client_snapshot(golden_utf8);CHECK(Valid(golden_utf8));
 /* disconnect clears the mailbox but keeps the generation moving */
 g=Gen();Gap(BLE_GAP_EVENT_DISCONNECT,4,0x13);CHECK(Gen()==g);
 Gap(BLE_GAP_EVENT_DISCONNECT,3,0x13);ams_client_snapshot(p);CHECK(Valid(p)&&!p[5]&&p[6]==AN_UNKNOWN&&!p[28]&&!p[29]&&!ab_u32(p+12)&&ab_u32(p+8)>g);
 Text(3,AMS_TRACK,AMS_TRACK_TITLE,"stale");ams_client_snapshot(p);CHECK(!p[28]);
 /* one attempt per secure link: missing service and write errors stop without retries */
 Secure(7,true,true,true);CHECK(svc_calls==2&&gatt_conn==7);svc_cb(7,&done,0,0);CHECK(ams_step==AMS_FAILED&&chr_calls==1);
 Secure(7,true,true,true);CHECK(svc_calls==2);Gap(BLE_GAP_EVENT_DISCONNECT,7,0x13);
 Secure(8,true,true,true);CHECK(svc_calls==3);i=write_calls;
 {struct ble_gatt_svc s;memset(&s,0,sizeof(s));s.start_handle=0x20;s.end_handle=0x30;svc_cb(8,&ok,&s,0);svc_cb(8,&done,0,0);
  struct ble_gatt_chr c=Chr(0x24,&ams_update_uuid,BLE_GATT_CHR_PROP_NOTIFY);chr_cb(8,&ok,&c,0);chr_cb(8,&done,0,0);
  struct ble_gatt_dsc d;memset(&d,0,sizeof(d));d.handle=0x26;d.uuid.u16.u.type=BLE_UUID_TYPE_16;d.uuid.u16.value=0x2902;dsc_cb(8,&ok,0x25,&d,0);dsc_cb(8,&done,0x25,0,0);}
 CHECK(write_calls==i+1&&range_start==0x25&&range_end==0x30);write_cb(8,&att_fail,0,0);CHECK(ams_step==AMS_FAILED&&write_calls==i+1);
 Text(8,AMS_TRACK,AMS_TRACK_TITLE,"ignored");ams_client_snapshot(p);CHECK(!(p[5]&AN_SUBSCRIBED)&&!p[28]);
 Gap(BLE_GAP_EVENT_DISCONNECT,8,0x13);Secure(9,true,true,true);svc_cb(9,&done,0,0);Gap(BLE_GAP_EVENT_DISCONNECT,9,0x13);
 /* a service without a notifying Entity Update or CCCD fails cleanly */
 Secure(10,true,true,true);{struct ble_gatt_svc s;memset(&s,0,sizeof(s));s.start_handle=0x40;s.end_handle=0x48;svc_cb(10,&ok,&s,0);svc_cb(10,&done,0,0);
  struct ble_gatt_chr c=Chr(0x41,&ams_update_uuid,BLE_GATT_CHR_PROP_WRITE);chr_cb(10,&ok,&c,0);chr_cb(10,&done,0,0);}
 CHECK(ams_step==AMS_FAILED);i=dsc_calls;g=write_calls;Gap(BLE_GAP_EVENT_DISCONNECT,10,0x13);
 Secure(11,true,true,true);{struct ble_gatt_svc s;memset(&s,0,sizeof(s));s.start_handle=0x40;s.end_handle=0x48;svc_cb(11,&ok,&s,0);svc_cb(11,&done,0,0);
  struct ble_gatt_chr c=Chr(0x41,&ams_update_uuid,BLE_GATT_CHR_PROP_NOTIFY);chr_cb(11,&ok,&c,0);chr_cb(11,&done,0,0);dsc_cb(11,&done,0x42,0,0);}
 CHECK(dsc_calls==i+1&&ams_step==AMS_FAILED&&write_calls==g);
 CHECK(!critical_depth);
 return fixture_failure?10000+fixture_failure:0;
}

#ifndef AZERA_WIFI_CONTROL_H
#define AZERA_WIFI_CONTROL_H
#include "bridge_protocol.h"
/* Separate opt-in vendor service; existing BLE framing and USB identity stay v1. */
#define AW_STATUS 0x44
#define AW_COMMAND 0x45
#define AW_AP 0x46
#define AW_COMMAND_BYTES 112
#define AW_STATUS_BYTES 32
#define AW_AP_BYTES 48
#define AW_MAX_AP 8
#define AW_SCAN 1
#define AW_JOIN 2
#define AW_OFF 3
#define AW_DISABLED 0
#define AW_IDLE 1
#define AW_SCANNING 2
#define AW_CONNECTING 3
#define AW_ONLINE 4
#define AW_FAILED 5
/* Fixed wire layout, no native structs or unaligned accesses. Passwords are
   printable WPA passphrases, 8..63 bytes. Open networks are deliberately absent. */
static int aw_valid_command(const uint8_t *p,unsigned n) {
    unsigned i,ssid,pass;
    if(n!=AW_COMMAND_BYTES||p[0]!='A'||p[1]!='Z'||p[2]!='W'||p[3]!='C'||p[4]!=1)return 0;
    if(p[5]<AW_SCAN||p[5]>AW_OFF||!ab_u32(p+8))return 0;
    if(ab_u32(p+108)!=ab_crc(p,108))return 0;
    ssid=p[6];pass=p[7];
    if(p[5]==AW_JOIN) {
        if(!ssid||ssid>32||pass<8||pass>63)return 0;
        for(i=0;i<ssid;i++)if(!p[12+i])return 0;
        for(i=0;i<pass;i++)if(p[44+i]<32||p[44+i]>126)return 0;
    } else if(ssid||pass)return 0;
    for(i=ssid;i<32;i++)if(p[12+i])return 0;
    for(i=pass;i<64;i++)if(p[44+i])return 0;
    return 1;
}
static int aw_valid_status(const uint8_t *p,unsigned n) {
    return n==AW_STATUS_BYTES&&p[0]=='A'&&p[1]=='Z'&&p[2]=='W'&&p[3]=='S'&&p[4]==1&&
        p[5]<=AW_FAILED&&p[6]<=AW_MAX_AP&&p[7]<=1&&!p[10]&&!p[11]&&ab_u32(p+28)==ab_crc(p,28);
}
static int aw_valid_ap(const uint8_t *p,unsigned n) {
    unsigned i;
    if(n!=AW_AP_BYTES||p[0]!='A'||p[1]!='Z'||p[2]!='W'||p[3]!='A'||p[4]!=1||p[8]>32||
       p[9]||p[10]||p[11]||ab_u32(p+44)!=ab_crc(p,44))return 0;
    for(i=p[8];i<32;i++)if(p[12+i])return 0;
    return 1;
}
#endif

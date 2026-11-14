/* Private native CE IPv6 client, using production NCM mailbox transport. */
#include "ce-ip6-net.c"
static CP_CE_IP6_NET ip6_client;static CPNH ip6_mapping,ip6_mutex,ip6_event;static CP_NET_SHARED*ip6_mail;
static uint32_t usb_stats[32]={0x36555a41,1};
static int usb_ipv6_begin(uint32_t(*random)(void)){uint32_t r;
 ip6_mapping=CreateFileMappingW((CPNH)0xffffffffu,0,4,0,sizeof(CP_NET_SHARED),CPN_MAP);if(!ip6_mapping||GetLastError()==183)return 0;
 ip6_mail=MapViewOfFile(ip6_mapping,2,0,0,sizeof(CP_NET_SHARED));ip6_mutex=CreateMutexW(0,0,CPN_LOCK);ip6_event=CreateEventW(0,0,0,CPN_EVENT);if(!ip6_mail||!ip6_mutex||!ip6_event)return 0;
 cpn_zero(ip6_mail,sizeof(*ip6_mail));ip6_mail->magic=CPN_MAGIC;ip6_mail->size=sizeof(*ip6_mail);ip6_mail->version=1;ip6_mail->epoch=1;
 usb_stats[2]=usb_network_begin(ip6_mail);if(!usb_stats[2])return 0;
 r=cp_ce_ip6_net_bind(&ip6_client,ip6_mail,ip6_mutex,1,random);usb_stats[3]=r==0;if(r)return 0;
 r=cp_ce_ip6_net_step(&ip6_client,GetTickCount());return (r==CP_IP6_OK||r==CP_IP6_WAIT)&&ip6_client.active;
}
static int usb_ipv6_pump(void){uint32_t r=cp_ce_ip6_net_step(&ip6_client,GetTickCount());
 tx=ip6_client.tx_frames;rx=ip6_client.rx_frames;Sleep(2);return r==CP_IP6_OK||r==CP_IP6_WAIT;}
static int usb_ipv6_cycle(void){uint32_t start;
 if(!usb_command(2,6))return 0;start=GetTickCount();while(ip6_client.active&&GetTickCount()-start<5000)if(!usb_ipv6_pump())return 0;
 usb_stats[4]=!ip6_client.active;if(!usb_stats[4]||!usb_command(3,8))return 0;
 start=GetTickCount();while(!ip6_client.active&&GetTickCount()-start<5000)if(!usb_ipv6_pump())return 0;
 usb_stats[5]=ip6_client.active&&ip6_client.generation==2;return usb_stats[5];
}
static void usb_ipv6_end(void){usb_stats[6]=ip6_client.generation;usb_stats[7]=ip6_client.tx_frames;usb_stats[8]=ip6_client.rx_frames;usb_stats[9]=ip6_client.error;
 cp_ce_ip6_net_stop(&ip6_client);usb_stats[10]=!ip6_client.active;usb_network_end(usb_stats);
 if(ip6_mail){usb_stats[11]=ip6_mail->mac[0]==2&&ip6_mail->mac[1]==0xa0&&ip6_mail->mac[2]==0xb0&&ip6_mail->mac[3]==0xc0&&ip6_mail->mac[4]==0xd0&&ip6_mail->mac[5]==0xe0;UnmapViewOfFile(ip6_mail);ip6_mail=0;}
 if(ip6_mapping)CloseHandle(ip6_mapping);if(ip6_mutex)CloseHandle(ip6_mutex);if(ip6_event)CloseHandle(ip6_event);
 write(NW("\\DiskB\\ip6-usb-info.bin"),usb_stats,sizeof usb_stats);
}

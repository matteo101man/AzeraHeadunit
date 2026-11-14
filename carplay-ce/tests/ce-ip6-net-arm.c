/* Transport ownership fixtures around unchanged production IPv6 mailbox code. */
#include "ce-ip6-net.c"
static CP_NET_SHARED shared;static CP_CE_IP6_NET client;
static uint32_t lock_result,releases,starts,stops,ticks,inputs,outputs,in_wait,out_left,output_id;
static uint8_t frame[1516],out[1516];
uint32_t WaitForSingleObject(CPNH h,uint32_t timeout){(void)h;(void)timeout;return lock_result;}
int ReleaseMutex(CPNH h){(void)h;releases++;return 1;}
uint32_t cp_ip6_start(const uint8_t*mac,uint32_t now,uint32_t(*random)(void)){(void)mac;(void)now;(void)random;starts++;return 0;}
void cp_ip6_stop(void){stops++;}
void cp_ip6_tick(uint32_t now){(void)now;ticks++;}
uint32_t cp_ip6_input(const uint8_t*data,uint32_t n){inputs++;if(n!=18||data[0]!=77)return CP_IP6_INVALID;return in_wait?CP_IP6_WAIT:CP_IP6_OK;}
uint32_t cp_ip6_output(uint8_t*data,uint32_t cap,uint32_t*n){outputs++;*n=0;if(!out_left)return CP_IP6_WAIT;if(cap<18)return CP_IP6_LIMIT;
 cpn_zero(data,18);data[0]=(uint8_t)output_id++;data[12]=0x86;data[13]=0xdd;*n=18;out_left--;return CP_IP6_OK;}
static uint32_t entropy(void){return 123;}
static void seed(void){cpn_zero(&shared,sizeof shared);cpn_zero(&client,sizeof client);lock_result=releases=starts=stops=ticks=inputs=outputs=in_wait=out_left=output_id=0;
 shared.magic=CPN_MAGIC;shared.size=sizeof shared;shared.version=1;shared.epoch=23;shared.online=1;shared.heartbeat=10000;shared.mac[0]=2;shared.mac[5]=3;
 cpn_zero(frame,sizeof frame);frame[0]=77;frame[12]=0x86;frame[13]=0xdd;}
static uint32_t bind(void){return cp_ce_ip6_net_bind(&client,&shared,(CPNH)11,23,entropy);}
uint32_t Run(void){uint32_t bits=0,i,r,before;
 seed();if(!bind())bits|=1;out_left=16;r=cp_ce_ip6_net_step(&client,10000);
 if(!r&&client.active&&client.generation==1&&starts==1&&ticks==1)bits|=2;
 before=outputs;out_left=2;if(cp_ce_ip6_net_step(&client,10000)==CP_IP6_WAIT&&outputs==before&&shared.tx.write==16)bits|=4;
 for(i=0;i<16;i++)if(cpn_get(&shared.tx,out)!=18||out[0]!=i)break;
 if(i==16&&!cp_ce_ip6_net_step(&client,10000)&&client.tx_frames==18&&shared.tx.write==18)bits|=8;
 cpn_put(&shared.rx,frame,18);in_wait=1;
 if(cp_ce_ip6_net_step(&client,10000)==CP_IP6_WAIT&&client.rx_pending==18&&shared.rx.read==1&&inputs==1)bits|=16;
 in_wait=0;if(!cp_ce_ip6_net_step(&client,10000)&&!client.rx_pending&&client.rx_frames==1&&inputs==2)bits|=32;
 cpn_put(&shared.rx,frame,18);shared.online=0;
 if(cp_ce_ip6_net_step(&client,10000)==CP_IP6_WAIT&&!client.active&&stops==1&&shared.tx.read==shared.tx.write&&shared.rx.read==shared.rx.write)bits|=64;
 shared.online=1;if(!cp_ce_ip6_net_step(&client,10000)&&client.active&&client.generation==2&&starts==2)bits|=128;
 if(cp_ce_ip6_net_step(&client,13001)==CP_IP6_WAIT&&!client.active&&shared.online==1&&stops==2)bits|=256;
 shared.heartbeat=13001;if(!cp_ce_ip6_net_step(&client,13001)&&client.active&&client.generation==3)bits|=512;
 shared.epoch++;if(cp_ce_ip6_net_step(&client,13001)==CP_IP6_INVALID&&!client.active&&stops==3)bits|=1024;
 seed();bind();cp_ce_ip6_net_step(&client,10000);shared.mac[5]++;if(cp_ce_ip6_net_step(&client,10000)==CP_IP6_INVALID&&!client.active)bits|=2048;
 seed();lock_result=258;if(bind()==CP_IP6_WAIT&&!client.shared&&!client.mutex){lock_result=0;if(!bind())bits|=4096;}
 cp_ce_ip6_net_step(&client,10000);lock_result=128;before=releases;if(cp_ce_ip6_net_step(&client,10000)==CP_IP6_ERROR&&releases==before+1){cp_ce_ip6_net_stop(&client);if(!client.active)bits|=8192;}
 seed();shared.magic=0;if(bind()==CP_IP6_INVALID&&!client.active&&!starts)bits|=16384;
 seed();shared.online=0;bind();if(cp_ce_ip6_net_step(&client,10000)==CP_IP6_WAIT&&!starts&&!client.active)bits|=32768;
 seed();bind();frame[12]=8;frame[13]=0;cpn_put(&shared.rx,frame,18);if(!cp_ce_ip6_net_step(&client,10000)&&!inputs&&!client.rx_frames&&!client.rx_pending)bits|=65536;
 cp_ce_ip6_net_stop(&client);if(!client.active&&shared.online&&stops==1)bits|=131072;
 if(!client.shared&&!client.mutex&&cp_ce_ip6_net_step(&client,10000)==CP_IP6_INVALID)bits|=262144;
 return bits;
}

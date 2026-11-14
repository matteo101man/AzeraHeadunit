#include "ce_abi.h"
#include "mailbox.h"
extern int MultiByteToWideChar(unsigned,DWORD,const char*,int,WCHAR*,int);
static ABAssembler assembler;
static WCHAR last[220];
static void append(WCHAR *out,unsigned *n,LPCWSTR s) {while(*s&&*n<950)out[(*n)++]=*s++;out[*n]=0;}
static void number(WCHAR *out,unsigned *n,DWORD v) {
    WCHAR tmp[12];unsigned k=0;do{tmp[k++]=(WCHAR)('0'+v%10);v/=10;}while(v&&k<12);
    while(k&&*n<950)out[(*n)++]=tmp[--k];out[*n]=0;
}
static int send(ABMailbox *m,unsigned type,const char *text,unsigned len) {
    unsigned off=0,n,flags,count=(len+7)/8;uint16_t seq;uint8_t f[20];
    if(!count)count=1;if(len>AB_MESSAGE||m->state!=AB_READY||m->to_phone.count+count>AB_QUEUE)return 0;
    seq=m->to_phone.has_last?(uint16_t)(ab_u16(m->to_phone.last+4)+1):1;
    do{n=len-off;if(n>8)n=8;flags=(off?0:AB_START)|((off+n==len)?AB_END:0);
       ab_encode(f,type,seq++,flags,(const uint8_t*)text+off,n);
       if(!ab_push(&m->to_phone,f))return 0;off+=n;
    }while(off<len);return 1;
}
void BridgeDiagnosticEntry(void) {
    HANDLE mutex=CreateMutexW(0,0,AB_LOCK_NAME),map;
    ABMailbox *m;uint8_t f[20];DWORD gen=0,epoch=0,r;unsigned n;WCHAR text[960];int choice,complete;
    if(!mutex){MessageBoxW(0,W("Cannot create bridge mutex."),W("Azera bridge lab"),0);ExitThread(1);}
    map=CreateFileMappingW((HANDLE)0xffffffffu,0,4,0,sizeof(ABMailbox),AB_MAIL_NAME);
    m=map?(ABMailbox*)MapViewOfFile(map,2,0,0,sizeof(ABMailbox)):0;
    if(!m){MessageBoxW(0,W("Cannot map bridge status."),W("Azera bridge lab"),0);CloseHandle(mutex);ExitThread(1);}
    for(;;) {
        n=0;text[0]=0;r=WaitForSingleObject(mutex,100);
        if(r==0||r==0x80) {
            if(m->magic!=AB_MAIL_MAGIC||m->size!=sizeof(*m))append(text,&n,W("Driver not attached.\n"));
            else {
                if(gen!=m->generation||epoch!=m->phone_epoch){gen=m->generation;epoch=m->phone_epoch;ab_zero(&assembler,sizeof(assembler));last[0]=0;}
                append(text,&n,W("State: "));
                append(text,&n,m->state==AB_READY?W("Phone connected"):m->state==AB_NO_PHONE?W("USB bridge found; phone not paired/connected"):m->state==AB_PROBING?W("Checking USB identity"):m->state==AB_FAULT?W("Transport fault"):W("Disconnected"));
                append(text,&n,W("\nError: "));number(text,&n,m->last_error);
                append(text,&n,W("  Heartbeat age (ms): "));number(text,&n,GetTickCount()-m->heartbeat);
                while(ab_peek(&m->from_phone,f)) {
                    ab_ack(&m->from_phone,ab_u16(f+4));complete=ab_assemble(&assembler,f);
                    if(complete==1){
                        int chars=MultiByteToWideChar(65001,0,(const char*)assembler.bytes,(int)assembler.used,last,219);
                        last[chars>0?chars:0]=0;
                        if(assembler.kind==AB_PING)send(m,AB_PONG,(const char*)assembler.bytes,assembler.used);
                    }
                }
                append(text,&n,W("\nLast complete message: "));append(text,&n,last);
            }
            ReleaseMutex(mutex);
        } else append(text,&n,W("Driver busy; retry shortly."));
        append(text,&n,W("\n\nYES: send test ping\nNO: refresh\nCANCEL: close\nPrototype: no vehicle commands."));
        choice=MessageBoxW(0,text,W("Azera phone bridge lab"),3);
        if(choice==2)break;
        if(choice==6){r=WaitForSingleObject(mutex,100);if(r==0||r==0x80){
            if(m->magic==AB_MAIL_MAGIC&&m->size==sizeof(*m)&&GetTickCount()-m->heartbeat<2000)send(m,AB_PING,"Hello from Azera",16);
            ReleaseMutex(mutex);
        }}
    }
    UnmapViewOfFile(m);CloseHandle(map);CloseHandle(mutex);ExitThread(0);
}

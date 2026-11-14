/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "host-config.h"
extern void*CreateEventW(void*,int,int,const uint16_t*);extern uint32_t GetLastError(void);extern int EventModify(void*,uint32_t);extern int CloseHandle(void*);extern void Sleep(uint32_t);extern void ExitThread(uint32_t);
void CollectorEntry(void){void*event=CreateEventW(0,1,0,CP_HOST_STOP);uint32_t existed=GetLastError(),result=5;if(event){if(existed==183)result=EventModify(event,3)?0:5;while(!CloseHandle(event))Sleep(20);}ExitThread(result);}

/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "screen-control.h"
uint32_t cp_screen_control_valid(const CP_SCREEN_CONTROL_SHARED*m,uint32_t now){uint32_t i;
 if(!m||m->magic!=CP_SCREEN_CONTROL_MAGIC||m->version!=1||m->bytes!=sizeof(*m)||!m->session||!m->epoch||!m->generation||m->ready>1||m->known>1||m->entity>2||m->permanent>2||m->last_result>CP_SC_PENDING||m->last_operation>CP_SC_RETURN||now-m->heartbeat>=3000)return 0;
 if((!m->known&&(m->entity||m->permanent||m->resource_revision))||(m->known&&!m->resource_revision))return 0;
 for(i=0;i<9;i++)if(m->reserved[i])return 0;return 1;
}
uint32_t cp_screen_control_submit(CP_SCREEN_CONTROL_SHARED*m,uint32_t session,uint32_t epoch,uint32_t generation,uint32_t sequence,uint32_t operation,uint32_t now){
 if(!cp_screen_control_valid(m,now)||m->session!=session||m->epoch!=epoch||m->generation!=generation)return CP_SC_STALE;
 if(!m->ready)return CP_SC_STALE;if(operation!=CP_SC_BORROW&&operation!=CP_SC_RETURN)return CP_SC_INVALID;
 if(m->last_sequence==0xffffffffu)return CP_SC_LIMIT;if(!sequence||sequence<=m->last_sequence)return CP_SC_STALE;
 if(m->command_sequence||m->last_result==CP_SC_PENDING)return CP_SC_WAIT;
 m->command_operation=operation;m->command_session=session;m->command_epoch=epoch;m->command_generation=generation;m->command_at=now;m->command_sequence=sequence;return CP_SC_OK;
}

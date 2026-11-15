/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "screen-control-owner.h"
static int sc_identity(const CP_SCREEN_CONTROL_OWNER*c,uint32_t s,uint32_t e,uint32_t g){return c&&c->active&&s==c->session&&e==c->epoch&&g==c->generation;}
void cp_screen_control_stop(CP_SCREEN_CONTROL_OWNER*c){if(c)cp_crypto_wipe(c,sizeof(*c));}
uint32_t cp_screen_control_refresh(CP_SCREEN_CONTROL_OWNER*c){CP_SCREEN_RESOURCE*r;if(!c||!c->active||!(r=c->resource))return CP_SC_STALE;
 (void)cp_screen_resource_allowed(r);c->ready=r->active&&r->epoch==c->epoch&&r->generation==c->generation;
 if(!c->ready){c->known=c->entity=c->permanent=c->resource_revision=0;if(c->last_result==CP_SC_PENDING)c->last_result=CP_SC_STALE;return CP_SC_STALE;}
 c->known=r->known;c->entity=r->entity;c->permanent=r->permanent;c->resource_revision=r->revision;return 0;
}
uint32_t cp_screen_control_begin(CP_SCREEN_CONTROL_OWNER*c,CP_SCREEN_RESOURCE*r,uint32_t session){if(!c||!r||!session||c->active||c->resource)return CP_SC_INVALID;
 (void)cp_screen_resource_allowed(r);if(!r->active)return CP_SC_STALE;c->resource=r;c->session=session;c->epoch=r->epoch;c->generation=r->generation;c->active=1;return cp_screen_control_refresh(c);
}
uint32_t cp_screen_control_publish(const CP_SCREEN_CONTROL_OWNER*c,CP_SCREEN_CONTROL_SHARED*m,uint32_t now){uint32_t i;if(!c||!m||!c->active)return CP_SC_STALE;
 if(m->magic){if(m->magic!=CP_SCREEN_CONTROL_MAGIC||m->version!=1||m->bytes!=sizeof(*m)||!sc_identity(c,m->session,m->epoch,m->generation))return CP_SC_STALE;}else for(i=0;i<sizeof(*m);i++)if(((const uint8_t*)m)[i])return CP_SC_INVALID;
 m->magic=CP_SCREEN_CONTROL_MAGIC;m->version=1;m->bytes=sizeof(*m);m->session=c->session;m->epoch=c->epoch;m->generation=c->generation;m->heartbeat=now;m->ready=c->ready;m->known=c->known;m->entity=c->entity;m->permanent=c->permanent;m->resource_revision=c->resource_revision;m->last_sequence=c->last_sequence;m->last_result=c->last_result;m->last_cseq=c->last_cseq;m->last_status=c->last_status;m->last_operation=c->last_operation;return 0;
}
uint32_t cp_screen_control_take(const CP_SCREEN_CONTROL_OWNER*c,const CP_SCREEN_CONTROL_SHARED*m,CP_SCREEN_CONTROL_WORK*w,uint32_t now){if(w)cp_crypto_wipe(w,sizeof(*w));if(!c||!m||!w)return CP_SC_INVALID;
 if(!cp_screen_control_valid(m,now)||!sc_identity(c,m->session,m->epoch,m->generation)||!c->ready)return CP_SC_STALE;
 if(!m->command_sequence||c->last_result==CP_SC_PENDING)return CP_SC_WAIT;
 w->sequence=m->command_sequence;w->operation=m->command_operation;w->session=m->command_session;w->epoch=m->command_epoch;w->generation=m->command_generation;w->at=m->command_at;return 0;
}
uint32_t cp_screen_control_apply(CP_SCREEN_CONTROL_OWNER*c,const CP_SCREEN_CONTROL_WORK*w,uint32_t now){uint32_t r,seq=0;
 if(!w||!sc_identity(c,w->session,w->epoch,w->generation)||!w->sequence||w->sequence<=c->last_sequence)return CP_SC_STALE;
 if(cp_screen_control_refresh(c))return CP_SC_STALE;if(c->last_result==CP_SC_PENDING)return CP_SC_WAIT;
 if(w->operation<CP_SC_BORROW||w->operation>CP_SC_UNTAKE)r=CP_SC_INVALID;
 else if(now-w->at>=1500)r=CP_SC_TIMEOUT;
 else{r=w->operation>=CP_SC_TAKE?cp_screen_permanent(c->resource,w->operation==CP_SC_TAKE,now,&seq):cp_screen_transfer(c->resource,w->operation==CP_SC_BORROW,"AzeraNativeUI",now,&seq);if(r==CP_EVENT_WAIT)return CP_SC_WAIT;if(r==CP_EVENT_OK)r=CP_SC_PENDING;else if(r==CP_EVENT_LIMIT)r=CP_SC_LIMIT;else if(r==CP_EVENT_STALE)r=CP_SC_STALE;else r=CP_SC_INVALID;}
 c->last_sequence=w->sequence;c->last_operation=w->operation<=CP_SC_UNTAKE?w->operation:0;c->last_result=r;c->last_cseq=seq;c->last_status=0;return r;
}
uint32_t cp_screen_control_ack(const CP_SCREEN_CONTROL_OWNER*c,CP_SCREEN_CONTROL_SHARED*m,const CP_SCREEN_CONTROL_WORK*w,uint32_t result,uint32_t now){if(!m||!w||result>CP_SC_PENDING)return CP_SC_INVALID;
 if(m->magic!=CP_SCREEN_CONTROL_MAGIC||m->version!=1||m->bytes!=sizeof(*m))return CP_SC_STALE;
 if(!sc_identity(c,m->session,m->epoch,m->generation)||!sc_identity(c,w->session,w->epoch,w->generation))return CP_SC_STALE;
 if(m->command_sequence!=w->sequence||m->command_operation!=w->operation||m->command_session!=w->session||m->command_epoch!=w->epoch||m->command_generation!=w->generation||m->command_at!=w->at)return CP_SC_STALE;
 if(result!=CP_SC_WAIT){m->command_sequence=m->command_operation=m->command_session=m->command_epoch=m->command_generation=m->command_at=0;}
 return cp_screen_control_publish(c,m,now);
}
uint32_t cp_screen_control_response(CP_SCREEN_CONTROL_OWNER*c,uint32_t epoch,uint32_t cseq,uint32_t status){if(!c||!cseq||epoch!=c->epoch||cseq!=c->last_cseq||c->last_result!=CP_SC_PENDING)return CP_SC_STALE;
 if(cp_screen_control_refresh(c))return CP_SC_STALE;if(status<200||status>999)return CP_SC_INVALID;c->last_status=status;c->last_result=status==200?CP_SC_OK:CP_SC_REJECTED;return 0;
}

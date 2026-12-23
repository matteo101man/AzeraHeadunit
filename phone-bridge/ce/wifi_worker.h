/* Included after transfer(). Uses the same owned USB lifetime, buffer and mutex.
   All USB calls stay on the driver's single worker; Wi-Fi never enters BLE queues. */
static uint32_t wifi_next,wifi_revision;
static unsigned wifi_ap_next,wifi_failures;
static uint8_t wifi_aps[AW_MAX_AP][AW_AP_BYTES];
static void wifi_mark(unsigned link,unsigned error) {
    if(!wifi_mail||!lock())return;
    wifi_mail->link=link;wifi_mail->error=error;wifi_mail->heartbeat=GetTickCount();
    if(link!=AW_LINK_READY)wifi_mail->ap_count=0;
    if(link==AW_LINK_OFFLINE){wifi_mail->pending=0;ab_zero(wifi_mail->command,AW_COMMAND_BYTES);}
    ReleaseMutex(mutex);
}
static void wifi_poll(void) {
    unsigned link,pending=0,count;uint32_t revision,command_id=0;uint8_t command[AW_COMMAND_BYTES];
    if(!wifi_mail)return;
    if(!lock())return;link=wifi_mail->link;wifi_mail->heartbeat=GetTickCount();ReleaseMutex(mutex);
    if(link==AW_LINK_UNSUPPORTED||link==AW_LINK_FAULT||stopped()||abandoned)return;
    if(wifi_next&&(int32_t)(GetTickCount()-wifi_next)<0)return;
    wifi_next=GetTickCount()+500;
    if(lock()) {
        if(wifi_mail->pending==1) {
            ab_copy(command,wifi_mail->command,AW_COMMAND_BYTES);command_id=wifi_mail->command_id;
            wifi_mail->pending=2;pending=1;
        }
        ReleaseMutex(mutex);
    }
    if(pending) {
        unsigned result=AW_RESULT_INVALID;
        if(aw_valid_command(command,AW_COMMAND_BYTES)&&ab_u32(command+8)==command_id) {
            ab_copy(wire,command,AW_COMMAND_BYTES);
            result=transfer(0,AW_COMMAND,0,AW_COMMAND_BYTES)?AW_RESULT_ACCEPTED:AW_RESULT_REJECTED;
        }
        /* An unclosed/abandoned transfer still owns wire; never erase or reuse it. */
        if(!abandoned)ab_zero(wire,AW_COMMAND_BYTES);
        ab_zero(command,AW_COMMAND_BYTES);
        if(lock()) {
            wifi_mail->pending=0;wifi_mail->result=result;
            ab_zero(wifi_mail->command,AW_COMMAND_BYTES);ReleaseMutex(mutex);
        }
        if(stopped()||abandoned)return;
    }
    ab_zero(wire,AW_STATUS_BYTES);
    if(!transfer(1,AW_STATUS,0,AW_STATUS_BYTES)||!aw_valid_status(wire,AW_STATUS_BYTES)) {
        if(link==AW_LINK_PROBING)wifi_mark(AW_LINK_UNSUPPORTED,0);
        else if(++wifi_failures>=3)wifi_mark(AW_LINK_FAULT,0x2001);
        return;
    }
    wifi_failures=0;count=wire[6];revision=ab_u32(wire+24);
    /* 2.0.14: settled (idle/off/online, no command running, AP list complete):
     * one status read a second instead of two */
    if(!wire[7]&&wire[5]!=AW_SCANNING&&wire[5]!=AW_CONNECTING&&(revision==wifi_revision&&wifi_ap_next>=count))wifi_next=GetTickCount()+1000;
    if(revision!=wifi_revision){wifi_revision=revision;wifi_ap_next=0;ab_zero(wifi_aps,sizeof(wifi_aps));}
    if(lock()) {
        wifi_mail->link=AW_LINK_READY;wifi_mail->error=0;
        ab_copy(wifi_mail->status,wire,AW_STATUS_BYTES);
        if(wifi_mail->ap_generation!=revision)wifi_mail->ap_count=0;
        ReleaseMutex(mutex);
    }
    if(wifi_ap_next<count) {
        ab_zero(wire,AW_AP_BYTES);
        if(!transfer(1,AW_AP,(uint16_t)wifi_ap_next,AW_AP_BYTES)||!aw_valid_ap(wire,AW_AP_BYTES)) {
            wifi_ap_next=0;return;
        }
        ab_copy(wifi_aps[wifi_ap_next++],wire,AW_AP_BYTES);
    }
    /* Bracket a complete record set, including a scan completing during the
       final AP request. A changed generation is discarded, never mixed. */
    if(wifi_ap_next!=count)return;
    ab_zero(wire,AW_STATUS_BYTES);
    if(!transfer(1,AW_STATUS,0,AW_STATUS_BYTES)||!aw_valid_status(wire,AW_STATUS_BYTES)||
       ab_u32(wire+24)!=revision||wire[6]!=count){wifi_ap_next=0;return;}
    if(lock()) {
        ab_copy(wifi_mail->aps,wifi_aps,sizeof(wifi_aps));wifi_mail->ap_count=count;
        wifi_mail->ap_generation=revision;ReleaseMutex(mutex);
    }
}

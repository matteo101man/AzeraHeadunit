/* Native focus composition; shared input mutations are locked, HID work is not. */
static U32 focus_record[32],focus_video_closed;
static U32 focus_request(void*u,U32 e,const uint8_t*p,const CP_EVENT_MESSAGE_VIEW*v){U32 status=cp_screen_resource_request(&screen_resource,&usb_event_parser,p,v);W path[100];if(status==404)return phone_mode_request(u,e,p,v);if(status!=200)return status;if(e!=epoch||screen_resource.accepted>3)return 400;
 if(screen_resource.accepted==1){screen_name(path,L("\\DiskB\\usb-event-"),1);request_count++;session_record[6]=request_count;}else screen_name(path,L("\\DiskB\\usb-focus-request-"),screen_resource.accepted);if(!write(path,p,v->bytes))return 500;focus_record[4]=screen_resource.accepted;focus_record[5]=screen_resource.revision;focus_record[6]=screen_resource.entity;return 200;
}
static int focus_start(void){U32 i;if(cp_screen_resource_begin(&screen_resource,&event_service))return 0;for(i=0;i<32;i++)focus_record[i]=0;focus_video_closed=focus_video_fresh=0;focus_record[0]=0x46525a41;focus_record[1]=1;focus_record[2]=epoch;focus_record[3]=1;return 1;}
/* 0 fatal, 1 normal input pump, 2 waiting/withdrawn. */
static int screen_focus_pump(void){U32 r;if(main_input_held&&!main_input_unlock())return 2;
 if(!cp_screen_resource_allowed(&screen_resource)){
  if(main_projection.active&&main_projection.suspended!=2){if(!main_input_lock())return 2;r=cp_projection_focus_pause(&main_projection,main_input_view,GetTickCount());focus_record[14]=main_input_view->cancel_serial;focus_record[15]=main_input_view->next_sequence;if(!main_input_unlock())return 0;if(r)return 0;cp_crypto_wipe(&main_work,sizeof main_work);main_work_pending=main_work_applied=0;focus_record[12]=1;focus_record[7]++;if(cp_projection_focus_release(&main_projection))return 0;focus_record[8]++;}
  if(main_projection.active){r=cp_touch_input_step(&main_projection.touch,GetTickCount());if(r!=CP_EVENT_OK&&r!=CP_EVENT_WAIT)return 0;}
  if(main_writer.active||main_writer.closing){focus_video_closed=1;focus_video_fresh=0;r=cp_ce_frame_writer_close(&main_writer);if(r==CP_FRAME_WAIT)return 2;if(r)return 0;focus_record[9]++;}return 2;
 }
 if(focus_video_closed){CP_VIDEO_GEOMETRY g={800,480,100,60,600,360};if(main_writer.closing){if(cp_ce_frame_writer_close(&main_writer))return 2;}r=cp_ce_frame_writer_open(&main_writer,app_backend.bus.session,epoch,1,&g,GetTickCount());if(r==CP_FRAME_WAIT)return 2;if(r)return 0;focus_video_closed=0;focus_video_fresh=0;focus_record[10]++;}
 if(main_projection.active&&main_projection.suspended){if(main_projection.suspended!=2)return 0;r=cp_touch_input_step(&main_projection.touch,GetTickCount());if(r!=CP_EVENT_OK&&r!=CP_EVENT_WAIT)return 0;if(!focus_video_fresh)return 2;if(!main_input_lock())return 2;r=cp_projection_focus_resume(&main_projection,main_input_view,GetTickCount());if(!main_input_unlock())return 0;if(r==CP_PI_WAIT)return 2;if(r)return 0;focus_record[11]++;}
 return 1;
}
static void focus_before_stop(void){focus_record[19]=store_erased(&usb_event_parser,sizeof usb_event_parser);focus_record[20]=main_projection.suspended;}
static void focus_after_stop(void){cp_screen_resource_stop(&screen_resource);focus_record[16]=store_erased(&screen_resource,sizeof screen_resource);focus_record[17]=main_input_record[31];save_cycle(L("\\DiskB\\usb-screen-focus-state-"),focus_record);}

/* Native USB decoder publishes to the real GMarket page; no receiver GDI. */
static CP_H264_SOFTWARE main_decoder;static CP_CE_FRAME_WRITER main_writer;
static uint8_t main_pool[4*1024*1024] __attribute__((aligned(16))),main_scratch[1024*1024] __attribute__((aligned(16))),main_rgb[768000] __attribute__((aligned(4)));
static U32 main_video_record[32],main_decode_ms[32],main_convert_ms[32];
static int main_video_configure(const uint8_t*p,U32 n){CP_VIDEO_GEOMETRY g={800,480,100,60,600,360};U32 r,at=GetTickCount();if(main_decoder.active||main_writer.active||main_writer.closing)return 0;
 if(cp_h264_begin(&main_decoder,epoch,main_pool,sizeof main_pool,main_scratch,sizeof main_scratch,800,480))return 0;main_video_record[3]=1;if(cp_h264_config(&main_decoder,epoch,p,n))return 0;main_video_record[4]=1;
 do{r=cp_ce_frame_writer_open(&main_writer,app_backend.bus.session,epoch,1,&g,GetTickCount());if(r==CP_FRAME_WAIT){if(main_writer.closing)cp_ce_frame_writer_close(&main_writer);Sleep(2);}}while(r==CP_FRAME_WAIT&&GetTickCount()-at<1500);if(r)return 0;main_video_record[5]=1;return 1;
}
static int main_video_frame(const uint8_t*p,U32 n,U32 hold){U32 i=main_video_record[6],r,pass,bytes,token,at;const uint8_t*picture;W path[100];if(hold&&main_video_record[8])return main_decoder.ready&&main_decoder.picture;if(i>=7||cp_h264_submit(&main_decoder,epoch,p,n))return 0;at=GetTickCount();
 for(pass=0;pass<300;pass++){r=cp_h264_step(&main_decoder,epoch,GetTickCount());if(r>1)return 0;if(!cp_h264_output(&main_decoder,epoch,&picture,&bytes,&token,GetTickCount()))break;}if(pass==300||bytes!=576000)return 0;main_decode_ms[i]=GetTickCount()-at;main_video_record[6]++;main_video_record[7]+=bytes;
 if(hold){main_video_record[8]=1;main_video_record[9]=main_decoder.ready;main_video_record[10]=main_decoder.token;screen_name(path,L("\\DiskB\\usb-main-held-"),0);return write(path,picture,bytes);}
 at=GetTickCount();if(cp_yuv_rgb565(main_rgb,sizeof main_rgb,picture,bytes,800,480,main_decoder.full_range,main_decoder.matrix))return 0;main_convert_ms[i]=GetTickCount()-at;
 do{r=cp_ce_frame_writer_publish(&main_writer,main_rgb,sizeof main_rgb,GetTickCount());if(r==CP_FRAME_WAIT)Sleep(2);}while(r==CP_FRAME_WAIT&&GetTickCount()-at<1500);if(r)return 0;main_video_record[11]++;main_video_record[12]=main_writer.owner.sequence;
 screen_name(path,L("\\DiskB\\usb-main-decoded-"),i+1);if(!write(path,picture,bytes)||cp_h264_consume(&main_decoder,epoch,token,GetTickCount()))return 0;
 for(pass=0;main_decoder.pending&&pass<300;pass++)if(cp_h264_step(&main_decoder,epoch,GetTickCount())>1)return 0;if(main_decoder.pending)return 0;return 1;
}
static int main_video_beat(void){U32 r;if(!main_writer.active)return 1;r=cp_ce_frame_writer_beat(&main_writer,GetTickCount());return r==CP_FRAME_OK||r==CP_FRAME_WAIT;}
static void main_video_before_stop(void){main_video_record[13]=main_decoder.active;main_video_record[14]=main_decoder.ready;main_video_record[15]=main_writer.active;main_video_record[16]=main_decoder.peak;main_video_record[17]=main_decoder.next_token;main_video_record[18]=sizeof main_decoder;main_video_record[19]=sizeof main_writer;main_video_record[20]=main_decoder.error;main_video_record[21]=main_decoder.allocator_fault;main_video_record[22]=main_decoder.allocation_errors;main_video_record[31]=main_decoder.ready&&session.screen.stream.protocol.ready&&rtsp.active&&session.timing.clock.synced;}
static void main_video_after_stop(void){U32 i;cp_h264_stop(&main_decoder);main_video_record[23]=store_erased(main_pool,sizeof main_pool)&&store_erased(main_scratch,sizeof main_scratch)&&!main_decoder.active&&!main_decoder.decoder&&!main_decoder.picture;
 for(i=0;i<sizeof main_rgb;i++)((volatile uint8_t*)main_rgb)[i]=0;main_video_record[24]=store_erased(main_rgb,sizeof main_rgb);
 for(i=0;i<100;i++){if(!cp_ce_frame_writer_close(&main_writer))break;Sleep(2);}main_video_record[25]=!main_writer.active&&!main_writer.closing&&!main_writer.locked&&!main_writer.publishing;main_video_record[26]=!main_writer.owner.active;main_video_record[27]=!main_writer.view&&!main_writer.mapping&&!main_writer.mutex;main_video_record[28]=main_writer.owner.sequence;
}

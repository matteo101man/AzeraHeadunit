/* Native decoder/display consumer attached to the real paired screen backend. */
static CP_H264_SOFTWARE video_decoder;static CP_CE_VIDEO_SURFACE video_surface,video_readback;static CPNH video_window;
static uint8_t video_pool[4*1024*1024] __attribute__((aligned(16))),video_scratch[1024*1024] __attribute__((aligned(16)));
static uint32_t video_record[32]={0x56535a41,1},video_decode_ms[6],video_render_ms[6];
static void video_bind(CPNH window){video_window=window;}
static uint32_t video_configure(const uint8_t*p,uint32_t n){if(cp_h264_begin(&video_decoder,71,video_pool,sizeof video_pool,video_scratch,sizeof video_scratch,800,480))return 0;video_record[2]=1;if(cp_h264_config(&video_decoder,71,p,n)||cp_ce_video_open(&video_surface,video_window,800,480))return 0;video_record[3]=1;return 1;}
static uint32_t video_frame(const uint8_t*p,uint32_t n){const uint8_t*picture;uint32_t bytes,token,r,pass,start=GetTickCount(),i=video_record[4];CPNW path[100];if(i>=6||cp_h264_submit(&video_decoder,71,p,n))return 0;
 for(pass=0;pass<300;pass++){r=cp_h264_step(&video_decoder,71,GetTickCount());if(r>1)return 0;if(cp_h264_output(&video_decoder,71,&picture,&bytes,&token,GetTickCount())==0)break;}if(pass==300||bytes!=576000)return 0;video_decode_ms[i]=GetTickCount()-start;start=GetTickCount();if(cp_ce_video_present(&video_surface,picture,bytes,video_decoder.full_range,video_decoder.matrix))return 0;video_render_ms[i]=GetTickCount()-start;
 filename(path,NW("\\DiskB\\native-decoded-"),i+1,NW(".bin"));if(!write(path,picture,bytes)||cp_h264_consume(&video_decoder,71,token,GetTickCount()))return 0;video_record[4]++;video_record[5]+=bytes;for(pass=0;video_decoder.pending&&pass<300;pass++)if(cp_h264_step(&video_decoder,71,GetTickCount())>1)return 0;if(video_decoder.pending)return 0;
 if(video_record[4]==6){if(!write(NW("\\DiskB\\native-last-rgb565.bin"),video_surface.pixels,768000)||cp_ce_video_open(&video_readback,video_window,800,480)||!BitBlt(video_readback.memory,0,0,800,480,video_surface.dc,0,0,0x00cc0020))return 0;video_record[12]=1;video_record[13]=1;for(pass=0;pass<768000;pass++)if(video_readback.pixels[pass]!=video_surface.pixels[pass]){video_record[13]=0;break;}if(!write(NW("\\DiskB\\native-display-rgb565.bin"),video_readback.pixels,768000))return 0;}
 return 1;
}
static void video_finish(void){uint32_t i;video_record[6]=video_surface.frames;video_record[7]=video_decoder.peak;video_record[8]=sizeof video_decoder;video_record[9]=sizeof video_surface;video_record[10]=video_decoder.full_range;video_record[11]=video_decoder.matrix;video_record[17]=video_decoder.error;video_record[18]=video_decoder.allocator_fault;video_record[19]=video_decoder.allocation_errors;
 cp_h264_stop(&video_decoder);video_record[14]=erased(video_pool,sizeof video_pool)&&erased(video_scratch,sizeof video_scratch)&&!video_decoder.active&&!video_decoder.decoder&&!video_decoder.picture;
 for(i=0;i<100;i++){if(!cp_ce_video_close(&video_surface))break;Sleep(2);}video_record[15]=!video_surface.bitmap&&!video_surface.memory&&!video_surface.dc&&!video_surface.pixels&&!video_surface.closing;
 for(i=0;i<100;i++){if(!cp_ce_video_close(&video_readback))break;Sleep(2);}video_record[16]=!video_readback.bitmap&&!video_readback.memory&&!video_readback.dc&&!video_readback.pixels&&!video_readback.closing;
 write(NW("\\DiskB\\native-video-info.bin"),video_record,sizeof video_record);write(NW("\\DiskB\\native-decode-ms.bin"),video_decode_ms,sizeof video_decode_ms);write(NW("\\DiskB\\native-render-ms.bin"),video_render_ms,sizeof video_render_ms);
}

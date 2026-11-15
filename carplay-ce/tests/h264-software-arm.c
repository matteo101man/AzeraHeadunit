#include "h264-software.h"
#include "yuv-rgb565.h"
CP_H264_SOFTWARE decoder,other;
uint8_t pool[8*1024*1024] __attribute__((aligned(16))),scratch[1024*1024] __attribute__((aligned(16))),input[1024*1024];
uint8_t rgb[800*480*2] __attribute__((aligned(16)));
uint32_t full_range,matrix=2,rgb_width=2,rgb_height=2;
uint32_t epoch=71,now=1000,input_bytes,pool_bytes=sizeof pool,max_width=800,max_height=480,token,view_bytes,view_token,meta[32];const uint8_t*view;
uint32_t Run(uint32_t op){uint32_t i;switch(op){
 case 0:return cp_h264_begin(&decoder,epoch,pool,pool_bytes,scratch,sizeof scratch,max_width,max_height);
 case 1:return cp_h264_config(&decoder,epoch,input,input_bytes);
 case 2:return cp_h264_submit(&decoder,epoch,input,input_bytes);
 case 3:return cp_h264_step(&decoder,epoch,now);
 case 4:return cp_h264_output(&decoder,epoch,&view,&view_bytes,&view_token,now);
 case 5:return cp_h264_consume(&decoder,epoch,token,now);
 case 6:cp_h264_stop(&decoder);return 0;
 case 7:meta[0]=decoder.active;meta[1]=decoder.configured;meta[2]=decoder.ready;meta[3]=decoder.pending;meta[4]=decoder.offset;meta[5]=decoder.width;meta[6]=decoder.height;meta[7]=decoder.frames;meta[8]=decoder.peak;meta[9]=decoder.allocated;meta[10]=decoder.error;meta[11]=decoder.next_token;meta[12]=decoder.next_picture;meta[13]=sizeof decoder;meta[14]=decoder.allocation_errors;meta[15]=decoder.allocator_fault;return 0;
 case 8:for(i=0;i<pool_bytes;i++)if(pool[i])return 0;for(i=0;i<sizeof scratch;i++)if(scratch[i])return 0;return !decoder.active&&!decoder.decoder&&!decoder.picture&&!decoder.pool&&!decoder.scratch&&!decoder.ready&&!decoder.configured;
 case 10:return cp_h264_begin(&other,72,pool+1,pool_bytes,scratch,sizeof scratch,800,480);
 case 11:return cp_yuv_rgb565(rgb,sizeof rgb,view,view_bytes,decoder.width,decoder.height,decoder.full_range,decoder.matrix);
 case 12:return cp_yuv_rgb565(rgb,sizeof rgb,input,input_bytes,rgb_width,rgb_height,full_range,matrix);
 case 9:return cp_h264_begin(&other,72,pool,pool_bytes,scratch,sizeof scratch,800,480);
 }return 99;}

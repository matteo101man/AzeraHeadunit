#define Run FrameReaderRun
#include "video-frame-arm.c"
#undef Run
#include "ce-frame-writer.c"
CP_CE_FRAME_WRITER writer;
uint32_t Run(uint32_t op){uint32_t i;if(!op)for(i=0;i<sizeof writer;i++)((uint8_t*)&writer)[i]=0;if(op<20)return FrameReaderRun(op);switch(op){
case 20:return cp_ce_frame_writer_open(&writer,session,epoch,revision,&geometry,now);
case 21:return cp_ce_frame_writer_publish(&writer,input,input_bytes,now);
case 22:return cp_ce_frame_writer_beat(&writer,now);
case 23:return cp_ce_frame_writer_close(&writer);
case 24:meta[0]=writer.active;meta[1]=writer.closing;meta[2]=writer.locked;meta[3]=writer.abandoned;meta[4]=writer.publishing;meta[5]=writer.view!=0;meta[6]=writer.mapping!=0;meta[7]=writer.mutex!=0;meta[8]=writer.owner.active;meta[9]=writer.owner.sequence;meta[10]=sizeof writer;return 0;
}return 99;}

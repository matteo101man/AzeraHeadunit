#include "codec-clock.h"
static const struct {uint32_t rva;uint8_t bytes[16];} cc_anchors[]={
 {0x163e8,{240,79,45,233,36,208,77,226,0,80,160,225,18,32,160,227}},
 {0x16bc4,{240,79,45,233,4,208,77,226,36,83,159,229,0,112,160,227}},
 {0x149ec,{4,224,45,229,3,60,160,227,187,48,131,227,3,0,81,225}},
 {0x15fa8,{240,79,45,233,80,208,77,226,2,224,160,225,1,160,160,225}}
};
int gm_codec_clock_read(const GM_CODEC_READER*r,int selected,GM_CODEC_CLOCK*out){uint32_t fn,base,a[11],b[11],i,j;uint8_t signature[16];uint16_t path[260];
 if(!out)return 0;{uint8_t*p=(void*)out;for(i=0;i<sizeof(*out);i++)p[i]=0;}
 if(!r||!selected||!r->read||!r->image_width_export)return 0;fn=r->image_width_export(r->context);if(fn<0x138e0)return 0;base=fn-0x138e0;if(base>UINT32_MAX-0x506068-44)return 0;
 for(i=0;i<4;i++){if(!r->read(r->context,base+cc_anchors[i].rva,signature,16))return 0;for(j=0;j<16;j++)if(signature[j]!=cc_anchors[i].bytes[j])return 0;}
 if(!r->read(r->context,base+0x506068,a,sizeof a)||!a[1]||(a[1]&1)||a[1]>UINT32_MAX-520||(a[4]!=0&&a[4]!=2&&a[4]!=3)||a[7]>86400000||a[5]>86400000||(a[5]&&a[7]>a[5]))return 0;
 if(!r->read(r->context,a[1],path,sizeof path)||!r->read(r->context,base+0x506068,b,sizeof b))return 0;
 if(a[1]!=b[1]||a[4]!=b[4]||a[5]!=b[5]||a[7]!=b[7]||path[0]!='\\')return 0;
 for(i=0;i<260&&path[i];i++)if(path[i]<32)return 0;if(!i||i==260)return 0;
 out->position_ms=a[7];out->duration_ms=a[5];out->paused=a[4]==2;for(j=0;j<=i;j++)out->path[j]=path[j];out->valid=1;return 1;
}

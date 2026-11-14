/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI bplist.rs by Lasse Heitgres (https://github.com/f-io/LIVI). */
#include "bplist.h"
static void bp_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static uint32_t bp_fail(CP_BP_BUILD*b,uint32_t r){bp_zero(b->data,b->bytes);bp_zero(b->nodes,b->objects*sizeof b->nodes[0]);bp_zero(b->references,b->refs*sizeof b->references[0]);b->bytes=b->objects=b->refs=0;b->error=r;return r;}
static uint32_t bp_char(const uint8_t*p,uint32_t n,uint32_t*at,uint32_t*out){uint32_t c,k,min;if(*at==n)return CP_BP_INVALID;c=p[(*at)++];if(c<128){*out=c;return 0;}
 if(c>=0xc2&&c<=0xdf){k=1;min=0x80;c&=31;}else if(c>=0xe0&&c<=0xef){k=2;min=0x800;c&=15;}else if(c>=0xf0&&c<=0xf4){k=3;min=0x10000;c&=7;}else return CP_BP_INVALID;
 if(k>n-*at)return CP_BP_INVALID;while(k--){uint32_t b=p[(*at)++];if((b&0xc0)!=0x80)return CP_BP_INVALID;c=(c<<6)|(b&63);}if(c<min||c>0x10ffff||(c>=0xd800&&c<=0xdfff))return CP_BP_INVALID;*out=c;return 0;
}
static uint32_t bp_add(CP_BP_BUILD*b,const CP_BP_VALUE*v,uint32_t depth,uint32_t*out){CP_BP_NODE*node;uint32_t id,i,ref,child,at=0,c,r;const CP_BP_ENTRY*entries;const CP_BP_VALUE*items;
 if(!v||v->type>CP_BP_DICT||(!v->data&&v->bytes))return CP_BP_INVALID;if(depth>CP_BP_DEPTH||b->objects==CP_BP_OBJECTS)return CP_BP_LIMIT;
 if(v->type<=CP_BP_REAL&&(v->bytes||v->data||(v->type==CP_BP_BOOL&&v->number>1)))return CP_BP_INVALID;
 if(v->bytes>CP_BP_MAX)return CP_BP_LIMIT;id=b->objects++;node=&b->nodes[id];node->value=*v;node->ascii=1;*out=id;
 if(v->type==CP_BP_STRING){while(at<v->bytes){r=bp_char(v->data,v->bytes,&at,&c);if(r)return r;node->units+=c>0xffff?2:1;if(c>127)node->ascii=0;}return 0;}
 if(v->type<CP_BP_ARRAY)return 0;
 if(v->bytes>CP_BP_OBJECTS/(v->type==CP_BP_DICT?2u:1u))return CP_BP_LIMIT;ref=v->bytes*(v->type==CP_BP_DICT?2u:1u);if(ref>CP_BP_OBJECTS-b->refs)return CP_BP_LIMIT;
 node->first=b->refs;node->refs=ref;b->refs+=ref;
 if(v->type==CP_BP_ARRAY){items=v->data;for(i=0;i<v->bytes;i++){r=bp_add(b,&items[i],depth+1,&child);if(r)return r;b->references[node->first+i]=child;}}
 else{entries=v->data;for(i=0;i<v->bytes;i++){CP_BP_VALUE key={CP_BP_STRING,entries[i].bytes,0,entries[i].key};r=bp_add(b,&key,depth+1,&child);if(r)return r;b->references[node->first+i]=child;}
  for(i=0;i<v->bytes;i++){r=bp_add(b,&entries[i].value,depth+1,&child);if(r)return r;b->references[node->first+v->bytes+i]=child;}}
 return 0;
}
static void bp_byte(CP_BP_BUILD*b,uint32_t value){if(b->error)return;if(b->bytes==CP_BP_MAX){b->error=CP_BP_LIMIT;return;}b->data[b->bytes++]=(uint8_t)value;}
static void bp_be(CP_BP_BUILD*b,uint64_t value,uint32_t width){while(width)bp_byte(b,(uint32_t)(value>>(8*--width)));}
static void bp_blob(CP_BP_BUILD*b,const uint8_t*p,uint32_t n){uint32_t i;if(b->error)return;if(n>CP_BP_MAX-b->bytes){b->error=CP_BP_LIMIT;return;}for(i=0;i<n;i++)b->data[b->bytes++]=p[i];}
static void bp_marker(CP_BP_BUILD*b,uint32_t kind,uint32_t count){uint32_t width,log;if(count<15){bp_byte(b,(kind<<4)|count);return;}width=count>65535?4:count>255?2:1;log=width==4?2:width==2?1:0;bp_byte(b,(kind<<4)|15);bp_byte(b,0x10|log);bp_be(b,count,width);}
static void bp_node(CP_BP_BUILD*b,CP_BP_NODE*n,uint32_t ref_size){const CP_BP_VALUE*v=&n->value;uint32_t width,log,i,c,at=0;
 switch(v->type){
 case CP_BP_BOOL:bp_byte(b,v->number?9:8);break;
 case CP_BP_UINT:width=v->number>0xffffffffu?8:v->number>65535?4:v->number>255?2:1;log=width==8?3:width==4?2:width==2?1:0;bp_byte(b,0x10|log);bp_be(b,v->number,width);break;
 case CP_BP_REAL:bp_byte(b,0x23);bp_be(b,v->number,8);break;
 case CP_BP_DATA:bp_marker(b,4,v->bytes);bp_blob(b,v->data,v->bytes);break;
 case CP_BP_STRING:bp_marker(b,n->ascii?5:6,n->ascii?v->bytes:n->units);if(n->ascii)bp_blob(b,v->data,v->bytes);else while(at<v->bytes&&!b->error){if(bp_char(v->data,v->bytes,&at,&c)){b->error=CP_BP_INVALID;break;}if(c>0xffff){c-=0x10000;bp_be(b,0xd800|(c>>10),2);bp_be(b,0xdc00|(c&1023),2);}else bp_be(b,c,2);}break;
 case CP_BP_ARRAY:case CP_BP_DICT:bp_marker(b,v->type==CP_BP_ARRAY?0xa:0xd,v->bytes);for(i=0;i<n->refs&&!b->error;i++)bp_be(b,b->references[n->first+i],ref_size);break;
 }
}
uint32_t cp_bplist_encode(CP_BP_BUILD*b,const CP_BP_VALUE*root){uint32_t r,top,i,table,offset_size,ref_size,objects,refs;if(!b)return CP_BP_INVALID;
 /* Builder memory must already be zeroed or retired by this API. */
 if(b->bytes>CP_BP_MAX||b->objects>CP_BP_OBJECTS||b->refs>CP_BP_OBJECTS)return CP_BP_INVALID;
 bp_zero(b->data,b->bytes);bp_zero(b->nodes,b->objects*sizeof b->nodes[0]);bp_zero(b->references,b->refs*sizeof b->references[0]);b->bytes=b->error=b->objects=b->refs=0;
 r=bp_add(b,root,0,&top);if(r)return bp_fail(b,r);bp_blob(b,(const uint8_t*)"bplist00",8);ref_size=b->objects>255?2:1;
 for(i=0;i<b->objects&&!b->error;i++){b->nodes[i].offset=b->bytes;bp_node(b,&b->nodes[i],ref_size);}if(b->error)return bp_fail(b,b->error);
 table=b->bytes;offset_size=table>65535?4:table>255?2:1;for(i=0;i<b->objects;i++)bp_be(b,b->nodes[i].offset,offset_size);
 for(i=0;i<6;i++)bp_byte(b,0);bp_byte(b,offset_size);bp_byte(b,ref_size);bp_be(b,b->objects,8);bp_be(b,top,8);bp_be(b,table,8);if(b->error)return bp_fail(b,b->error);
 objects=b->objects;refs=b->refs;bp_zero(b->nodes,objects*sizeof b->nodes[0]);bp_zero(b->references,refs*sizeof b->references[0]);return 0;
}

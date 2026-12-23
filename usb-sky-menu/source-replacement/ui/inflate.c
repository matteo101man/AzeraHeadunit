/* 2.0.21: small zlib/DEFLATE decoder for map tiles (ui/nav-map.c). Same structure as
 * zlib's reference decoder "puff" (Mark Adler): stored, fixed and dynamic Huffman
 * blocks, bounded input and output, no allocation. Checked against Python's zlib on
 * every Georgia tile by validate-nav-map.py.
 * gm_inflate_zlib: 2-byte zlib header, deflate data (the Adler-32 trailer is not
 * checked). Returns the output length, or a negative error. */
typedef struct{const unsigned char*in;U32 inlen,incnt;U32 bitbuf,bitcnt;unsigned char*out;U32 outlen,outcnt;int err;}GMZ;
typedef struct{short count[16];short symbol[288];}GMZH;
static int gmz_bits(GMZ*s,int need){U32 val=s->bitbuf;
 while(s->bitcnt<(U32)need){if(s->incnt==s->inlen){s->err=-1;return 0;}val|=(U32)s->in[s->incnt++]<<s->bitcnt;s->bitcnt+=8;}
 s->bitbuf=need<32?val>>need:0;s->bitcnt-=(U32)need;return (int)(val&((1u<<need)-1u));}
static int gmz_stored(GMZ*s){U32 len;
 s->bitbuf=0;s->bitcnt=0;if(s->incnt+4>s->inlen)return -2;
 len=s->in[s->incnt]|(U32)s->in[s->incnt+1]<<8;s->incnt+=2;
 if(s->in[s->incnt]!=(unsigned char)~len||s->in[s->incnt+1]!=(unsigned char)(~len>>8))return -3;s->incnt+=2;
 if(s->incnt+len>s->inlen)return -2;if(s->outcnt+len>s->outlen)return -4;
 while(len--)s->out[s->outcnt++]=s->in[s->incnt++];return 0;}
static int gmz_decode(GMZ*s,const GMZH*h){int code=0,first=0,index=0,len,count;
 for(len=1;len<=15;len++){code|=gmz_bits(s,1);if(s->err)return -1;count=h->count[len];
  if(code-count<first)return h->symbol[index+(code-first)];index+=count;first+=count;first<<=1;code<<=1;}
 return -10;}
static int gmz_construct(GMZH*h,const short*length,int n){int sym,len,left;short offs[16];
 for(len=0;len<=15;len++)h->count[len]=0;for(sym=0;sym<n;sym++)h->count[length[sym]]++;
 if(h->count[0]==n)return 0;left=1;for(len=1;len<=15;len++){left<<=1;left-=h->count[len];if(left<0)return left;}
 offs[1]=0;for(len=1;len<15;len++)offs[len+1]=(short)(offs[len]+h->count[len]);
 for(sym=0;sym<n;sym++)if(length[sym])h->symbol[offs[length[sym]]++]=(short)sym;return left;}
static int gmz_codes(GMZ*s,const GMZH*lencode,const GMZH*distcode){
 static const short lbase[29]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
 static const short lext[29]={0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
 static const short dbase[30]={1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
 static const short dext[30]={0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
 int sym;U32 len,dist;
 do{sym=gmz_decode(s,lencode);if(sym<0)return sym;
  if(sym<256){if(s->outcnt==s->outlen)return -4;s->out[s->outcnt++]=(unsigned char)sym;}
  else if(sym>256){sym-=257;if(sym>=29)return -10;len=(U32)lbase[sym]+(U32)gmz_bits(s,lext[sym]);
   sym=gmz_decode(s,distcode);if(sym<0)return sym;if(sym>=30)return -10;dist=(U32)dbase[sym]+(U32)gmz_bits(s,dext[sym]);if(s->err)return -1;
   if(dist>s->outcnt)return -11;if(s->outcnt+len>s->outlen)return -4;
   while(len--){s->out[s->outcnt]=s->out[s->outcnt-dist];s->outcnt++;}}
 }while(sym!=256);return 0;}
static int gmz_fixed(GMZ*s){static GMZH lencode,distcode;static int built;
 if(!built){short lengths[288];int sym;
  for(sym=0;sym<144;sym++)lengths[sym]=8;for(;sym<256;sym++)lengths[sym]=9;for(;sym<280;sym++)lengths[sym]=7;for(;sym<288;sym++)lengths[sym]=8;
  gmz_construct(&lencode,lengths,288);for(sym=0;sym<30;sym++)lengths[sym]=5;gmz_construct(&distcode,lengths,30);built=1;}
 return gmz_codes(s,&lencode,&distcode);}
static int gmz_dynamic(GMZ*s){static const short order[19]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
 int nlen,ndist,ncode,index,err;short lengths[320];GMZH lencode,distcode;
 nlen=gmz_bits(s,5)+257;ndist=gmz_bits(s,5)+1;ncode=gmz_bits(s,4)+4;if(s->err)return -1;if(nlen>286||ndist>30)return -3;
 for(index=0;index<ncode;index++)lengths[order[index]]=(short)gmz_bits(s,3);for(;index<19;index++)lengths[order[index]]=0;if(s->err)return -1;
 if(gmz_construct(&lencode,lengths,19)!=0)return -4;
 index=0;while(index<nlen+ndist){int symbol=gmz_decode(s,&lencode),len;if(symbol<0)return symbol;
  if(symbol<16)lengths[index++]=(short)symbol;
  else{len=0;if(symbol==16){if(!index)return -5;len=lengths[index-1];symbol=3+gmz_bits(s,2);}
   else if(symbol==17)symbol=3+gmz_bits(s,3);else symbol=11+gmz_bits(s,7);
   if(s->err)return -1;if(index+symbol>nlen+ndist)return -6;while(symbol--)lengths[index++]=(short)len;}}
 if(!lengths[256])return -9;
 err=gmz_construct(&lencode,lengths,nlen);if(err&&(err<0||nlen!=lencode.count[0]+lencode.count[1]))return -7;
 err=gmz_construct(&distcode,lengths+nlen,ndist);if(err&&(err<0||ndist!=distcode.count[0]+distcode.count[1]))return -8;
 return gmz_codes(s,&lencode,&distcode);}
static int gm_inflate_zlib(const unsigned char*src,U32 srclen,unsigned char*dst,U32 dstcap){GMZ s;int last,type,err;
 if(srclen<2||(src[0]&15)!=8||((U32)src[0]*256u+src[1])%31u||(src[1]&0x20))return -20;
 s.in=src+2;s.inlen=srclen-2;s.incnt=0;s.bitbuf=0;s.bitcnt=0;s.out=dst;s.outlen=dstcap;s.outcnt=0;s.err=0;
 do{last=gmz_bits(&s,1);type=gmz_bits(&s,2);if(s.err)return -1;
  err=type==0?gmz_stored(&s):type==1?gmz_fixed(&s):type==2?gmz_dynamic(&s):-21;if(err)return err;if(s.err)return -1;}while(!last);
 return (int)s.outcnt;}

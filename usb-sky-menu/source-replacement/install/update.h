/* Signed G Market update bundles (.azup) and crash-safe apply/rollback.
 *
 * Bundle layout (little endian):
 *   "AZUP1\r\n\0"               8 bytes
 *   u32 manifest_len, manifest   same text format as manifest.txt (common.h)
 *   file bytes                   concatenated in manifest order
 *   64-byte Ed25519 signature    over SHA-256 of every byte before it
 * The public key below is the only one accepted; the private key never leaves
 * the PC (tools/make_update.py). A bundle can only replace files inside
 * \DiskA3\GMarket, never GMarketBoot.exe itself, and the previous files are
 * kept in prev\ until the new version proves it starts.
 *
 * Ed25519 verification below is adapted from TweetNaCl (public domain,
 * Bernstein, van Gastel, Janssen, Lange, Schwabe, Smetsers). */
#ifndef GM_INSTALL_UPDATE_H
#define GM_INSTALL_UPDATE_H
#include "common.h"
#include "update-key.h"   /* static const U8 ia_update_pubkey[32] (generated) */

/* ---- SHA-512 ---- */
static const U64 ia_k512[80]={
0x428a2f98d728ae22ull,0x7137449123ef65cdull,0xb5c0fbcfec4d3b2full,0xe9b5dba58189dbbcull,
0x3956c25bf348b538ull,0x59f111f1b605d019ull,0x923f82a4af194f9bull,0xab1c5ed5da6d8118ull,
0xd807aa98a3030242ull,0x12835b0145706fbeull,0x243185be4ee4b28cull,0x550c7dc3d5ffb4e2ull,
0x72be5d74f27b896full,0x80deb1fe3b1696b1ull,0x9bdc06a725c71235ull,0xc19bf174cf692694ull,
0xe49b69c19ef14ad2ull,0xefbe4786384f25e3ull,0x0fc19dc68b8cd5b5ull,0x240ca1cc77ac9c65ull,
0x2de92c6f592b0275ull,0x4a7484aa6ea6e483ull,0x5cb0a9dcbd41fbd4ull,0x76f988da831153b5ull,
0x983e5152ee66dfabull,0xa831c66d2db43210ull,0xb00327c898fb213full,0xbf597fc7beef0ee4ull,
0xc6e00bf33da88fc2ull,0xd5a79147930aa725ull,0x06ca6351e003826full,0x142929670a0e6e70ull,
0x27b70a8546d22ffcull,0x2e1b21385c26c926ull,0x4d2c6dfc5ac42aedull,0x53380d139d95b3dfull,
0x650a73548baf63deull,0x766a0abb3c77b2a8ull,0x81c2c92e47edaee6ull,0x92722c851482353bull,
0xa2bfe8a14cf10364ull,0xa81a664bbc423001ull,0xc24b8b70d0f89791ull,0xc76c51a30654be30ull,
0xd192e819d6ef5218ull,0xd69906245565a910ull,0xf40e35855771202aull,0x106aa07032bbd1b8ull,
0x19a4c116b8d2d0c8ull,0x1e376c085141ab53ull,0x2748774cdf8eeb99ull,0x34b0bcb5e19b48a8ull,
0x391c0cb3c5c95a63ull,0x4ed8aa4ae3418acbull,0x5b9cca4f7763e373ull,0x682e6ff3d6b2b8a3ull,
0x748f82ee5defb2fcull,0x78a5636f43172f60ull,0x84c87814a1f0ab72ull,0x8cc702081a6439ecull,
0x90befffa23631e28ull,0xa4506cebde82bde9ull,0xbef9a3f7b2c67915ull,0xc67178f2e372532bull,
0xca273eceea26619cull,0xd186b8c721c0c207ull,0xeada7dd6cde0eb1eull,0xf57d4f7fee6ed178ull,
0x06f067aa72176fbaull,0x0a637dc5a2c898a6ull,0x113f9804bef90daeull,0x1b710b35131c471bull,
0x28db77f523047d84ull,0x32caab7b40c72493ull,0x3c9ebe0a15c9bebcull,0x431d67c49c100d4cull,
0x4cc5d4becb3e42b6ull,0x597f299cfc657e2aull,0x5fcb6fab3ad6faecull,0x6c44198c4a475817ull};
#define IA_R64(x,n) (((x)>>(n))|((x)<<(64-(n))))
static void ia_sha512_block(U64 h[8],const U8*blk){U64 w[80],a,b,c,d,e,f,g,hh,t1,t2;U32 i,j;
 for(i=0;i<16;i++){w[i]=0;for(j=0;j<8;j++)w[i]=w[i]<<8|blk[i*8+j];}
 for(i=16;i<80;i++){U64 s0=IA_R64(w[i-15],1)^IA_R64(w[i-15],8)^(w[i-15]>>7),s1=IA_R64(w[i-2],19)^IA_R64(w[i-2],61)^(w[i-2]>>6);w[i]=w[i-16]+s0+w[i-7]+s1;}
 a=h[0];b=h[1];c=h[2];d=h[3];e=h[4];f=h[5];g=h[6];hh=h[7];
 for(i=0;i<80;i++){t1=hh+(IA_R64(e,14)^IA_R64(e,18)^IA_R64(e,41))+((e&f)^(~e&g))+ia_k512[i]+w[i];t2=(IA_R64(a,28)^IA_R64(a,34)^IA_R64(a,39))+((a&b)^(a&c)^(b&c));hh=g;g=f;f=e;e=d+t1;d=c;c=b;b=a;a=t1+t2;}
 h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;h[4]+=e;h[5]+=f;h[6]+=g;h[7]+=hh;}
/* SHA-512 of a short message (n <= 239 bytes: only signature inputs use it). */
static int ia_sha512(const U8*m,U32 n,U8 out[64]){
 static const U64 iv[8]={0x6a09e667f3bcc908ull,0xbb67ae8584caa73bull,0x3c6ef372fe94f82bull,0xa54ff53a5f1d36f1ull,0x510e527fade682d1ull,0x9b05688c2b3e6c1full,0x1f83d9abfb41bd6bull,0x5be0cd19137e2179ull};
 U8 pad[256];U64 h[8];U32 i,j,total;
 if(n>239)return 0;total=(n+17+127)/128*128;ia_mset(pad,0,sizeof pad);ia_mcpy(pad,m,n);pad[n]=0x80;
 for(i=0;i<8;i++)pad[total-1-i]=(U8)(((U64)n*8)>>(8*i));
 for(i=0;i<8;i++)h[i]=iv[i];for(i=0;i<total;i+=128)ia_sha512_block(h,pad+i);
 for(i=0;i<8;i++)for(j=0;j<8;j++)out[i*8+j]=(U8)(h[i]>>(56-8*j));return 1;}

/* ---- Ed25519 verify (TweetNaCl) ---- */
typedef long long ia_i64;typedef ia_i64 ia_gf[16];
static const ia_gf ia_gf0={0},ia_gf1={1},
 ia_D={0x78a3,0x1359,0x4dca,0x75eb,0xd8ab,0x4141,0x0a4d,0x0070,0xe898,0x7779,0x4079,0x8cc7,0xfe73,0x2b6f,0x6cee,0x5203},
 ia_D2={0xf159,0x26b2,0x9b94,0xebd6,0xb156,0x8283,0x149a,0x00e0,0xd130,0xeef3,0x80f2,0x198e,0xfce7,0x56df,0xd9dc,0x2406},
 ia_X={0xd51a,0x8f25,0x2d60,0xc956,0xa7b2,0x9525,0xc760,0x692c,0xdc5c,0xfdd6,0xe231,0xc0a4,0x53fe,0xcd6e,0x36d3,0x2169},
 ia_Y={0x6658,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666},
 ia_I={0xa0b0,0x4a0e,0x1b27,0xc4ee,0xe478,0xad2f,0x1806,0x2f43,0xd7a7,0x3dfb,0x0099,0x2b4d,0xdf0b,0x4fc1,0x2480,0x2b83};
static void ia_set(ia_gf r,const ia_gf a){int i;for(i=0;i<16;i++)r[i]=a[i];}
static void ia_car(ia_gf o){int i;ia_i64 c;for(i=0;i<16;i++){o[i]+=(1LL<<16);c=o[i]>>16;o[(i+1)*(i<15)]+=c-1+37*(c-1)*(i==15);o[i]-=c<<16;}}
static void ia_sel(ia_gf p,ia_gf q,int b){ia_i64 t,c=~(b-1);int i;for(i=0;i<16;i++){t=c&(p[i]^q[i]);p[i]^=t;q[i]^=t;}}
static void ia_pack25519(U8*o,const ia_gf n){int i,j,b;ia_gf m,t;for(i=0;i<16;i++)t[i]=n[i];ia_car(t);ia_car(t);ia_car(t);
 for(j=0;j<2;j++){m[0]=t[0]-0xffed;for(i=1;i<15;i++){m[i]=t[i]-0xffff-((m[i-1]>>16)&1);m[i-1]&=0xffff;}m[15]=t[15]-0x7fff-((m[14]>>16)&1);b=(int)((m[15]>>16)&1);m[14]&=0xffff;ia_sel(t,m,1-b);}
 for(i=0;i<16;i++){o[2*i]=(U8)(t[i]&0xff);o[2*i+1]=(U8)(t[i]>>8);}}
static int ia_neq(const ia_gf a,const ia_gf b){U8 c[32],d[32];ia_pack25519(c,a);ia_pack25519(d,b);return ia_mcmp(c,d,32)!=0;}
static U8 ia_par(const ia_gf a){U8 d[32];ia_pack25519(d,a);return d[0]&1;}
static void ia_unpack25519(ia_gf o,const U8*n){int i;for(i=0;i<16;i++)o[i]=n[2*i]+((ia_i64)n[2*i+1]<<8);o[15]&=0x7fff;}
static void ia_A(ia_gf o,const ia_gf a,const ia_gf b){int i;for(i=0;i<16;i++)o[i]=a[i]+b[i];}
static void ia_Z(ia_gf o,const ia_gf a,const ia_gf b){int i;for(i=0;i<16;i++)o[i]=a[i]-b[i];}
static void ia_M(ia_gf o,const ia_gf a,const ia_gf b){ia_i64 t[31];int i,j;for(i=0;i<31;i++)t[i]=0;for(i=0;i<16;i++)for(j=0;j<16;j++)t[i+j]+=a[i]*b[j];
 for(i=0;i<15;i++)t[i]+=38*t[i+16];for(i=0;i<16;i++)o[i]=t[i];ia_car(o);ia_car(o);}
static void ia_S(ia_gf o,const ia_gf a){ia_M(o,a,a);}
static void ia_inv(ia_gf o,const ia_gf i){ia_gf c;int a;ia_set(c,i);for(a=253;a>=0;a--){ia_S(c,c);if(a!=2&&a!=4)ia_M(c,c,i);}ia_set(o,c);}
static void ia_pow2523(ia_gf o,const ia_gf i){ia_gf c;int a;ia_set(c,i);for(a=250;a>=0;a--){ia_S(c,c);if(a!=1)ia_M(c,c,i);}ia_set(o,c);}
static void ia_add(ia_gf p[4],ia_gf q[4]){ia_gf a,b,c,d,t,e,f,g,h;
 ia_Z(a,p[1],p[0]);ia_Z(t,q[1],q[0]);ia_M(a,a,t);ia_A(b,p[0],p[1]);ia_A(t,q[0],q[1]);ia_M(b,b,t);
 ia_M(c,p[3],q[3]);ia_M(c,c,ia_D2);ia_M(d,p[2],q[2]);ia_A(d,d,d);
 ia_Z(e,b,a);ia_Z(f,d,c);ia_A(g,d,c);ia_A(h,b,a);ia_M(p[0],e,f);ia_M(p[1],h,g);ia_M(p[2],g,f);ia_M(p[3],e,h);}
static void ia_cswap(ia_gf p[4],ia_gf q[4],U8 b){int i;for(i=0;i<4;i++)ia_sel(p[i],q[i],b);}
static void ia_packpt(U8*r,ia_gf p[4]){ia_gf tx,ty,zi;ia_inv(zi,p[2]);ia_M(tx,p[0],zi);ia_M(ty,p[1],zi);ia_pack25519(r,ty);r[31]^=(U8)(ia_par(tx)<<7);}
static void ia_scalarmult(ia_gf p[4],ia_gf q[4],const U8*s){int i;ia_set(p[0],ia_gf0);ia_set(p[1],ia_gf1);ia_set(p[2],ia_gf1);ia_set(p[3],ia_gf0);
 for(i=255;i>=0;--i){U8 b=(U8)((s[i/8]>>(i&7))&1);ia_cswap(p,q,b);ia_add(q,p);ia_add(p,p);ia_cswap(p,q,b);}}
static void ia_scalarbase(ia_gf p[4],const U8*s){ia_gf q[4];ia_set(q[0],ia_X);ia_set(q[1],ia_Y);ia_set(q[2],ia_gf1);ia_M(q[3],ia_X,ia_Y);ia_scalarmult(p,q,s);}
static const ia_i64 ia_L[32]={0xed,0xd3,0xf5,0x5c,0x1a,0x63,0x12,0x58,0xd6,0x9c,0xf7,0xa2,0xde,0xf9,0xde,0x14,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0x10};
static void ia_modL(U8*r,ia_i64 x[64]){ia_i64 carry;int i,j;
 for(i=63;i>=32;--i){carry=0;for(j=i-32;j<i-12;++j){x[j]+=carry-16*x[i]*ia_L[j-(i-32)];carry=(x[j]+128)>>8;x[j]-=carry<<8;}x[j]+=carry;x[i]=0;}
 carry=0;for(j=0;j<32;j++){x[j]+=carry-(x[31]>>4)*ia_L[j];carry=x[j]>>8;x[j]&=255;}
 for(j=0;j<32;j++)x[j]-=carry*ia_L[j];for(i=0;i<32;i++){x[i+1]+=x[i]>>8;r[i]=(U8)(x[i]&255);}}
static void ia_reduce(U8*r){ia_i64 x[64];int i;for(i=0;i<64;i++)x[i]=(ia_i64)r[i];for(i=0;i<64;i++)r[i]=0;ia_modL(r,x);}
static int ia_unpackneg(ia_gf r[4],const U8 p[32]){ia_gf t,chk,num,den,den2,den4,den6;
 ia_set(r[2],ia_gf1);ia_unpack25519(r[1],p);ia_S(num,r[1]);ia_M(den,num,ia_D);ia_Z(num,num,r[2]);ia_A(den,r[2],den);
 ia_S(den2,den);ia_S(den4,den2);ia_M(den6,den4,den2);ia_M(t,den6,num);ia_M(t,t,den);ia_pow2523(t,t);ia_M(t,t,num);ia_M(t,t,den);ia_M(t,t,den);ia_M(r[0],t,den);
 ia_S(chk,r[0]);ia_M(chk,chk,den);if(ia_neq(chk,num))ia_M(r[0],r[0],ia_I);
 ia_S(chk,r[0]);ia_M(chk,chk,den);if(ia_neq(chk,num))return -1;
 if(ia_par(r[0])==(p[31]>>7))ia_Z(r[0],ia_gf0,r[0]);ia_M(r[3],r[0],r[1]);return 0;}
/* 1 if sig (64 bytes) is a valid Ed25519 signature of msg[n] (n <= 64) by pk. */
static int ia_ed25519_verify(const U8 sig[64],const U8*msg,U32 n,const U8 pk[32]){U8 buf[128+64],h[64],t[32];ia_gf p[4],q[4];
 if(n>64)return 0;if(sig[63]&0xe0)return 0;      /* S must be < 2^253 (cheap malleability guard) */
 if(ia_unpackneg(q,pk))return 0;
 ia_mcpy(buf,sig,32);ia_mcpy(buf+32,pk,32);ia_mcpy(buf+64,msg,n);if(!ia_sha512(buf,64+n,h))return 0;ia_reduce(h);
 ia_scalarmult(p,q,h);ia_scalarbase(q,sig+32);ia_add(p,q);ia_packpt(t,p);return !ia_mcmp(sig,t,32);}

/* ---- bundle check + extract into \DiskA3\GMarket\update ---- */
static const char ia_azup_magic[8]={'A','Z','U','P','1','\r','\n',0};
static int ia_name_installable(const char*n){const char*b="GMarketBoot.exe";while(*n&&(*n|32)==(*b|32)){n++;b++;}return !(*n==0&&*b==0);} /* never self */
/* Dotted version order by numbers only ("1.10.0" > "1.9.9", "1.9" == "1.9.0"): -1/0/1. */
static int ia_version_cmp(const char*a,const char*b){
 for(;;){U32 x=0,y=0;
  while(*a&&!(*a>='0'&&*a<='9'))a++;while(*b&&!(*b>='0'&&*b<='9'))b++;
  if(!*a&&!*b)return 0;
  while(*a>='0'&&*a<='9'){if(x<100000000u)x=x*10+(U32)(*a-'0');a++;}
  while(*b>='0'&&*b<='9'){if(y<100000000u)y=y*10+(U32)(*b-'0');b++;}
  if(x!=y)return x<y?-1:1;}}
/* Anti-downgrade: a bundle older than the installed version is refused (a
 * signed old bundle must not bring back fixed bugs). The same version may be
 * staged again (repair). No installed manifest: nothing to compare. */
static int ia_bundle_not_older(const IA_MANIFEST*m,char*why){W ip[300];static IA_MANIFEST cur;
 if(!ia_manifest_load(ia_path(ip,IA_DIR,L"manifest.txt"),&cur)||!cur.version[0])return 1;
 if(!m->version[0]||ia_version_cmp(m->version,cur.version)<0){ia_scat(why,"bundle version ");ia_sappend(why,m->version[0]?m->version:"(none)");
  ia_sappend(why," is older than the installed ");ia_sappend(why,cur.version);ia_sappend(why," (downgrade refused)");return 0;}
 return 1;}
/* Returns 1 and fills m when the bundle verifies; staged files end up in
 * \DiskA3\GMarket\update\ with manifest.txt last (its presence = ready). */
static int ia_bundle_stage(const W*bundle,IA_MANIFEST*m,char*why){W up[300],part[300],dst[300],nm[64];H f,o=BAD;U32 n,i,mlen,left;IA_SHA all,one;U8 d[32],fh[32],sig[64];static char mtext[4100];int ok=0;
 ia_mset(m,0,sizeof*m);ia_path(up,IA_UPDATE,0);
 f=CreateFileW(bundle,0x80000000u,1,0,3,0x80,0);if(f==BAD){ia_scat(why,"cannot open bundle");return 0;}
 ia_sha_init(&all);
 if(!ReadFile(f,ia_io,12,&n,0)||n!=12||ia_mcmp(ia_io,ia_azup_magic,8)){ia_scat(why,"not an AZUP1 bundle");goto out;}
 mlen=ia_io[8]|ia_io[9]<<8|ia_io[10]<<16|(U32)ia_io[11]<<24;ia_sha_add(&all,ia_io,12);
 if(!mlen||mlen>4096||!ReadFile(f,mtext,mlen,&n,0)||n!=mlen){ia_scat(why,"bad manifest length");goto out;}
 mtext[mlen]=0;ia_sha_add(&all,mtext,mlen);
 if(!ia_manifest_parse(mtext,m)){ia_scat(why,"manifest does not parse");goto out;}
 if(!ia_bundle_not_older(m,why))goto out;
 for(i=0;i<m->count;i++)if(!ia_name_installable(m->e[i].name)){ia_scat(why,"bundle tries to replace GMarketBoot.exe");goto out;}
 if(!ia_mkdir(up)){ia_scat(why,"cannot create update folder");goto out;}
 { W mt[300];ia_path(mt,IA_UPDATE,L"manifest.txt");ia_delete(mt);}   /* not ready until the end */
 for(i=0;i<m->count;i++){
  ia_ascii(nm,m->e[i].name);ia_path(part,IA_UPDATE,nm);ia_append(part,L".part");ia_delete(part);
  o=CreateFileW(part,0x40000000u,0,0,2,0x80,0);if(o==BAD){ia_scat(why,"cannot write staged file");goto out;}
  ia_sha_init(&one);left=m->e[i].size;
  while(left){U32 want=left>sizeof ia_io?sizeof ia_io:left,w=0;n=0;
   if(!ReadFile(f,ia_io,want,&n,0)||n!=want){ia_scat(why,"bundle is truncated");goto out;}
   ia_sha_add(&all,ia_io,n);ia_sha_add(&one,ia_io,n);if(!WriteFile(o,ia_io,n,&w,0)||w!=n){ia_scat(why,"write failed while staging");goto out;}left-=n;}
  if(!FlushFileBuffers(o)){ia_scat(why,"flush failed");goto out;}CloseHandle(o);o=BAD;
  ia_sha_done(&one,fh);if(ia_mcmp(fh,m->e[i].sha,32)){ia_scat(why,"file hash differs from manifest");goto out;}}
 if(!ReadFile(f,sig,64,&n,0)||n!=64){ia_scat(why,"signature missing");goto out;}
 n=0;if(ReadFile(f,ia_io,1,&n,0)&&n){ia_scat(why,"trailing bytes after signature");goto out;}
 ia_sha_done(&all,d);
 if(!ia_ed25519_verify(sig,d,32,ia_update_pubkey)){ia_scat(why,"signature is not valid for this head unit");goto out;}
 for(i=0;i<m->count;i++){ /* re-check each staged file on disk, then drop .part */
  ia_ascii(nm,m->e[i].name);ia_path(part,IA_UPDATE,nm);ia_append(part,L".part");ia_path(dst,IA_UPDATE,nm);
  if(!ia_file_is(part,m->e[i].sha,m->e[i].size)||!ia_delete(dst)||!MoveFileW(part,dst)){ia_scat(why,"staged file failed readback");goto out;}}
 { W mt[300];ia_path(mt,IA_UPDATE,L"manifest.txt");if(!ia_write_verified(mt,mtext,mlen)){ia_scat(why,"could not record staged manifest");goto out;}}
 ok=1;ia_scat(why,"verified");
out:
 if(o!=BAD)CloseHandle(o);CloseHandle(f);
 if(!ok)for(i=0;i<m->count;i++){ia_ascii(nm,m->e[i].name);ia_path(part,IA_UPDATE,nm);ia_append(part,L".part");ia_delete(part);}
 return ok;}

/* Serialize a manifest back to text. */
static U32 ia_manifest_text(const IA_MANIFEST*m,char*t){char*p=t;U32 i;char hx[65];
 p=ia_scat(ia_scat(ia_scat(p,"version="),m->version),"\r\n");
 for(i=0;i<m->count;i++){p=ia_scat(p,m->e[i].name);p=ia_scat(p," ");p=ia_utoa(p,m->e[i].size);p=ia_scat(p," ");ia_tohex(m->e[i].sha,32,hx);p=ia_scat(p,hx);p=ia_scat(p,"\r\n");}
 return (U32)(p-t);}
static int ia_copy_file_raw(const W*a,const W*b){ia_delete(b);return CopyFileW(a,b,0);}

/* Undo the last apply. Idempotent; safe after a power cut at any point:
 * prev\manifest.txt = the old installed manifest, prev\applied.txt = the
 * update manifest that was being applied. */
static int ia_rollback(char*why){W pm[300],am[300],cur[300],old[300],nm[64],man[300];IA_MANIFEST before,applied;U32 i;int ok=1;
 ia_path(pm,IA_PREV,L"manifest.txt");ia_path(am,IA_PREV,L"applied.txt");ia_path(man,IA_DIR,L"manifest.txt");
 if(!ia_manifest_load(pm,&before)||!ia_manifest_load(am,&applied)){ia_scat(why,"no rollback data");return 0;}
 for(i=0;i<applied.count;i++){ia_ascii(nm,applied.e[i].name);ia_path(cur,IA_DIR,nm);ia_path(old,IA_PREV,nm);
  if(ia_exists(old)){if(!ia_delete(cur)||!MoveFileW(old,cur))ok=0;}
  else if(!ia_manifest_find(&before,applied.e[i].name)){if(!ia_delete(cur))ok=0;}}  /* file the update added */
 if(ok){if(!ia_copy_file_raw(pm,man))ok=0;}
 if(ok){ia_delete(am);ia_delete(pm);ia_scat(why,"rolled back to previous version");}else ia_scat(why,"rollback incomplete");
 return ok;}

/* Apply \DiskA3\GMarket\update (staged + verified) into \DiskA3\GMarket. */
static int ia_apply_update(char*why){W um[300],pm[300],am[300],man[300],cur[300],old[300],src[300],nm[64],prev[300];IA_MANIFEST up,inst;U32 i,j;static char text[4100];int ok=1;
 ia_path(um,IA_UPDATE,L"manifest.txt");if(!ia_manifest_load(um,&up)){ia_scat(why,"no staged update");return 0;}
 ia_path(man,IA_DIR,L"manifest.txt");if(!ia_manifest_load(man,&inst)){ia_scat(why,"installed manifest missing; update skipped");return 0;}
 for(i=0;i<up.count;i++){ia_ascii(nm,up.e[i].name);ia_path(src,IA_UPDATE,nm);if(!ia_file_is(src,up.e[i].sha,up.e[i].size)){ia_scat(why,"staged file changed; update discarded");goto discard;}}
 ia_path(prev,IA_PREV,0);if(!ia_mkdir(prev)){ia_scat(why,"cannot create prev folder");return 0;}
 /* clear old rollback data, then record the journal (old manifest + what we apply) */
 for(i=0;i<up.count;i++){ia_ascii(nm,up.e[i].name);ia_path(old,IA_PREV,nm);ia_delete(old);}
 ia_path(pm,IA_PREV,L"manifest.txt");ia_path(am,IA_PREV,L"applied.txt");
 if(!ia_copy_file_raw(man,pm)||!ia_copy_file_raw(um,am)){ia_scat(why,"cannot write rollback journal");return 0;}
 for(i=0;i<up.count&&ok;i++){ia_ascii(nm,up.e[i].name);ia_path(cur,IA_DIR,nm);ia_path(old,IA_PREV,nm);ia_path(src,IA_UPDATE,nm);
  if(ia_exists(cur)){ia_writable(cur);if(!MoveFileW(cur,old))ok=0;}
  if(ok&&!MoveFileW(src,cur))ok=0;}
 if(ok){ /* merged manifest: installed entries replaced/added by the update */
  for(i=0;i<up.count;i++){for(j=0;j<inst.count;j++)if(!ia_mcmp(inst.e[j].name,up.e[i].name,48))break;
   if(j==inst.count){if(inst.count>=IA_MAX_ENTRIES){ok=0;break;}inst.count++;}inst.e[j]=up.e[i];}
  ia_mcpy(inst.version,up.version,32);
  if(ok&&!ia_write_verified(man,text,ia_manifest_text(&inst,text)))ok=0;}
 if(!ok){char r[64];r[0]=0;ia_rollback(r);ia_scat(why,"apply failed; previous version restored");goto discard;}
 ia_delete(um);ia_scat(why,"update applied (trial run)");return 1;
discard:
 for(i=0;i<up.count;i++){ia_ascii(nm,up.e[i].name);ia_path(src,IA_UPDATE,nm);ia_delete(src);}ia_delete(um);return 0;}
#endif

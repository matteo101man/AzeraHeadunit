/* Same TLS core and stdio BIO as the independent peer test, with live tracing. */
#define main fixture_main
#include "tls_interop_client.c"
#undef main
static void trace(void *ctx,unsigned stage,unsigned detail){unsigned v[3]={stage,detail,t.cipher};(void)ctx;header('T',12);fwrite(v,4,3,stdout);fflush(stdout);}
int main(int argc,char **argv){FILE *f;unsigned n;uint8_t ent[32];IPBio b={bio_read,bio_write,0,random_data};int ok;
 _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
 if(argc!=2||(f=fopen(argv[1],"rb"))==0)return 2;n=fread(pair_blob,1,sizeof(pair_blob),f);fclose(f);
 if(!ip_pair_parse(pair_blob,n,&t.pair))return 3;t.trace=trace;
 if(!random_data(0,ent,sizeof(ent))){ip_tls_step(&t,25,GetLastError());ip_tls_fail(&t,8);ok=0;}
 else ok=ip_tls_handshake(&t,&b,ent);
 header('F',ok);{unsigned result[3]={t.stage,t.failure,t.cipher};fwrite(result,4,3,stdout);}fflush(stdout);return ok?0:1;
}

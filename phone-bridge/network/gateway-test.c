#define AZERA_CLOUD_HOST "us-central1-test.cloudfunctions.net"
#include "gateway-fixture.h"
#include "firmware/main/gateway.c"
#define CHECK(v) do{if(!(v))return __LINE__;if(fixture_failure)return 10000+fixture_failure;}while(0)
static const char KEY[]="00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff";
static httpd_req_t req[4];static char uploaded[3000];
static httpd_req_t *Request(unsigned i,int method,const char *uri){httpd_req_t *r=&req[i];memset(r,0,sizeof(*r));
 r->handle=&server_token;r->method=method;r->uri=uri;r->fd=40+(int)i;r->headers[0].name="X-Car-Key";r->headers[0].value=KEY;return r;}
static void Upstream(int status,const char *type,const char *body,bool chunked){memset(&up,0,sizeof(up));up.status=status;
 up.headers[0][0]="Content-Type";up.headers[0][1]=type;if(!chunked){up.headers[1][0]="Content-Length";up.headers[1][1]="n";}
 up.body=body;up.body_size=strlen(body);up.chunked=chunked;}
static void Reset(void){car_size=0;memset(car_out,0,sizeof(car_out));}
static bool Says(const char *text){return strstr(car_out,text)!=0;}
/* Serve one queued request; the busy flag must be released afterwards. */
static unsigned Submit(httpd_req_t *r){unsigned before=client_inits;Reset();
 if(handlers[r->method==HTTP_POST?1:0](r)!=ESP_OK)return 0;
 if(fixture_queue.count)gw_step(0);
 return client_inits-before;}
__declspec(dllexport) unsigned Run(void){httpd_req_t *r,*first;unsigned i;
 for(i=0;i<sizeof(uploaded);i++)uploaded[i]=(char)('a'+i%26);
 /* init: one worker, 8080 on PPP, peer check, wildcard GET+POST */
 CHECK(gateway_init());CHECK(!gateway_init());CHECK(worker_fn&&worker_stack>=8192&&queue_creates==1&&handler_count==2);
 CHECK(started.server_port==8080&&started.open_fn==gw_open&&started.max_open_sockets<=3&&started.lru_purge_enable);
 fixture_v4(&sock_local,10,77,0,1);fixture_v4(&sock_peer,10,77,0,2);CHECK(started.open_fn(&server_token,5)==ESP_OK);
 fixture_mapped(&sock_local,1);fixture_mapped(&sock_peer,2);CHECK(started.open_fn(&server_token,5)==ESP_OK);
 fixture_v4(&sock_local,192,168,1,40);fixture_v4(&sock_peer,192,168,1,9);CHECK(started.open_fn(&server_token,5)==ESP_FAIL);
 fixture_v4(&sock_local,10,77,0,1);fixture_v4(&sock_peer,10,77,0,3);CHECK(started.open_fn(&server_token,5)==ESP_FAIL);
 fixture_mapped(&sock_local,1);fixture_v4(&sock_peer,192,168,1,9);CHECK(started.open_fn(&server_token,5)==ESP_FAIL);
 /* SNTP waits for Wi-Fi, then starts exactly once */
 gw_step(0);CHECK(!sntp_calls);fixture_wifi=true;gw_step(0);gw_step(0);CHECK(sntp_calls==1&&!strcmp(sntp_server,"pool.ntp.org"));
 /* forwarding GET with query and key, HTTP/1.0 response with length */
 Upstream(200,"text/plain","ok=1\nversion=1\n",false);r=Request(0,HTTP_GET,"/ping?x=1");send_timeouts=1;
 CHECK(Submit(r)==1);CHECK(!strcmp(client.url,"https://us-central1-test.cloudfunctions.net/api/ping?x=1"));
 CHECK(client.cfg.transport_type==HTTP_TRANSPORT_OVER_SSL&&client.cfg.crt_bundle_attach==esp_crt_bundle_attach&&client.cfg.disable_auto_redirect&&client.cfg.timeout_ms==10000);
 CHECK(strstr(client.sent_headers,KEY)&&client.cleaned&&client.closed);
 CHECK(!strcmp(car_out,"HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\nContent-Length: 15\r\nConnection: close\r\n\r\nok=1\nversion=1\n"));
 CHECK(r->async==2&&closes==1&&last_closed==40&&!gw_busy&&!critical_depth);
 /* NVS override is read once and validated */
 gw_host_loaded=false;nvs_open_result=ESP_OK;nvs_host="override.example.org";Upstream(200,"text/plain","ok=1\n",false);
 CHECK(Submit(Request(0,HTTP_GET,"/time"))==1&&!strcmp(client.url,"https://override.example.org/api/time"));
 i=nvs_opens;CHECK(Submit(Request(0,HTTP_GET,"/time"))==1&&nvs_opens==i);
 gw_host_loaded=false;nvs_host="evil.example.org/x?";CHECK(Submit(Request(0,HTTP_GET,"/time"))==1&&!strcmp(client.url,"https://us-central1-test.cloudfunctions.net/api/time"));
 /* POST body streams through with its content type; binary chunked answer has no length */
 Upstream(200,"application/octet-stream","text=hi\nPCMPCM",true);r=Request(1,HTTP_POST,"/voice?rate=16000");
 r->headers[1].name="Content-Type";r->headers[1].value="application/octet-stream";r->body=uploaded;r->content_len=sizeof(uploaded);r->recv_timeouts=2;
 CHECK(Submit(r)==1&&client.cfg.method==HTTP_METHOD_POST&&client.open_length==3000&&client.uploaded_size==3000&&!memcmp(client.uploaded,uploaded,3000));
 CHECK(strstr(client.sent_headers,"Content-Type: application/octet-stream")&&Says("HTTP/1.0 200 OK\r\n")&&!Says("Content-Length")&&Says("\r\n\r\ntext=hi\nPCMPCM"));
 /* Range in, Content-Range and 206 out; upstream status and kv errors pass through */
 Upstream(206,"application/octet-stream","0123456789",false);up.headers[2][0]="Content-Range";up.headers[2][1]="bytes 10-19/100";
 r=Request(0,HTTP_GET,"/update/file");r->headers[1].name="Range";r->headers[1].value="bytes=10-19";
 CHECK(Submit(r)==1&&strstr(client.sent_headers,"Range: bytes=10-19")&&Says("HTTP/1.0 206 Partial Content\r\n")&&Says("Content-Range: bytes 10-19/100\r\n")&&Says("\r\n\r\n0123456789"));
 Upstream(429,"text/plain","error=rate\nretry_after=60\n",false);CHECK(Submit(Request(0,HTTP_GET,"/weather"))==1&&Says("HTTP/1.0 429 Too Many Requests\r\n")&&Says("error=rate\n"));
 /* busy: second request while one is queued/running gets 503 without upstream work */
 Upstream(200,"text/plain","ok=1\n",false);first=Request(0,HTTP_GET,"/ping");Reset();CHECK(handlers[0](first)==ESP_OK&&fixture_queue.count&&gw_busy);
 i=closes;r=Request(1,HTTP_POST,"/logs?name=a.txt");CHECK(handlers[1](r)==ESP_OK&&!r->async&&closes==i+1&&last_closed==41);
 CHECK(Says("HTTP/1.0 503 Service Unavailable\r\n")&&Says("error=busy\nretry_after=2\n")&&gw_busy_rejects==1);
 i=client_inits;Reset();gw_step(0);CHECK(client_inits==i+1&&!gw_busy&&first->async==2&&Says("ok=1"));
 CHECK(Submit(Request(2,HTTP_GET,"/ping"))==1);
 /* radio allowlist: nothing before /radio, then exactly the http:// URLs listed */
 r=Request(0,HTTP_GET,"/stream?url=http%3A%2F%2Fa.example%2Fs");CHECK(Submit(r)==0&&Says("HTTP/1.0 403 Forbidden\r\n")&&Says("error=not_allowed"));
 Upstream(200,"text/plain; charset=utf-8","station=A|http://a.example/s|Pop\nstation=B|https://b.example/x|Rock\r\nstation=C|http://c.example:8000/live.mp3|Jazz\r\nstation=D|http://d.example/cut",false);
 CHECK(Submit(Request(0,HTTP_GET,"/radio"))==1&&gw_radio_count==2&&!strcmp(gw_radio[0],"http://a.example/s")&&!strcmp(gw_radio[1],"http://c.example:8000/live.mp3"));
 Upstream(200,"audio/mpeg","ID3MP3DATA",true);r=Request(0,HTTP_GET,"/stream?url=http%3A%2F%2Fc.example%3A8000%2Flive.mp3");
 CHECK(Submit(r)==1&&!strcmp(client.url,"http://c.example:8000/live.mp3")&&client.cfg.transport_type==HTTP_TRANSPORT_OVER_TCP&&!client.cfg.crt_bundle_attach);
 CHECK(!strstr(client.sent_headers,"X-Car-Key")&&client.cfg.disable_auto_redirect&&Says("Content-Type: audio/mpeg\r\n")&&!Says("Content-Length")&&Says("\r\n\r\nID3MP3DATA"));
 CHECK(Submit(Request(0,HTTP_GET,"/stream?url=http://a.example/s"))==1);
 CHECK(Submit(Request(0,HTTP_GET,"/stream?url=https%3A%2F%2Fb.example%2Fx"))==0&&Says("error=not_allowed"));
 CHECK(Submit(Request(0,HTTP_GET,"/stream?url=http%3A%2F%2Fd.example%2Fcut"))==0&&Says("error=not_allowed"));
 CHECK(Submit(Request(0,HTTP_GET,"/stream?url=http%3A%2F%2Fa.example%2Fs%2F..%2Fother"))==0);
 CHECK(Submit(Request(0,HTTP_GET,"/stream?url=http%3A%2F%2Fa.example%2Fs%20x"))==0);
 CHECK(Submit(Request(0,HTTP_GET,"/stream?url=http%3A%2F%2Fa.example%2Fs%2"))==0);
 CHECK(Submit(Request(0,HTTP_GET,"/stream"))==0&&gw_denied==7);
 r=Request(1,HTTP_POST,"/stream?url=http%3A%2F%2Fa.example%2Fs");CHECK(Submit(r)==0&&Says("405"));
 /* failed, truncated or overflowing /radio responses keep the previous list; a complete empty one clears it */
 Upstream(500,"text/plain","error=upstream\n",false);CHECK(Submit(Request(0,HTTP_GET,"/radio"))==1&&gw_radio_count==2);
 Upstream(200,"text/plain","station=E|http://e.example/|x\n",false);up.declared=40;CHECK(Submit(Request(0,HTTP_GET,"/radio"))==1&&gw_radio_count==2);
 {static char big[GW_RADIO_BODY+64];memset(big,'#',sizeof(big)-1);memcpy(big,"station=F|http://f.example/|x\n",30);
  Upstream(200,"text/plain",big,false);CHECK(Submit(Request(0,HTTP_GET,"/radio"))==1&&gw_radio_count==2);}
 Upstream(200,"text/plain","",false);CHECK(Submit(Request(0,HTTP_GET,"/radio"))==1&&gw_radio_count==0);
 CHECK(Submit(Request(0,HTTP_GET,"/stream?url=http%3A%2F%2Fa.example%2Fs"))==0&&Says("error=not_allowed"));
 /* 2.0.9: /radio/stations (globe, 6 fields) replaces the list; a /chat reply's play= line adds to it, and a reply without one keeps it */
 Upstream(200,"text/plain","station=F|http://f.example/live|Pop|48.8|2.3|id1\nstation=G|http://g.example/x|Jazz|999|999|id2\n",false);
 CHECK(Submit(Request(0,HTTP_GET,"/radio/stations?country=FR"))==1&&gw_radio_count==2&&!strcmp(gw_radio[0],"http://f.example/live"));
 Upstream(200,"text/plain","heard=play jazz\ntext=Playing it.\nplay=H Jazz|http://h.example/jazz\n",false);r=Request(1,HTTP_POST,"/chat?rate=16000&conv=0123abcd");
 r->body=uploaded;r->content_len=sizeof(uploaded);
 CHECK(Submit(r)==1&&gw_radio_count==3&&!strcmp(gw_radio[2],"http://h.example/jazz")&&!strcmp(gw_radio[0],"http://f.example/live"));
 Upstream(200,"text/plain","heard=hi\ntext=Hello.\n",false);r=Request(1,HTTP_POST,"/chat?rate=16000&conv=0123abcd");r->body=uploaded;r->content_len=sizeof(uploaded);
 CHECK(Submit(r)==1&&gw_radio_count==3);
 Upstream(200,"audio/mpeg","ID3",true);CHECK(Submit(Request(0,HTTP_GET,"/stream?url=http%3A%2F%2Fh.example%2Fjazz"))==1);
 Upstream(200,"text/plain","station=Z|http://z.example/|x\n",false);CHECK(Submit(Request(0,HTTP_GET,"/radiox"))==1&&gw_radio_count==3);   /* other paths teach nothing */
 Upstream(200,"text/plain","",false);CHECK(Submit(Request(0,HTTP_GET,"/radio"))==1&&gw_radio_count==0);
 /* request validation: paths, queries, methods, sizes and keys */
 CHECK(Submit(Request(0,HTTP_GET,"/../etc"))==0&&Says("400 Bad Request")&&Says("error=bad_path"));
 CHECK(Submit(Request(0,HTTP_GET,"//evil.example/x"))==0&&Says("error=bad_path"));
 CHECK(Submit(Request(0,HTTP_GET,"/"))==0&&Says("error=bad_path"));
 CHECK(Submit(Request(0,HTTP_GET,"/ping@evil.example"))==0&&Says("error=bad_path"));
 CHECK(Submit(Request(0,HTTP_GET,"/lyrics?title=<x>"))==0&&Says("error=bad_query"));
 CHECK(Submit(Request(0,HTTP_GET,"/lyrics?title=a#b"))==0&&Says("error=bad_query"));
 r=Request(0,HTTP_PUT,"/ping");Reset();gw_busy=true;fixture_queue.item=r;fixture_queue.count=1;r->async=1;gw_step(0);CHECK(Says("405")&&!gw_busy);
 r=Request(1,HTTP_POST,"/logs?name=big");r->content_len=GW_MAX_UPLOAD+1;CHECK(Submit(r)==0&&Says("413 Payload Too Large"));
 r=Request(0,HTTP_GET,"/ping");r->headers[0].value="not-hex\r\nX-Evil: 1";CHECK(Submit(r)==1&&client.cleaned&&Says("error=bad_key")&&!strstr(client.sent_headers,"Evil"));
 r=Request(0,HTTP_GET,"/ping");r->headers[0].name=0;Upstream(401,"text/plain","error=auth\n",false);CHECK(Submit(r)==1&&!client.sent_headers[0]&&Says("401 Unauthorized"));
 /* upstream connect failure and the 120 s cap */
 Upstream(200,"text/plain","x",false);up.open_error=ESP_FAIL;CHECK(Submit(Request(0,HTTP_GET,"/ping"))==1&&Says("502 Bad Gateway")&&Says("error=upstream")&&client.cleaned);
 Upstream(200,"audio/mpeg","never",true);up.eagain_reads=100000;tick_per_read=1000000;i=up.eagain_reads;
 CHECK(Submit(Request(0,HTTP_GET,"/podcast/file?id=1"))==1&&i-up.eagain_reads<=121&&client.cleaned&&!gw_busy);tick_per_read=0;
 CHECK(!critical_depth&&!fixture_failure);
 return 0;
}

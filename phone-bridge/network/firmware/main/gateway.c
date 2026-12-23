/* Car -> cloud gateway (contract and limits: cloud/API.md).
   HTTP/1.0 server for the PPP peer only (10.77.0.2 -> 10.77.0.1:8080).
   Every request is forwarded to https://<cloud host>/api/<path>?<query>.
   GET /stream?url=<encoded> relays one plain-HTTP radio URL, only if that
   exact URL was listed by the last /radio response this gateway relayed.
   One request at a time (others get 503 busy), 120 s cap, no other hosts,
   no redirects. The car's X-Car-Key goes only to the cloud host. */
#include "gateway.h"
#include "wifi_service.h"
#include "wifi_control.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "esp_netif_sntp.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs.h"
#include "lwip/sockets.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>

/* Build-time cloud host, e.g. -DAZERA_CLOUD_HOST=\"us-central1-<project>.cloudfunctions.net\".
   NVS namespace "azera_gw", string key "cloud_host" overrides it. */
#ifndef AZERA_CLOUD_HOST
#define AZERA_CLOUD_HOST ""
#endif
#define GW_PORT 8080
#define GW_CAP_US 120000000LL
#define GW_IO_MS 10000
#define GW_MAX_UPLOAD (5*1024*1024+65536)
#define GW_PATH_MAX 128
#define GW_QUERY_MAX 400
#define GW_HOST_MAX 100
#define GW_URL_MAX 640
#define GW_HDR_MAX 96
#define GW_KEY_MAX 128
#define GW_RADIO_MAX 48
#define GW_RADIO_URL 200
#define GW_RADIO_BODY 12288
#define GW_BUF 1024
#define GW_SNTP_ATTEMPTS 3
#define GW_SNTP_SERVER "pool.ntp.org"

static const char *GW_TAG="azera_gateway";
static portMUX_TYPE gw_lock=portMUX_INITIALIZER_UNLOCKED;
static bool gw_busy;                      /* gw_lock */
static uint32_t gw_busy_rejects;          /* gw_lock */
static QueueHandle_t gw_jobs;
static httpd_handle_t gw_server;
/* Worker-task-only state below. */
static char gw_host[GW_HOST_MAX+1];
static bool gw_host_loaded;
static char gw_radio[GW_RADIO_MAX][GW_RADIO_URL+1];
static unsigned gw_radio_count;
static char gw_radio_body[GW_RADIO_BODY];
static unsigned gw_radio_size;
static bool gw_radio_overflow;
static bool gw_sntp;
static unsigned gw_sntp_attempts;
static uint32_t gw_forwarded,gw_denied;
static char gw_url[GW_URL_MAX+1];
static uint8_t gw_io[GW_BUF];
typedef struct {char type[GW_HDR_MAX+1],range[GW_HDR_MAX+1];bool has_length;} GWResponse;
static GWResponse gw_response;

/* ---- validation ---- */
static bool gw_header_ok(const char *v) {
    size_t i,n=strlen(v);
    if(!n||n>GW_HDR_MAX)return false;
    for(i=0;i<n;i++)if((unsigned char)v[i]<0x20||(unsigned char)v[i]>0x7e)return false;
    return true;
}
static bool gw_key_ok(const char *v) {
    size_t i,n=strlen(v);
    if(!n||n>GW_KEY_MAX)return false;
    for(i=0;i<n;i++){char c=v[i];if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F')))return false;}
    return true;
}
static bool gw_path_ok(const char *p,size_t n) {
    size_t i;
    if(n<2||n>GW_PATH_MAX||p[0]!='/')return false;
    for(i=0;i<n;i++){char c=p[i];
        if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='/'||c=='_'||c=='-'||c=='.'))return false;
        if(i&&c=='/'&&p[i-1]=='/')return false;
        if(i&&c=='.'&&p[i-1]=='.')return false;}
    return true;
}
static bool gw_query_ok(const char *q,size_t n) {
    size_t i;
    if(n>GW_QUERY_MAX)return false;
    for(i=0;i<n;i++){unsigned char c=(unsigned char)q[i];if(c<0x21||c>0x7e||strchr("\"#<>\\^`{|}",c))return false;}
    return true;
}
static bool gw_host_ok(const char *h) {
    size_t i,n=strlen(h);bool dot=false;
    if(!n||n>GW_HOST_MAX||h[0]=='.'||h[0]=='-'||h[n-1]=='.'||h[n-1]=='-')return false;
    for(i=0;i<n;i++){char c=h[i];if(c=='.'){dot=true;if(i&&h[i-1]=='.')return false;continue;}
        if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'))return false;}
    return dot;
}
static int gw_hex(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;}
/* %XX decode; result must be printable ASCII without spaces. */
static bool gw_decode(const char *in,char *out,size_t max) {
    size_t n=0;int hi,lo;unsigned char c;
    while(*in){
        if(*in=='%'){if((hi=gw_hex(in[1]))<0||(lo=gw_hex(in[2]))<0)return false;c=(unsigned char)(hi*16+lo);in+=3;}
        else c=(unsigned char)*in++;
        if(c<0x21||c>0x7e||n>=max)return false;
        out[n++]=(char)c;
    }
    out[n]=0;return n>0;
}
static bool gw_radio_allowed(const char *url) {
    unsigned i;
    if(strncmp(url,"http://",7))return false;
    for(i=0;i<gw_radio_count;i++)if(!strcmp(gw_radio[i],url))return true;
    return false;
}
/* Learn http:// URLs from a complete reply body: lines "station=<name>|<url>|..."
   (/radio, /radio/stations: replace the allowlist) or "play=<name>|<url>" (/chat:
   the assistant started a station; added to the list, which keeps the rest).
   Incomplete last line is ignored. */
static void gw_radio_learn(const char *body,size_t n,bool add) {
    size_t at=0;unsigned count=add?gw_radio_count:0,start=count;
    while(at<n){
        size_t end=at,i,url,stop;
        while(end<n&&body[end]!='\n')end++;
        if(end>=n)break;
        stop=end;if(stop>at&&body[stop-1]=='\r')stop--;
        size_t key=(stop-at>8&&!memcmp(body+at,"station=",8))?8:(stop-at>5&&!memcmp(body+at,"play=",5))?5:0;
        if(key){
            for(url=at+key;url<stop&&body[url]!='|';url++);
            if(url<stop){url++;
                for(i=url;i<stop&&body[i]!='|';i++);
                if(add&&count>=GW_RADIO_MAX){memmove(gw_radio[0],gw_radio[1],(GW_RADIO_MAX-1)*sizeof(gw_radio[0]));count--;}   /* oldest goes */
                if(i-url>7&&i-url<=GW_RADIO_URL&&!memcmp(body+url,"http://",7)&&count<GW_RADIO_MAX){
                    bool ok=true;size_t k;
                    for(k=url;k<i;k++)if((unsigned char)body[k]<0x21||(unsigned char)body[k]>0x7e)ok=false;
                    if(ok){memcpy(gw_radio[count],body+url,i-url);gw_radio[count][i-url]=0;count++;}
                }
            }
        }
        at=end+1;
    }
    if(add&&count==start)return;   /* a chat reply without a station keeps the list */
    gw_radio_count=count;
    for(;count<GW_RADIO_MAX;count++)gw_radio[count][0]=0;
}
static void gw_load_host(void) {
    nvs_handle_t h;esp_err_t e;char v[GW_HOST_MAX+1];size_t n=sizeof(v);
    if(gw_host_loaded)return;
    gw_host[0]=0;
    if(gw_host_ok(AZERA_CLOUD_HOST))strcpy(gw_host,AZERA_CLOUD_HOST);
    e=nvs_open("azera_gw",NVS_READONLY,&h);
    if(e==ESP_OK){
        e=nvs_get_str(h,"cloud_host",v,&n);
        if(e==ESP_OK&&gw_host_ok(v))strcpy(gw_host,v);
        else if(e==ESP_OK)ESP_LOGW(GW_TAG,"NVS cloud_host rejected");
        nvs_close(h);gw_host_loaded=true;
    } else if(e==ESP_ERR_NVS_NOT_FOUND)gw_host_loaded=true;
}

/* ---- HTTP/1.0 response writing (no chunked encoding for the car) ---- */
static bool gw_send_all(httpd_req_t *r,const char *p,size_t n,int64_t deadline) {
    while(n){
        int k=httpd_send(r,p,n);
        if(k==HTTPD_SOCK_ERR_TIMEOUT&&esp_timer_get_time()<deadline)continue;
        if(k<=0)return false;
        p+=k;n-=(size_t)k;
    }
    return true;
}
static const char *gw_reason(int status) {
    switch(status){case 200:return "OK";case 206:return "Partial Content";case 400:return "Bad Request";case 401:return "Unauthorized";
    case 403:return "Forbidden";case 404:return "Not Found";case 405:return "Method Not Allowed";case 413:return "Payload Too Large";
    case 429:return "Too Many Requests";case 500:return "Internal Server Error";case 502:return "Bad Gateway";
    case 503:return "Service Unavailable";case 504:return "Gateway Timeout";default:return "Status";}
}
/* Local header buffer: the server task (busy replies) and the worker both send. */
static bool gw_send_head(httpd_req_t *r,int status,const char *type,long long length,const char *range,int64_t deadline) {
    char gw_head[320];int n;
    if(status<100||status>599)status=502;
    n=snprintf(gw_head,sizeof(gw_head),"HTTP/1.0 %d %s\r\nContent-Type: %s\r\n",status,gw_reason(status),type);
    if(length>=0)n+=snprintf(gw_head+n,sizeof(gw_head)-(size_t)n,"Content-Length: %lld\r\n",length);
    if(range&&range[0])n+=snprintf(gw_head+n,sizeof(gw_head)-(size_t)n,"Content-Range: %s\r\n",range);
    n+=snprintf(gw_head+n,sizeof(gw_head)-(size_t)n,"Connection: close\r\n\r\n");
    return n>0&&(size_t)n<sizeof(gw_head)&&gw_send_all(r,gw_head,(size_t)n,deadline);
}
static void gw_error(httpd_req_t *r,int status,const char *code,unsigned retry) {
    char body[64];int64_t deadline=esp_timer_get_time()+2000000;
    int n=retry?snprintf(body,sizeof(body),"error=%s\nretry_after=%u\n",code,retry):snprintf(body,sizeof(body),"error=%s\n",code);
    if(gw_send_head(r,status,"text/plain; charset=utf-8",n,0,deadline))gw_send_all(r,body,(size_t)n,deadline);
}

/* ---- forwarding (worker task) ---- */
static esp_err_t gw_event(esp_http_client_event_t *e) {
    GWResponse *g=e->user_data;
    if(e->event_id!=HTTP_EVENT_ON_HEADER||!g||!e->header_key||!e->header_value)return ESP_OK;
    if(!strcasecmp(e->header_key,"Content-Type")&&gw_header_ok(e->header_value))strcpy(g->type,e->header_value);
    else if(!strcasecmp(e->header_key,"Content-Range")&&gw_header_ok(e->header_value))strcpy(g->range,e->header_value);
    else if(!strcasecmp(e->header_key,"Content-Length"))g->has_length=true;
    return ESP_OK;
}
static void gw_forward(httpd_req_t *r,bool cloud,bool post,bool learn,int64_t deadline) {
    esp_http_client_config_t cfg;esp_http_client_handle_t c;char v[GW_KEY_MAX+1];
    size_t remaining=post?r->content_len:0;int64_t length,sent=0;int status,n;bool chunked,complete=false,head=false;
    memset(&cfg,0,sizeof(cfg));memset(&gw_response,0,sizeof(gw_response));
    cfg.url=gw_url;cfg.method=post?HTTP_METHOD_POST:HTTP_METHOD_GET;cfg.timeout_ms=GW_IO_MS;
    cfg.disable_auto_redirect=true;cfg.keep_alive_enable=false;
    cfg.buffer_size=GW_BUF;cfg.buffer_size_tx=1536;cfg.user_agent="AzeraGateway/1";
    cfg.event_handler=gw_event;cfg.user_data=&gw_response;
    if(cloud){cfg.transport_type=HTTP_TRANSPORT_OVER_SSL;cfg.crt_bundle_attach=esp_crt_bundle_attach;}
    else cfg.transport_type=HTTP_TRANSPORT_OVER_TCP;
    c=esp_http_client_init(&cfg);
    if(!c){gw_error(r,502,"memory",0);return;}
    if(cloud){
        esp_err_t e=httpd_req_get_hdr_value_str(r,"X-Car-Key",v,sizeof(v));
        if(e==ESP_OK&&gw_key_ok(v))esp_http_client_set_header(c,"X-Car-Key",v);
        else if(e!=ESP_ERR_NOT_FOUND){esp_http_client_cleanup(c);gw_error(r,400,"bad_key",0);return;}
        if(post&&httpd_req_get_hdr_value_str(r,"Content-Type",v,sizeof(v))==ESP_OK&&gw_header_ok(v))esp_http_client_set_header(c,"Content-Type",v);
    }
    if(httpd_req_get_hdr_value_str(r,"Range",v,sizeof(v))==ESP_OK&&gw_header_ok(v))esp_http_client_set_header(c,"Range",v);
    if(esp_http_client_open(c,(int)remaining)!=ESP_OK){esp_http_client_cleanup(c);gw_error(r,502,"upstream",0);return;}
    while(remaining){
        size_t want=remaining<sizeof(gw_io)?remaining:sizeof(gw_io);int k,w=0;
        if(esp_timer_get_time()>=deadline)goto timeout;
        k=httpd_req_recv(r,(char*)gw_io,want);
        if(k==HTTPD_SOCK_ERR_TIMEOUT)continue;
        if(k<=0)goto done;              /* car went away: nothing to answer */
        while(w<k){int x=esp_http_client_write(c,(const char*)gw_io+w,k-w);if(x<=0)goto upstream;w+=x;}
        remaining-=(size_t)k;
    }
    do{length=esp_http_client_fetch_headers(c);}while(length==-ESP_ERR_HTTP_EAGAIN&&esp_timer_get_time()<deadline);
    if(length<0)goto upstream;
    status=esp_http_client_get_status_code(c);chunked=esp_http_client_is_chunked_response(c);
    length=(!chunked&&gw_response.has_length)?esp_http_client_get_content_length(c):-1;
    if(!gw_send_head(r,status,gw_response.type[0]?gw_response.type:"application/octet-stream",length,gw_response.range,deadline))goto done;
    head=true;gw_radio_size=0;gw_radio_overflow=false;
    while(esp_timer_get_time()<deadline){
        n=esp_http_client_read(c,(char*)gw_io,sizeof(gw_io));
        if(n==-ESP_ERR_HTTP_EAGAIN)continue;
        if(n<0)break;
        if(!n){complete=length<0||sent==length;break;}
        if(!gw_send_all(r,(const char*)gw_io,(size_t)n,deadline))break;
        sent+=n;
        if(learn){if(gw_radio_size+(size_t)n<=sizeof(gw_radio_body)){memcpy(gw_radio_body+gw_radio_size,gw_io,(size_t)n);gw_radio_size+=(size_t)n;}else gw_radio_overflow=true;}
        if(length>=0&&sent>=length){complete=true;break;}
    }
    if(learn&&complete&&status==200&&!gw_radio_overflow)gw_radio_learn(gw_radio_body,gw_radio_size,post);
    gw_forwarded++;
    goto done;
timeout:
    if(!head)gw_error(r,504,"timeout",0);
    goto done;
upstream:
    if(!head)gw_error(r,502,"upstream",0);
done:
    esp_http_client_close(c);esp_http_client_cleanup(c);
}
static void gw_serve(httpd_req_t *r) {
    const char *uri=r->uri,*q=strchr(uri,'?');size_t plen=q?(size_t)(q-uri):strlen(uri);
    int64_t deadline=esp_timer_get_time()+GW_CAP_US;bool post=r->method==HTTP_POST;int n;
    if(r->method!=HTTP_GET&&!post){gw_error(r,405,"method",0);return;}
    if(!gw_path_ok(uri,plen)){gw_error(r,400,"bad_path",0);return;}
    if(q&&!gw_query_ok(q+1,strlen(q+1))){gw_error(r,400,"bad_query",0);return;}
    if(post&&r->content_len>GW_MAX_UPLOAD){gw_error(r,413,"too_large",0);return;}
    if(plen==7&&!memcmp(uri,"/stream",7)){
        char encoded[GW_QUERY_MAX+1];
        if(post){gw_error(r,405,"method",0);return;}
        if(!q||httpd_query_key_value(q+1,"url",encoded,sizeof(encoded))!=ESP_OK||!gw_decode(encoded,gw_url,GW_RADIO_URL)||!gw_radio_allowed(gw_url)){
            gw_denied++;gw_error(r,403,"not_allowed",0);return;}
        gw_forward(r,false,false,false,deadline);return;
    }
    gw_load_host();
    if(!gw_host[0]){gw_error(r,503,"no_cloud_host",0);return;}
    n=snprintf(gw_url,sizeof(gw_url),"https://%s/api%.*s%s%s",gw_host,(int)plen,uri,q?"?":"",q?q+1:"");
    if(n<0||(size_t)n>=sizeof(gw_url)){gw_error(r,400,"bad_query",0);return;}
    /* station lists (GET /radio, /radio/stations) and assistant replies (POST /chat) teach the /stream allowlist */
    gw_forward(r,true,post,(!post&&((plen==6&&!memcmp(uri,"/radio",6))||(plen==15&&!memcmp(uri,"/radio/stations",15))))||(post&&plen==5&&!memcmp(uri,"/chat",5)),deadline);
}
static void gw_release(void){portENTER_CRITICAL(&gw_lock);gw_busy=false;portEXIT_CRITICAL(&gw_lock);}
static void gw_poll_wifi(void) {
    uint8_t s[AW_STATUS_BYTES];
    if(gw_sntp||gw_sntp_attempts>=GW_SNTP_ATTEMPTS)return;
    aw_service_status(s);
    if(!aw_valid_status(s,sizeof(s))||s[5]!=AW_ONLINE)return;
    esp_sntp_config_t cfg=ESP_NETIF_SNTP_DEFAULT_CONFIG(GW_SNTP_SERVER);
    gw_sntp_attempts++;
    if(esp_netif_sntp_init(&cfg)==ESP_OK){gw_sntp=true;ESP_LOGI(GW_TAG,"SNTP started");}
}
/* One job at a time; between jobs, watch for Wi-Fi to start SNTP once. */
static void gw_step(TickType_t wait) {
    httpd_req_t *r;
    if(xQueueReceive(gw_jobs,&r,wait)!=pdTRUE){gw_poll_wifi();return;}
    httpd_handle_t server=r->handle;int fd=httpd_req_to_sockfd(r);
    gw_serve(r);
    httpd_req_async_handler_complete(r);
    httpd_sess_trigger_close(server,fd);
    gw_release();
}
static void gw_worker(void *unused){(void)unused;for(;;)gw_step(pdMS_TO_TICKS(1000));}

/* ---- server task ---- */
static esp_err_t gw_handler(httpd_req_t *r) {
    httpd_req_t *copy=0;bool take;
    portENTER_CRITICAL(&gw_lock);take=!gw_busy;if(take)gw_busy=true;else gw_busy_rejects++;portEXIT_CRITICAL(&gw_lock);
    if(!take){gw_error(r,503,"busy",2);httpd_sess_trigger_close(r->handle,httpd_req_to_sockfd(r));return ESP_OK;}
    if(httpd_req_async_handler_begin(r,&copy)!=ESP_OK){gw_release();gw_error(r,503,"memory",2);return ESP_OK;}
    if(xQueueSend(gw_jobs,&copy,0)!=pdTRUE){httpd_req_async_handler_complete(copy);gw_release();gw_error(r,503,"busy",2);return ESP_OK;}
    return ESP_OK;
}
static bool gw_address(const struct sockaddr_storage *a,uint8_t last) {
    const uint8_t *b;
    if(a->ss_family==AF_INET)b=(const uint8_t*)&((const struct sockaddr_in*)a)->sin_addr.s_addr;
    else if(a->ss_family==AF_INET6){
        static const uint8_t mapped[12]={0,0,0,0,0,0,0,0,0,0,0xff,0xff};
        b=(const uint8_t*)&((const struct sockaddr_in6*)a)->sin6_addr;
        if(memcmp(b,mapped,12))return false;
        b+=12;
    } else return false;
    return b[0]==10&&b[1]==77&&b[2]==0&&b[3]==last;
}
/* Only the PPP peer reaches the gateway; Wi-Fi LAN clients are refused. */
static esp_err_t gw_open(httpd_handle_t hd,int fd) {
    struct sockaddr_storage a;socklen_t n=sizeof(a);(void)hd;
    if(getsockname(fd,(struct sockaddr*)&a,&n)||!gw_address(&a,1))return ESP_FAIL;
    n=sizeof(a);
    if(getpeername(fd,(struct sockaddr*)&a,&n)||!gw_address(&a,2))return ESP_FAIL;
    return ESP_OK;
}
bool gateway_init(void) {
    httpd_config_t cfg=HTTPD_DEFAULT_CONFIG();esp_err_t e;
    static const httpd_uri_t get={.uri="/*",.method=HTTP_GET,.handler=gw_handler};
    static const httpd_uri_t post={.uri="/*",.method=HTTP_POST,.handler=gw_handler};
    if(gw_jobs)return false;
    e=esp_event_loop_create_default();if(e!=ESP_OK&&e!=ESP_ERR_INVALID_STATE)return false;
    gw_jobs=xQueueCreate(1,sizeof(httpd_req_t*));if(!gw_jobs)return false;
    if(xTaskCreate(gw_worker,"azera_gateway",8192,0,4,0)!=pdPASS)return false;
    cfg.server_port=GW_PORT;cfg.max_open_sockets=3;cfg.backlog_conn=2;cfg.lru_purge_enable=true;
    cfg.recv_wait_timeout=10;cfg.send_wait_timeout=10;cfg.max_uri_handlers=2;cfg.stack_size=4096;
    cfg.uri_match_fn=httpd_uri_match_wildcard;cfg.open_fn=gw_open;
    if(httpd_start(&gw_server,&cfg)!=ESP_OK)return false;
    if(httpd_register_uri_handler(gw_server,&get)!=ESP_OK||httpd_register_uri_handler(gw_server,&post)!=ESP_OK){httpd_stop(gw_server);gw_server=0;return false;}
    ESP_LOGI(GW_TAG,"listening on 10.77.0.1:%d",GW_PORT);
    return true;
}

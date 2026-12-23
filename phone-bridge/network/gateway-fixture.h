#ifndef AZERA_GATEWAY_FIXTURE_H
#define AZERA_GATEWAY_FIXTURE_H
/* Host fixture for firmware/main/gateway.c: esp_http_server, esp_http_client,
   FreeRTOS queue/task, NVS, SNTP, sockets and clock are explicit fakes. */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "../shared/wifi_control.h"

static unsigned fixture_failure,critical_depth;
#define EXPECT(v) do{if(!(v)&&!fixture_failure)fixture_failure=__LINE__;}while(0)
/* FreeRTOS */
typedef int portMUX_TYPE;typedef uint32_t TickType_t;typedef int BaseType_t;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(p) ((void)(p),critical_depth++)
#define portEXIT_CRITICAL(p) ((void)(p),critical_depth--)
#define pdMS_TO_TICKS(n) ((TickType_t)(n))
#define pdTRUE 1
#define pdPASS 1
typedef struct {void *item;unsigned count,size;} FixtureQueue;
typedef FixtureQueue *QueueHandle_t;
static FixtureQueue fixture_queue;static unsigned queue_creates;
static QueueHandle_t xQueueCreate(unsigned n,unsigned size){EXPECT(n==1&&size==sizeof(void*));queue_creates++;fixture_queue.size=size;return &fixture_queue;}
static BaseType_t xQueueSend(QueueHandle_t q,const void *item,TickType_t wait){EXPECT(!wait&&!critical_depth);if(q->count)return 0;memcpy(&q->item,item,q->size);q->count=1;return 1;}
static BaseType_t xQueueReceive(QueueHandle_t q,void *item,TickType_t wait){(void)wait;EXPECT(!critical_depth);if(!q->count)return 0;memcpy(item,&q->item,q->size);q->count=0;return 1;}
static void(*worker_fn)(void*);static unsigned worker_stack;
static BaseType_t xTaskCreate(void(*fn)(void*),const char *name,unsigned stack,void *arg,unsigned prio,void *h){(void)name;(void)arg;(void)prio;(void)h;worker_fn=fn;worker_stack=stack;return 1;}
/* ESP basics */
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL -1
#define ESP_ERR_NOT_FOUND 0x105
#define ESP_ERR_INVALID_STATE 0x103
#define ESP_ERR_NVS_NOT_FOUND 0x1102
#define ESP_ERR_HTTPD_RESULT_TRUNC 0xb004
#define ESP_ERR_HTTP_EAGAIN 0x7007
#define ESP_LOGI(t,...) ((void)(t))
#define ESP_LOGW(t,...) ((void)(t))
#define ESP_LOGE(t,...) ((void)(t))
static int64_t now_us,tick_per_read;
static int64_t esp_timer_get_time(void){return now_us;}
static esp_err_t esp_event_loop_create_default(void){return ESP_OK;}
/* NVS */
typedef int nvs_handle_t;
#define NVS_READONLY 0
static const char *nvs_host;static esp_err_t nvs_open_result=ESP_ERR_NVS_NOT_FOUND;static unsigned nvs_opens;
static esp_err_t nvs_open(const char *ns,int mode,nvs_handle_t *h){EXPECT(!strcmp(ns,"azera_gw")&&mode==NVS_READONLY);nvs_opens++;*h=1;return nvs_open_result;}
static esp_err_t nvs_get_str(nvs_handle_t h,const char *key,char *out,size_t *n){(void)h;EXPECT(!strcmp(key,"cloud_host"));
 if(!nvs_host)return ESP_ERR_NVS_NOT_FOUND;if(strlen(nvs_host)+1>*n)return ESP_FAIL;strcpy(out,nvs_host);*n=strlen(nvs_host)+1;return ESP_OK;}
static void nvs_close(nvs_handle_t h){(void)h;}
/* SNTP */
typedef struct {const char *server;} esp_sntp_config_t;
#define ESP_NETIF_SNTP_DEFAULT_CONFIG(s) {.server=(s)}
static unsigned sntp_calls;static char sntp_server[64];
static esp_err_t esp_netif_sntp_init(const esp_sntp_config_t *c){sntp_calls++;strcpy(sntp_server,c->server);return ESP_OK;}
static bool fixture_wifi;
void aw_service_status(uint8_t *p){memset(p,0,AW_STATUS_BYTES);memcpy(p,"AZWS",4);p[4]=1;p[5]=fixture_wifi?AW_ONLINE:AW_IDLE;ab_w32(p+28,ab_crc(p,28));}
/* esp_http_server */
typedef void *httpd_handle_t;
enum {HTTP_DELETE=0,HTTP_GET=1,HTTP_HEAD=2,HTTP_POST=3,HTTP_PUT=4};
#define HTTPD_SOCK_ERR_TIMEOUT -3
typedef struct {const char *name,*value;} FixtureHeader;
typedef struct httpd_req {httpd_handle_t handle;int method;const char *uri;size_t content_len;
 int fd;const char *body;size_t body_at;unsigned recv_timeouts;FixtureHeader headers[4];unsigned async;} httpd_req_t;
typedef struct {const char *uri;int method;esp_err_t(*handler)(httpd_req_t*);void *user_ctx;} httpd_uri_t;
typedef esp_err_t(*httpd_open_func_t)(httpd_handle_t,int);
typedef struct {unsigned server_port,ctrl_port,max_open_sockets,backlog_conn,recv_wait_timeout,send_wait_timeout,max_uri_handlers,stack_size;
 bool lru_purge_enable;bool(*uri_match_fn)(const char*,const char*,size_t);httpd_open_func_t open_fn;} httpd_config_t;
#define HTTPD_DEFAULT_CONFIG() {.server_port=80,.max_open_sockets=7}
static bool httpd_uri_match_wildcard(const char *a,const char *b,size_t n){(void)a;(void)b;(void)n;return true;}
static httpd_config_t started;static int server_token;static esp_err_t(*handlers[2])(httpd_req_t*);static unsigned handler_count;
static esp_err_t httpd_start(httpd_handle_t *h,const httpd_config_t *c){started=*c;*h=&server_token;return ESP_OK;}
static esp_err_t httpd_stop(httpd_handle_t h){(void)h;return ESP_OK;}
static esp_err_t httpd_register_uri_handler(httpd_handle_t h,const httpd_uri_t *u){EXPECT(h==&server_token&&!strcmp(u->uri,"/*")&&handler_count<2);handlers[handler_count++]=u->handler;return ESP_OK;}
static char car_out[24576];static size_t car_size;static unsigned send_calls,send_timeouts;
static int httpd_send(httpd_req_t *r,const char *p,size_t n){(void)r;EXPECT(!critical_depth);
 if(send_timeouts){send_timeouts--;return HTTPD_SOCK_ERR_TIMEOUT;}
 if(n>700)n=700;send_calls++;if(car_size+n>sizeof(car_out)){EXPECT(0);return -1;}memcpy(car_out+car_size,p,n);car_size+=n;return (int)n;}
static int httpd_req_recv(httpd_req_t *r,char *p,size_t n){size_t left=r->content_len-r->body_at;
 if(r->recv_timeouts){r->recv_timeouts--;return HTTPD_SOCK_ERR_TIMEOUT;}
 if(n>left)n=left;if(n>500)n=500;memcpy(p,r->body+r->body_at,n);r->body_at+=n;return (int)n;}
static esp_err_t httpd_req_get_hdr_value_str(httpd_req_t *r,const char *name,char *out,size_t n){unsigned i;
 for(i=0;i<4;i++)if(r->headers[i].name&&!_stricmp(r->headers[i].name,name)){
  if(strlen(r->headers[i].value)+1>n){snprintf(out,n,"%s",r->headers[i].value);return ESP_ERR_HTTPD_RESULT_TRUNC;}strcpy(out,r->headers[i].value);return ESP_OK;}
 return ESP_ERR_NOT_FOUND;}
static esp_err_t httpd_query_key_value(const char *q,const char *key,char *out,size_t n){size_t k=strlen(key);
 while(*q){const char *end=strchr(q,'&');size_t len=end?(size_t)(end-q):strlen(q);
  if(len>k&&!strncmp(q,key,k)&&q[k]=='='){if(len-k-1>=n)return ESP_ERR_HTTPD_RESULT_TRUNC;memcpy(out,q+k+1,len-k-1);out[len-k-1]=0;return ESP_OK;}
  if(!end)break;q=end+1;}
 return ESP_ERR_NOT_FOUND;}
static unsigned async_begins,async_completes,closes;static int last_closed=-1;
static esp_err_t httpd_req_async_handler_begin(httpd_req_t *r,httpd_req_t **out){EXPECT(!r->async);r->async=1;async_begins++;*out=r;return ESP_OK;}
static esp_err_t httpd_req_async_handler_complete(httpd_req_t *r){EXPECT(r->async==1);r->async=2;async_completes++;return ESP_OK;}
static int httpd_req_to_sockfd(httpd_req_t *r){return r->fd;}
static esp_err_t httpd_sess_trigger_close(httpd_handle_t h,int fd){EXPECT(h==&server_token);closes++;last_closed=fd;return ESP_OK;}
/* sockets: fixture fd -> (local, peer) */
#define getsockname fixture_getsockname
#define getpeername fixture_getpeername
static struct sockaddr_storage sock_local,sock_peer;
static void fixture_v4(struct sockaddr_storage *s,uint8_t a,uint8_t b,uint8_t c,uint8_t d){struct sockaddr_in *v=(struct sockaddr_in*)s;memset(s,0,sizeof(*s));
 v->sin_family=AF_INET;((uint8_t*)&v->sin_addr.s_addr)[0]=a;((uint8_t*)&v->sin_addr.s_addr)[1]=b;((uint8_t*)&v->sin_addr.s_addr)[2]=c;((uint8_t*)&v->sin_addr.s_addr)[3]=d;}
static void fixture_mapped(struct sockaddr_storage *s,uint8_t d){struct sockaddr_in6 *v=(struct sockaddr_in6*)s;uint8_t *b=(uint8_t*)&v->sin6_addr;memset(s,0,sizeof(*s));
 v->sin6_family=AF_INET6;b[10]=b[11]=0xff;b[12]=10;b[13]=77;b[14]=0;b[15]=d;}
static int fixture_getsockname(int fd,struct sockaddr *a,socklen_t *n){(void)fd;memcpy(a,&sock_local,sizeof(sock_local));*n=sizeof(sock_local);return 0;}
static int fixture_getpeername(int fd,struct sockaddr *a,socklen_t *n){(void)fd;memcpy(a,&sock_peer,sizeof(sock_peer));*n=sizeof(sock_peer);return 0;}
/* esp_http_client */
typedef enum {HTTP_METHOD_GET=0,HTTP_METHOD_POST=1} esp_http_client_method_t;
typedef enum {HTTP_TRANSPORT_UNKNOWN=0,HTTP_TRANSPORT_OVER_TCP,HTTP_TRANSPORT_OVER_SSL} esp_http_client_transport_t;
typedef enum {HTTP_EVENT_ERROR=0,HTTP_EVENT_ON_CONNECTED,HTTP_EVENT_HEADERS_SENT,HTTP_EVENT_ON_HEADER,HTTP_EVENT_ON_DATA} esp_http_client_event_id_t;
typedef struct {esp_http_client_event_id_t event_id;void *user_data;char *header_key,*header_value;} esp_http_client_event_t;
typedef struct {const char *url;esp_http_client_method_t method;int timeout_ms;bool disable_auto_redirect,keep_alive_enable;int buffer_size,buffer_size_tx;
 const char *user_agent;esp_err_t(*event_handler)(esp_http_client_event_t*);void *user_data;esp_http_client_transport_t transport_type;esp_err_t(*crt_bundle_attach)(void*);} esp_http_client_config_t;
typedef struct FixtureClient *esp_http_client_handle_t;
static esp_err_t esp_crt_bundle_attach(void *c){(void)c;return ESP_OK;}
/* Scripted upstream. */
static struct {int status;const char *headers[4][2];const char *body;size_t body_size;bool chunked;esp_err_t open_error;unsigned eagain_reads;int64_t declared;} up;
static struct FixtureClient {esp_http_client_config_t cfg;char url[700];char sent_headers[512];uint8_t uploaded[8192];size_t uploaded_size,read_at;int open_length;bool open,closed,cleaned;} client;
static unsigned client_inits,client_cleanups;
static esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t *c){EXPECT(!critical_depth);memset(&client,0,sizeof(client));client.cfg=*c;
 snprintf(client.url,sizeof(client.url),"%s",c->url);client_inits++;return &client;}
static esp_err_t esp_http_client_set_header(esp_http_client_handle_t c,const char *k,const char *v){size_t n=strlen(c->sent_headers);
 snprintf(c->sent_headers+n,sizeof(c->sent_headers)-n,"%s: %s\n",k,v);return ESP_OK;}
static esp_err_t esp_http_client_open(esp_http_client_handle_t c,int length){c->open_length=length;if(up.open_error)return up.open_error;c->open=true;return ESP_OK;}
static int esp_http_client_write(esp_http_client_handle_t c,const char *p,int n){EXPECT(c->open);if(c->uploaded_size+(size_t)n>sizeof(c->uploaded))return -1;
 memcpy(c->uploaded+c->uploaded_size,p,(size_t)n);c->uploaded_size+=(size_t)n;return n;}
static int64_t esp_http_client_fetch_headers(esp_http_client_handle_t c){unsigned i;EXPECT(c->open&&c->uploaded_size==(size_t)c->open_length);
 for(i=0;i<4&&up.headers[i][0];i++){esp_http_client_event_t e={HTTP_EVENT_ON_HEADER,c->cfg.user_data,(char*)up.headers[i][0],(char*)up.headers[i][1]};c->cfg.event_handler(&e);}
 return up.chunked?0:up.declared?up.declared:(int64_t)up.body_size;}
static int esp_http_client_get_status_code(esp_http_client_handle_t c){(void)c;return up.status;}
static bool esp_http_client_is_chunked_response(esp_http_client_handle_t c){(void)c;return up.chunked;}
static int64_t esp_http_client_get_content_length(esp_http_client_handle_t c){(void)c;return up.chunked?-1:up.declared?up.declared:(int64_t)up.body_size;}
static int esp_http_client_read(esp_http_client_handle_t c,char *p,int n){size_t left=up.body_size-c->read_at;now_us+=tick_per_read;
 if(up.eagain_reads){up.eagain_reads--;return -ESP_ERR_HTTP_EAGAIN;}
 if((size_t)n>left)n=(int)left;if(n>300)n=300;memcpy(p,up.body+c->read_at,(size_t)n);c->read_at+=(size_t)n;return n;}
static esp_err_t esp_http_client_close(esp_http_client_handle_t c){c->closed=true;return ESP_OK;}
static esp_err_t esp_http_client_cleanup(esp_http_client_handle_t c){c->cleaned=true;client_cleanups++;return ESP_OK;}
#endif

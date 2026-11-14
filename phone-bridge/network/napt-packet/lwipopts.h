/* Host-only port for the unmodified ESP-IDF NAPT source and lwIP headers. */
#define NO_SYS 1
#define SYS_LIGHTWEIGHT_PROT 0
#define ESP_LWIP 1
#define LWIP_IPV4 1
#define LWIP_IPV6 0
#define IP_FORWARD 1
#define IP_NAPT 1
#define IP_NAPT_PORTMAP 1
#define LWIP_TCP 1
#define LWIP_UDP 1
#define LWIP_ICMP 1
#define LWIP_RAW 0
#define LWIP_NETCONN 0
#define LWIP_SOCKET 0
#define LWIP_STATS 0
#define MEM_LIBC_MALLOC 1
#define LWIP_NO_UNISTD_H 1
#define LWIP_RAND() napt_random()
unsigned napt_random(void);

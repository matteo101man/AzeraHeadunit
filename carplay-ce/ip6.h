/* SPDX-License-Identifier: GPL-3.0-or-later
 * Receiver IPv6 backend using unmodified BSD-licensed lwIP. */
#ifndef CP_IP6_H
#define CP_IP6_H
#include <stdint.h>
enum{CP_IP6_OK,CP_IP6_WAIT,CP_IP6_INVALID,CP_IP6_LIMIT,CP_IP6_ERROR};
enum{CP_TCP_UNUSED,CP_TCP_CONNECTING,CP_TCP_CONNECTED,CP_TCP_EOF,CP_TCP_FAILED,CP_TCP_LISTENING};
/* One instance and one owner thread. No OS socket shim or concurrent calls.
 * Clock is monotonic milliseconds; randomness comes from the OS owner.
 * Start once per process; stop retires PCBs/netif but does not reset lwIP pools. */
uint32_t cp_ip6_start(const uint8_t mac[6],uint32_t now,uint32_t(*random)(void));
void cp_ip6_tick(uint32_t now);
void cp_ip6_stop(void);
uint32_t cp_ip6_address(uint8_t address[16],uint32_t*preferred);
uint32_t cp_ip6_input(const uint8_t*ethernet,uint32_t bytes);
uint32_t cp_ip6_output(uint8_t*ethernet,uint32_t capacity,uint32_t*bytes);
uint32_t cp_ip6_udp_open(uint32_t slot,uint16_t local_port);
/* Serialized owner only. Idempotent, including after network stop; removes the
 * PCB and erases queued payload/peer state before this slot can be reopened. */
uint32_t cp_ip6_udp_close(uint32_t slot);
uint32_t cp_ip6_udp_send(uint32_t slot,const uint8_t peer[16],uint16_t remote_port,const uint8_t*,uint32_t);
uint32_t cp_ip6_udp_read(uint32_t slot,uint8_t*data,uint32_t capacity,uint32_t*bytes,uint8_t peer[16],uint16_t*port);
uint32_t cp_ip6_join(const uint8_t multicast[16]);
uint32_t cp_ip6_tcp_connect(uint32_t slot,const uint8_t peer[16],uint16_t port);
/* Three bounded listeners, each reserving one of the four TCP connection slots.
 * Bind only the preferred local link-local address on this network interface.
 * A busy connection refuses additional accepts without replacing its owner.
 * Closing/aborting that connection re-arms its listener. Closing a listener
 * stops new accepts; an already accepted connection remains independently owned.
 * Network stop closes listeners and all connections. Same serialized owner. */
uint32_t cp_ip6_tcp_listen(uint32_t listener,uint16_t port,uint32_t connection_slot);
uint32_t cp_ip6_tcp_unlisten(uint32_t listener);
uint32_t cp_ip6_tcp_peer(uint32_t slot,uint8_t peer[16],uint16_t*port);
uint32_t cp_ip6_tcp_state(uint32_t slot,int32_t*error);
uint32_t cp_ip6_tcp_write(uint32_t slot,const uint8_t*,uint32_t,uint32_t*written);
uint32_t cp_ip6_tcp_read(uint32_t slot,uint8_t*,uint32_t,uint32_t*read);
uint32_t cp_ip6_tcp_close(uint32_t slot);
void cp_ip6_tcp_abort(uint32_t slot);
#endif

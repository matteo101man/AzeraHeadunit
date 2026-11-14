#ifndef AZERA_IPHONE_STATUS_H
#define AZERA_IPHONE_STATUS_H
#include "../core/wire.h"
#define IP_MAGIC 0x31504941u
#define IP_NAME W("AzeraIPhoneLab.Status.v1")
#define IP_LOCK W("AzeraIPhoneLab.Lock.v1")
#define IP_CONFIGS 8
#define IP_CONFIG_MAX 4096
enum {IP_OFFLINE=0,IP_COLLECTING=1,IP_DESCRIPTORS=2,IP_VERSION=3,IP_CONNECT=4,IP_REPLY=5,IP_CONFIRMED=6,IP_FAULT=7,IP_MUX_READY=8,IP_SERVICE_READY=9,IP_QT_ENABLING=10,IP_QT_STREAM=11,IP_QT_DONE=12};
typedef struct {
    uint32_t magic,size,generation,state,error,heartbeat,command;
    uint32_t vid,pid,release,config_count,active_config,interface_number,ep_in,ep_out;
    uint32_t mux_version,tx_packets,rx_packets,last_usb_error,last_bytes,nonce,text_bytes;
    uint8_t device_descriptor[20],text[IP_TEXT_MAX+1];
    uint32_t config_lengths[IP_CONFIGS];
    uint8_t configs[IP_CONFIGS][IP_CONFIG_MAX];
} IPStatus;
#endif

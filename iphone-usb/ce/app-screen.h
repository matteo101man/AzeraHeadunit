#ifndef AZERA_APP_SCREEN_H
#define AZERA_APP_SCREEN_H
#include <stdint.h>
#define IP_APP_SCREEN_MAGIC 0x31535a41u
#define IP_APP_SCREEN_BYTES 768000u
#define IP_APP_SCREEN_MAP L"AzeraIPhone.AppScreen.v1"
#define IP_APP_SCREEN_LOCK L"AzeraIPhone.AppScreen.Lock.v1"
/* Public pixels/status only. Never put pairing credentials here. One writer
 * owns this map under the mutex; a reader must copy a full frame under lock.
 * Idle/error/stop clears all pixels. Commands go through existing IPStatus. */
typedef struct {uint32_t magic,size,generation,state,error,heartbeat,revision,width,height,bytes;uint8_t pixels[IP_APP_SCREEN_BYTES];} IPAppScreen;
enum {IP_APP_IDLE,IP_APP_CONNECTING,IP_APP_STREAMING,IP_APP_ERROR};
#endif

/* The phone's clock, published for G Market (ui/clock-keep.c GM_PHONE_TIME).
 * Written during the lockdown login: GetValue TimeIntervalSince1970 and
 * TimeZoneOffsetFromUTC inside the TLS session, after StartSession and the handshake.
 * G Market sets local time = utc + tz_seconds (+ age since tick). */
#ifndef AZERA_PHONE_TIME_H
#define AZERA_PHONE_TIME_H
#define IP_TIME_NAME L"AzeraIPhone.Time"
#define IP_TIME_MAGIC 0x454d4954u   /* "TIME" */
typedef struct {
    uint32_t magic,size,sequence,utc_low,utc_high;
    int32_t tz_seconds;
    uint32_t tick,source;   /* source: 2 = TLS session */
} IPPhoneTime;
#endif

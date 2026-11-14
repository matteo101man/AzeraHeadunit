#include "usb-stream.h"
static AUStream stream;
#define API __declspec(dllexport)
API void Reset(void){au_clear(&stream);}
API void Status(uint8_t*p){au_status(&stream,p);}
API int Command(const uint8_t*p){if(!au_valid_command(p,20))return 0;
 if(p[5]==AU_START){int ok=au_begin(&stream,ab_u32(p+8));if(ok)stream.state=AU_LISTENING;return ok;}
 if(p[5]==AU_STOP){if(stream.session!=ab_u32(p+8))return 0;au_clear(&stream);return 1;}return au_ack(&stream,p,20);}
API int Put(const uint8_t*p){uint8_t data[AU_PAYLOAD];unsigned n;int r=au_put(&stream,p,256);
 while((n=au_input(&stream,data)))au_output(&stream,data,n);return r;}
API int Peek(uint8_t*p){return au_peek(&stream,p);}

#include "dimmer.h"

GM_U32 gm_dimmer_evaluate(GM_U32 mode,GM_U32 logical_level,
 const GM_DIMMER_OBSERVATION *observation,GM_DIMMER_TARGET_STATE *out)
{
 static const GM_U8 levels[11]={80,85,90,95,100,105,110,115,120,125,130};
 GM_U32 dimmed=0,age=0;
 if(!out)return GM_DIMMER_INVALID;
 out->result=GM_DIMMER_INVALID;out->target_valid=0;
 out->raw_brightness=0;out->dimmed=0;out->age_ms=0;
 if(mode>GM_DIMMER_NIGHT||logical_level>10)return out->result;
 if(mode==GM_DIMMER_AUTO){
  if(!observation||observation->connected>1||observation->known>1||
     observation->illumination>1)return out->result;
  if(!observation->connected){out->result=GM_DIMMER_DISCONNECTED;return out->result;}
  if(!observation->known){out->result=GM_DIMMER_UNKNOWN;return out->result;}
  age=observation->now-observation->observed_at;
  out->age_ms=age;
  /* Unsigned subtraction handles tick wrap. Future/ambiguous timestamps also
   * fail closed because their distance exceeds the freshness window. */
  if(age>GM_DIMMER_FRESH_MS){out->result=GM_DIMMER_STALE;return out->result;}
  dimmed=observation->illumination;
 }else dimmed=(mode==GM_DIMMER_NIGHT);
 out->raw_brightness=(GM_U32)levels[logical_level]-(dimmed?75u:0u);
 out->dimmed=dimmed;out->target_valid=1;out->result=GM_DIMMER_TARGET;
 return out->result;
}

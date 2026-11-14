/* Radio presets: recall/store through the worker's radio capability. Values
 * shown are fresh MCU observations; a request outcome is never a confirmation. */
static int gm_presets_store;
static GM_RADIO_VIEW gm_presets_view;
static int gm_presets_valid;
static void gm_presets_open(void){gm_presets_store=0;}
static W *gm_presets_frequency(W *out,U32 band,U32 value){
 if(!value)return controller_copy(out,L("Unavailable"));
 if(band==0x71){out=controller_number(out,(int)value);return controller_copy(out,L(" kHz"));}
 out=controller_number(out,(int)(value/100));*out++='.';*out++=(W)('0'+(value/10)%10);*out++=(W)('0'+value%10);
 return controller_copy(out,L(" MHz"));
}
static void gm_presets_draw(H dc){W text[64],*out;int i;
 gm_presets_valid=gm_runtime_radio(&gm_presets_view);
 out=controller_copy(text,L("Station: "));
 if(gm_presets_valid&&gm_presets_view.frequency){out=controller_copy(out,gm_presets_view.band==0x71?L("AM "):L("FM "));gm_presets_frequency(out,gm_presets_view.band,gm_presets_view.frequency);}
 else controller_copy(out,L("unavailable"));
 gm_status_label(dc,text,30,58,730,30,20,rgb(29,61,99),0);
 for(i=0;i<6;i++){int x=30+(i%2)*380,y=94+(i/2)*82;
  shape(dc,1,x,y,350,70,20,gm_presets_store?rgb(255,244,214):rgb(227,255,251),rgb(72,117,171),1);
  out=controller_number(text,i+1);out=controller_copy(out,L("   "));
  gm_presets_frequency(out,gm_presets_view.band,gm_presets_valid?gm_presets_view.presets[i]:0);
  if(gm_presets_store)gm_action_icon(dc,GM_ICON_SAVE,x,y,350,70,gm_presets_valid&&gm_presets_view.capable);
  else gm_status_label(dc,text,x+8,y+18,334,34,22,rgb(29,61,99),0);
 }
 shape(dc,1,30,346,350,40,16,gm_presets_store?rgb(255,244,214):rgb(227,255,251),rgb(72,117,171),1);
 gm_action_icon(dc,GM_ICON_SAVE,30,346,350,40,1);
 shape(dc,1,410,346,350,40,16,rgb(227,255,251),rgb(72,117,171),1);gm_action_caption(dc,L("Back to sources"),410,346,350,40,1);
 gm_status_label(dc,controller_status,30,392,730,28,16,rgb(29,61,99),0);
}
static void gm_presets_tap(int x,int y){int i;GM_U32 result;
 if(y>=346&&y<386){
  if(x>=30&&x<380){gm_presets_store=!gm_presets_store;return;}
  if(x>=410&&x<760){gm_page=1;return;}
 }
 for(i=0;i<6;i++){int left=30+(i%2)*380,top=94+(i/2)*82;
  if(x>=left&&x<left+350&&y>=top&&y<top+70){
   result=gm_runtime_preset(i+1,gm_presets_store);
   controller_status=result==GM_ACCEPTED?(gm_presets_store?L("Store requested; awaiting preset readback."):L("Recall requested; awaiting station readback.")):
    result==GM_BUSY?L("Controller busy; request not queued."):L("Request rejected.");
   gm_presets_store=0;return;
  }
 }
}

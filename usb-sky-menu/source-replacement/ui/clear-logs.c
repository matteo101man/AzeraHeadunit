/* Settings > System information > Clear logs (2.0.1): frees the head unit's own drive.
 * Tap twice (4 s), like Open HGaMedia. Removes only G Market's log files in
 * \DiskA3\GMarket and its cloud log stage; never car-key.txt, clock.txt, the
 * installed programs, the manifest, Bluetooth/phone data, the factory software's
 * folders or the USB stick. A file another program still has open (the music
 * player's log) is skipped. Internal flash only, a few dozen small files: done
 * on the UI thread. */
static U32 gm_clearlogs_armed_at,gm_clearlogs_done_at,gm_clearlogs_files,gm_clearlogs_kib,gm_clearlogs_skipped;
static void gm_clearlogs_dir(const W*dir,const W*pattern){W path[300],*o;GM_STORAGE_FIND f;H h;unsigned i;
 o=controller_copy(path,dir);*o++='\\';controller_copy(o,pattern);
 h=FindFirstFileW(path,&f);if(h==(H)0xffffffffu)return;
 do{if(f.attr&16)continue;
  for(i=0;f.name[i];i++){}if(i>200)continue;
  if(f.name[0]=='c'&&f.name[1]=='a'&&f.name[2]=='r'&&f.name[3]=='-')continue;   /* car-key.txt: never, whatever the pattern */
  o=controller_copy(path,dir);*o++='\\';controller_copy(o,f.name);
  if(DeleteFileW(path)){gm_clearlogs_files++;gm_clearlogs_kib+=(f.low+1023u)/1024u+f.high*4194304u;}else gm_clearlogs_skipped++;
 }while(FindNextFileW(h,&f));
 FindClose(h);}
static void gm_clearlogs_run(void){
 gm_clearlogs_files=gm_clearlogs_kib=gm_clearlogs_skipped=0;
 gm_clearlogs_dir(L("\\DiskA3\\GMarket"),L("*.log"));                   /* G Market, music player, video, Wi-Fi bridge logs */
 gm_clearlogs_dir(L("\\DiskA3\\GMarket"),L("AzeraIPhone-run-*.bin"));   /* iPhone driver run records */
 gm_clearlogs_dir(L("\\DiskA3\\GMarket"),L("gmarket-state.txt"));
 gm_clearlogs_dir(L("\\DiskA3\\GMarket\\logstage"),L("*"));             /* logs staged for the cloud upload */
 logline(L("Information: cleared G Market logs on the head unit drive."));
 gm_clearlogs_done_at=GetTickCount()|1u;}
static void gm_clearlogs_tap(void){
 if(!gm_clearlogs_armed_at||GetTickCount()-gm_clearlogs_armed_at>=4000u){gm_clearlogs_armed_at=GetTickCount()|1u;gm_ui_sound(GM_SFX_SELECT);return;}
 gm_clearlogs_armed_at=0;gm_ui_sound(GM_SFX_SELECT);gm_clearlogs_run();}
static void gm_clearlogs_draw(H dc){int arm=gm_clearlogs_armed_at&&GetTickCount()-gm_clearlogs_armed_at<4000u;
 shape(dc,1,610,210,150,38,16,arm?rgb(255,238,190):rgb(227,255,251),rgb(72,117,171),arm?2:1);
 label(dc,arm?L("Tap again"):L("Clear logs"),610,210,150,38,17,rgb(29,61,99),1);}
/* Result line for the status row (8 s). 0 when there is nothing to show. */
static const W*gm_clearlogs_note(W*t){W*o;
 if(!gm_clearlogs_done_at||GetTickCount()-gm_clearlogs_done_at>=8000u)return 0;
 o=controller_copy(t,L("Logs cleared: "));o=controller_number(o,(int)gm_clearlogs_files);o=controller_copy(o,L(" files, "));
 o=controller_number(o,(int)gm_clearlogs_kib);o=controller_copy(o,L(" KB freed"));
 if(gm_clearlogs_skipped){o=controller_copy(o,L(" ("));o=controller_number(o,(int)gm_clearlogs_skipped);controller_copy(o,L(" in use, kept)"));}
 return t;}

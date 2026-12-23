#define GM_DRIVE_ENTRY nav_drive_record_entry
#include "nav-drive-host.c"

static void tap_key(char ch){
 const char*rows[3]={"qwertyuiop","asdfghjkl","zxcvbnm"};
 int r,k;
 if(ch==' '){gm_map_tap(350,390);return;}
 for(r=0;r<3;r++){
  int x0=r==0?22:r==1?60:114,ry=232+r*46;
  for(k=0;rows[r][k];k++){
   if(rows[r][k]==ch){gm_map_tap(x0+k*76+36,ry+21);return;}
  }
 }
}
static void type_str(const char*s){while(*s)tap_key(*s++);}
static void dump_hits(const char*label_s){
 int i;W d[20];
 printf("=== Query \"%s\" (%d hits, total=%d) ===\n",label_s,gm_srch_nhits,gm_srch_total_matches);
 for(i=0;i<gm_srch_nhits&&i<8;i++){
  gm_srch_fmt_dist(d,gm_srch_hits[i].dist_m);
  printf("  #%d  ",i+1);pr(d);printf("  (%u m)  %s  [flags=%d]\n",gm_srch_hits[i].dist_m,gm_srch_hits[i].name,gm_srch_hits[i].flags);
 }
}
static void assert_sorted(void){
 int i;
 for(i=1;i<gm_srch_nhits;i++){
  if(gm_srch_hits[i].dist_m<gm_srch_hits[i-1].dist_m){
   printf("FAIL: results not sorted closest-to-farthest at %d (%u < %u)\n",i,gm_srch_hits[i].dist_m,gm_srch_hits[i-1].dist_m);
   exit(10);
  }
 }
}

int main(int argc,char**argv){
 char path[500];
 if(argc<4)return 2;
 map_path=argv[1];route_path=argv[2];
 screen.w=800;screen.h=480;screen.px=calloc(800*480,4);
 if(!gm_map_open())return 3;
 gm_route_open();gm_aerial_load();

 /* Live GPS at Candlewood Suites, Fort Gordon */
 gm_gps_state=GM_GPS_LIVE;gm_gps_fix=2;
 gm_gps_lat36=(int)((long long)33409953*36/10);
 gm_gps_lon36=(int)((long long)-82133808*36/10);
 gm_gps_speed10=0;gm_gps_heading10=0;
 gm_map_car_lat3=33409953;gm_map_car_lon3=-82133808;
 gm_map_clat=33409953;gm_map_clon=-82133808;
 gm_map_3d=1;gm_map_style=3;gm_map_dirty=1;

 /* 1. Map screen with new Search button */
 gm_map_draw((H)&screen);footer();
 snprintf(path,sizeof path,"%s-map-btn.ppm",argv[3]);save(path);

 /* 2. Tap Search button -> empty state (Favorites + nearby) */
 gm_map_tap(310,380);
 if(!gm_srch_open){puts("FAIL: Search button did not open sheet");return 4;}
 dump_hits("(empty)");
 gm_map_draw((H)&screen);footer();
 snprintf(path,sizeof path,"%s-empty.ppm",argv[3]);save(path);

 /* 3. Type "wing" letter-by-letter via real keyboard taps */
 type_str("wing");
 dump_hits("wing");
 assert_sorted();
 if(gm_srch_nhits<4){puts("FAIL: too few hits for 'wing'");return 5;}
 if(strstr(gm_srch_hits[0].name,"Wingstop")==0){puts("FAIL: #1 for 'wing' was not Wingstop");return 6;}
 /* Ensure mid-word noise like "Ewing Irrigation" is NOT in results */
 {int i;for(i=0;i<gm_srch_nhits;i++)if(strstr(gm_srch_hits[i].name,"Ewing")){puts("FAIL: mid-word 'Ewing' leaked into 'wing'");return 7;}}
 gm_map_draw((H)&screen);footer();
 snprintf(path,sizeof path,"%s-wing.ppm",argv[3]);save(path);

 /* 4. Continue typing "stop" -> "wingstop" (must hit cache with 0 extra disk reads!) */
 {U32 prev_key=gm_srch_cache_key;
  type_str("stop");
  if(gm_srch_cache_key!=prev_key||!prev_key){puts("FAIL: expected 0-I/O cache hit while typing 'stop'");return 8;}
 }
 dump_hits("wingstop");
 assert_sorted();
 if(gm_srch_nhits<5||strstr(gm_srch_hits[0].name,"Wingstop")==0){puts("FAIL: wingstop check");return 9;}
 gm_map_draw((H)&screen);footer();
 snprintf(path,sizeof path,"%s-wingstop.ppm",argv[3]);save(path);

 /* 5. Clear and test smart punctuation-free queries */
 gm_map_tap(620,34); /* Clear */
 type_str("chickfila");
 dump_hits("chickfila");
 assert_sorted();
 if(gm_srch_nhits<3||strstr(gm_srch_hits[0].name,"Chick-fil-A")==0){puts("FAIL: chickfila should match Chick-fil-A");return 11;}

 gm_map_tap(620,34);
 type_str("mcdonalds");
 dump_hits("mcdonalds");
 assert_sorted();
 if(gm_srch_nhits<3||strstr(gm_srch_hits[0].name,"McDonald")==0){puts("FAIL: mcdonalds should match McDonald's");return 12;}

 gm_map_tap(620,34);
 type_str("barnes");
 dump_hits("barnes");
 assert_sorted();
 if(gm_srch_nhits<1||strstr(gm_srch_hits[0].name,"Student Parking 1")==0){puts("FAIL: barnes should match Favorite Student Parking 1");return 13;}

 /* 6. Test statewide distance sorting from Downtown Atlanta */
 gm_map_car_lat3=33755000;gm_map_car_lon3=-84390000;
 gm_map_tap(620,34);
 type_str("wingstop");
 dump_hits("wingstop (from Atlanta)");
 assert_sorted();
 if(gm_srch_nhits<3||gm_srch_hits[0].dist_m>15000){puts("FAIL: Atlanta closest Wingstop too far");return 14;}

 /* 7. Restore Fort Gordon position, type "wing", tap #1 result (Wingstop) -> route starts! */
 gm_map_car_lat3=33409953;gm_map_car_lon3=-82133808;
 gm_map_tap(620,34);
 type_str("wing");
 gm_map_tap(300,82); /* tap Row 0 = Wingstop */
 if(gm_srch_open||!gm_route_active){puts("FAIL: tapping result did not start route");return 15;}
 printf("ROUTED TO: ");pr(gm_route_dest_name);printf("  pts=%u turns=%u total_m=%u\n",gm_route_npts,gm_route_nturns,gm_route_total_m);
 gm_map_dirty=1;gm_map_draw((H)&screen);footer();
 snprintf(path,sizeof path,"%s-routed-wingstop.ppm",argv[3]);save(path);

 puts("ALL PASS: smart AZPI v1 search, 0-I/O typing cache, closest-to-farthest statewide sorting, apostrophe/hyphen matching, and 1-tap routing!");
 return 0;
}

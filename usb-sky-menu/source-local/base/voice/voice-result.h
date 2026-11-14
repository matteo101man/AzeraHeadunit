static int ascii_equal(const char*a,const char*b){if(!a||!b)return 0;while(*a&&*a==*b){a++;b++;}return *a==*b;}
static U32 voice_result_command(const char*text){
 if(ascii_equal(text,"stop music")||ascii_equal(text,"STOP MUSIC")||ascii_equal(text,"stop the music")||ascii_equal(text,"STOP THE MUSIC"))return 1;
 if(ascii_equal(text,"resume music")||ascii_equal(text,"RESUME MUSIC")||ascii_equal(text,"play music")||ascii_equal(text,"PLAY MUSIC"))return 2;
 if(ascii_equal(text,"volume up")||ascii_equal(text,"VOLUME UP")||ascii_equal(text,"turn it up")||ascii_equal(text,"TURN IT UP"))return 3;
 if(ascii_equal(text,"volume down")||ascii_equal(text,"VOLUME DOWN")||ascii_equal(text,"turn it down")||ascii_equal(text,"TURN IT DOWN"))return 4;
 if(ascii_equal(text,"next track")||ascii_equal(text,"NEXT TRACK")||ascii_equal(text,"next station")||ascii_equal(text,"NEXT STATION"))return 5;
 if(ascii_equal(text,"previous track")||ascii_equal(text,"PREVIOUS TRACK")||ascii_equal(text,"previous station")||ascii_equal(text,"PREVIOUS STATION"))return 6;
 return 0;
}
static const char*voice_words[]={"HEY JARVIS","hey jarvis","STOP MUSIC","stop music","STOP THE MUSIC","stop the music","RESUME MUSIC","resume music","PLAY MUSIC","play music","VOLUME UP","volume up","TURN IT UP","turn it up","VOLUME DOWN","volume down","TURN IT DOWN","turn it down","NEXT TRACK","next track","NEXT STATION","next station","PREVIOUS TRACK","previous track","PREVIOUS STATION","previous station"};

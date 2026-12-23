/* Pages for the cloud features (ui/cloud.c):
 *   29  Sources > Net radio: a globe of the world's stations (ui/radio-globe.c,
 *       GET /radio/countries and /radio/stations). A station URL goes to
 *       AzeraMusic.exe like a file (GM_MUSIC_SHARED path = "http://...").
 *   30  Sources > ChatGPT: tap-to-talk assistant with its history on the USB
 *       stick (ui/chat.c, POST /chat). Its "Sync music" button and the
 *       assistant's sync_music tool run the music sync (GET /music/manifest).
 * Podcasts were removed in 2.0.9 (the user does not want them). */
#include "chat.c"
#include "radio-globe.c"

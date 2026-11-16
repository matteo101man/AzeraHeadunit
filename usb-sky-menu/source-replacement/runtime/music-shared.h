/* Shared control block between G Market (writer of commands and viewer
 * heartbeat) and AzeraMusic.exe (the USB music player: writer of everything
 * else). Plain C types only, included by both builds. Mapping name:
 * "AzeraMusic.Control.v1". G Market writes path/command, then increments
 * command_seq; the player handles each sequence once and echoes it in done_seq. */
#ifndef GM_MUSIC_SHARED_H
#define GM_MUSIC_SHARED_H
#define GM_MUSIC_MAGIC 0x314d5341u
enum {GM_MUSIC_IDLE,GM_MUSIC_LOADING,GM_MUSIC_PLAYING,GM_MUSIC_PAUSED,GM_MUSIC_ENDED,GM_MUSIC_ERROR};
enum {GM_MUSIC_CMD_NONE,GM_MUSIC_CMD_PLAY,GM_MUSIC_CMD_PAUSE,GM_MUSIC_CMD_RESUME,GM_MUSIC_CMD_STOP,GM_MUSIC_CMD_NEXT,GM_MUSIC_CMD_PREV,GM_MUSIC_CMD_QUIT};
typedef struct {
 unsigned int magic,size;
 volatile unsigned int command_seq,command;
 unsigned short path[260];                 /* GM_MUSIC_CMD_PLAY: file to play (its folder becomes the playlist) */
 volatile unsigned int done_seq,viewer;    /* viewer: G Market tick, 0 = asking the player to exit */
 unsigned int state,error,heartbeat,position_ms,duration_ms,track,tracks,rate,channels,device;
 unsigned short title[96],artist[96],file[96];
 unsigned int reserved[8];
} GM_MUSIC_SHARED;
#endif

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
enum {GM_MUSIC_FLAG_LOOP_ONE=1u,GM_MUSIC_FLAG_TUNE_STATIC=2u};
typedef struct {
 unsigned int magic,size;
 volatile unsigned int command_seq,command;
 unsigned short path[260];                 /* GM_MUSIC_CMD_PLAY: file to play (its folder becomes the playlist) */
 volatile unsigned int done_seq,viewer;    /* viewer: G Market tick, 0 = asking the player to exit */
 volatile unsigned int state,error,heartbeat,position_ms,duration_ms,track,tracks,rate,channels,device;
 unsigned short title[96],artist[96],file[96];
 unsigned int start_ms,flags;              /* GM_MUSIC_CMD_PLAY: optional initial seek (ms) and GM_MUSIC_FLAG_* */
 volatile unsigned int position_tick;      /* GetTickCount() when position_ms last advanced (0 while paused) */
 volatile unsigned int pos_seq;            /* seqlock around (position_ms, position_tick, state): odd=writing, even=stable */
 unsigned int reserved[4];
} GM_MUSIC_SHARED;
#endif

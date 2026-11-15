#ifndef AZERA_OPUS_STDIO_H
#define AZERA_OPUS_STDIO_H
typedef void FILE;
extern FILE*stderr;
int fprintf(FILE*,const char*,...);int fputs(const char*,FILE*);
#endif

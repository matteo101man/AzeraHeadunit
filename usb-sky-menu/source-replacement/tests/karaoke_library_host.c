/* Parse every song file given on the command line with the real parser and
 * report title, lines, syllables and duration (library sanity check). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../runtime/karaoke-lyrics.c"
static KL_SONG s;static unsigned char buf[600000];
int main(int argc,char**argv){int i,bad=0;
 for(i=1;i<argc;i++){FILE*f=fopen(argv[i],"rb");size_t n;int ok,lrc=strstr(argv[i],".lrc")!=0;
  if(!f){printf("OPEN FAIL %s\n",argv[i]);bad++;continue;}n=fread(buf,1,sizeof buf,f);fclose(f);
  ok=kl_parse(&s,buf,(unsigned)n,lrc?KL_LRC:KL_ULTRASTAR);
  if(!ok||s.nline<3){printf("BAD  %s\n",argv[i]);bad++;continue;}
  printf("ok   %4u lines %5u syl %3u s  %s\n",s.nline,s.nsyl,s.duration_ms/1000,argv[i]);}
 printf("%d files, %d bad\n",argc-1,bad);return bad?1:0;}

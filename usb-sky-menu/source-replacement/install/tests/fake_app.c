/* Stand-in for GMarket.exe / HGaMedia.exe in host tests. Its own directory
 * holds behavior.txt: healthy | crash | update | healthy-exit. It appends
 * "<ROLE> <VERSION> <behavior>" to <root>\runs.log (root from FAKE_ROOT). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#ifndef ROLE
#define ROLE "app"
#endif
#ifndef VERSION
#define VERSION "1"
#endif
int main(void){char dir[MAX_PATH],beh[64]="healthy",p[MAX_PATH];const char*root=getenv("FAKE_ROOT");FILE*f;char*s;
 GetModuleFileNameA(0,dir,MAX_PATH);s=strrchr(dir,'\\');if(s)*s=0;
 snprintf(p,sizeof p,"%s\\behavior.txt",dir);f=fopen(p,"r");if(f){if(fscanf(f,"%63s",beh)!=1)strcpy(beh,"healthy");fclose(f);}
 if(!strcmp(ROLE,"factory"))strcpy(beh,"factory");
 if(!strcmp(ROLE,"running"))strcpy(beh,"running");   /* HGaMedia already started by UComH: stays until closed */
 snprintf(p,sizeof p,"%s\\runs.log",root?root:".");f=fopen(p,"a");if(f){fprintf(f,"%s %s %s\n",ROLE,VERSION,beh);fclose(f);}
 if(!strcmp(beh,"running")){Sleep(30000);return 0;}
 if(!strcmp(ROLE,"app")&&!strstr(GetCommandLineA(),"/ucomh-media"))return 9;   /* the launcher must ask for Media mode */
 snprintf(p,sizeof p,"%s\\boot.pending",dir);
 if(!strcmp(beh,"crash"))return 3;
 if(!strcmp(beh,"factory"))return 0;
 if(!strcmp(beh,"freeze")){HANDLE m=CreateFileMappingA(INVALID_HANDLE_VALUE,0,PAGE_READWRITE,0,64,"AzeraGMarket.Heartbeat.v1");unsigned*hb=m?MapViewOfFile(m,FILE_MAP_WRITE,0,0,64):0;
  DeleteFileA(p);{int k;for(k=0;k<10&&hb;k++){hb[0]=0x47484231u;hb[1]++;hb[2]=24;Sleep(100);}}Sleep(15000);return 0;}   /* UI beats for 1 s (the launcher resets the block right after starting us), then frozen */
 if(!strcmp(beh,"requestlogs")){char q[MAX_PATH];snprintf(q,sizeof q,"%s\\collect-logs.txt",dir);f=fopen(q,"w");if(f){fputs("car link not ready (test)",f);fclose(f);}}
 Sleep(300);DeleteFileA(p);                      /* "UI is up" */
 Sleep(2600);                                     /* let the launcher notice */
 if(!strcmp(beh,"update"))return 0x4155;
 return 0;}

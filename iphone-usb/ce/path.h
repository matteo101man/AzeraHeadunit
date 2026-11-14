#ifndef AZERA_IPHONE_PATH_H
#define AZERA_IPHONE_PATH_H
static int sibling(WCHAR *path,LPCWSTR name){
    unsigned i;DWORD n=GetModuleFileNameW(0,path,260);if(!n||n>=230)return 0;
    while(n&&path[n-1]!='\\'&&path[n-1]!='/')n--;if(!n)return 0;
    for(i=0;name[i]&&n+i<259;i++)path[n+i]=name[i];if(name[i])return 0;path[n+i]=0;return 1;
}
#endif

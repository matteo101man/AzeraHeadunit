#include "string.h"
void*memcpy(void*d,const void*s,size_t n){size_t i;for(i=0;i<n;i++)((unsigned char*)d)[i]=((const unsigned char*)s)[i];return d;}
void*memmove(void*d,const void*s,size_t n){size_t i;if((size_t)d>(size_t)s){for(i=n;i;i--)((unsigned char*)d)[i-1]=((const unsigned char*)s)[i-1];}else memcpy(d,s,n);return d;}
void*memset(void*d,int c,size_t n){size_t i;for(i=0;i<n;i++)((unsigned char*)d)[i]=(unsigned char)c;return d;}
int memcmp(const void*a,const void*b,size_t n){size_t i;for(i=0;i<n;i++){int d=((const unsigned char*)a)[i]-((const unsigned char*)b)[i];if(d)return d;}return 0;}
size_t strlen(const char*s){size_t i=0;while(s[i])i++;return i;}
int strncmp(const char*a,const char*b,size_t n){size_t i;for(i=0;i<n;i++){int d=(unsigned char)a[i]-(unsigned char)b[i];if(d||!a[i])return d;}return 0;}
int atoi(const char*s){int value=0,sign=1;while(*s==' '||*s=='\t')s++;if(*s=='-'){sign=-1;s++;}else if(*s=='+')s++;while(*s>='0'&&*s<='9'){if(value>214748364||value==214748364&&*s>'7')return sign>0?2147483647:-2147483647;value=value*10+*s++-'0';}return sign*value;}

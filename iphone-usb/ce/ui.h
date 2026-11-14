#ifndef AZERA_IPHONE_UI_H
#define AZERA_IPHONE_UI_H
typedef struct{int left,top,right,bottom;} IPRect;
typedef struct{DWORD style;void *proc;int cls,win;HANDLE instance,icon,cursor,brush;LPCWSTR menu,name;} IPClass;
typedef struct{HANDLE hwnd;DWORD msg,wp,lp,time;int x,y;} IPMessage;
typedef struct{int height,width,escapement,orientation,weight;uint8_t italic,underline,strikeout,charset,outprecision,clipprecision,quality,pitch;WCHAR face[32];} IPFont;
extern HANDLE GetModuleHandleW(LPCWSTR);
extern DWORD RegisterClassW(const void*);
extern HANDLE CreateWindowExW(DWORD,LPCWSTR,LPCWSTR,DWORD,int,int,int,int,HANDLE,HANDLE,HANDLE,void*);
extern int DefWindowProcW(HANDLE,DWORD,DWORD,DWORD);
extern BOOL DestroyWindow(HANDLE);
extern int GetMessageW(void*,HANDLE,DWORD,DWORD);
extern BOOL TranslateMessage(const void*);
extern int DispatchMessageW(const void*);
extern void PostQuitMessage(int);
extern BOOL SetWindowPos(HANDLE,HANDLE,int,int,int,int,DWORD);
extern DWORD SetTimer(HANDLE,DWORD,DWORD,void*);
extern BOOL KillTimer(HANDLE,DWORD);
extern HANDLE BeginPaint(HANDLE,void*);
extern BOOL EndPaint(HANDLE,const void*);
extern HANDLE CreateSolidBrush(DWORD);
extern int FillRect(HANDLE,const void*,HANDLE);
extern BOOL DeleteObject(HANDLE);
extern HANDLE SelectObject(HANDLE,HANDLE);
extern HANDLE CreateFontIndirectW(const void*);
extern int SetBkMode(HANDLE,int);
extern DWORD SetTextColor(HANDLE,DWORD);
extern int DrawTextW(HANDLE,LPCWSTR,int,void*,DWORD);
extern BOOL InvalidateRect(HANDLE,const void*,BOOL);
extern HANDLE CreatePen(int,int,DWORD);
extern BOOL RoundRect(HANDLE,int,int,int,int,int,int);
extern BOOL Ellipse(HANDLE,int,int,int,int);
extern HANDLE SetCapture(HANDLE);
extern BOOL ReleaseCapture(void);
extern BOOL CopyFileW(LPCWSTR,LPCWSTR,BOOL);
extern DWORD GetFileAttributesW(LPCWSTR);
#endif

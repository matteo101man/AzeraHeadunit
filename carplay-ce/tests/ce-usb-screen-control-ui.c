/* Guest UI worker exercises the public mailbox. Files record evidence only. */
static int screen_ui_request(U32 e,U32 operation){H mutex=0,mapping=0;CP_SCREEN_CONTROL_SHARED*m=0,snapshot;U32 start=GetTickCount(),r=CP_SC_STALE,locked=0,ok=0;W path[100];
 mutex=CreateMutexW(0,0,CP_SCREEN_CONTROL_LOCK);if(!mutex)goto done;mapping=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(*m),CP_SCREEN_CONTROL_MAP);if(!mapping)goto done;m=MapViewOfFile(mapping,2,0,0,sizeof(*m));if(!m)goto done;
 while(GetTickCount()-start<6000){r=WaitForSingleObject(mutex,0);if(r==0||r==0x80){locked=1;if(r==0x80)goto done;
   if(cp_screen_control_valid(m,GetTickCount())&&m->epoch==e&&m->ready){r=cp_screen_control_submit(m,m->session,m->epoch,m->generation,operation,operation,GetTickCount());if(!r){snapshot=*m;ok=1;}}
   while(locked){if(ReleaseMutex(mutex))locked=0;else Sleep(10);}if(ok)break;
  }Sleep(10);
 }
done:while(locked){if(ReleaseMutex(mutex))locked=0;else Sleep(10);}while(m){if(UnmapViewOfFile(m))m=0;else Sleep(10);}while(mapping){if(CloseHandle(mapping))mapping=0;else Sleep(10);}while(mutex){if(CloseHandle(mutex))mutex=0;else Sleep(10);}
 if(!ok)return 0;main_ui_name(path,L("\\DiskB\\usb-screen-control-submit-"),e,operation);return write(path,&snapshot,sizeof snapshot);
}

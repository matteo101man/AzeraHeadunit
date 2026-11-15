/* Only normal window messages command navigation. Mapping reads are evidence. */
static int navigation_snapshot(U32 e,U32 op){H mutex=0,map=0;CP_SCREEN_CONTROL_SHARED*m=0,snapshot;U32 at=GetTickCount(),locked=0,r,ok=0;W path[100];
 if(!ui_wait(269,(e-1)*2+op,10000)||!ui_wait(265,0,10000)||ui_value(266)||ui_value(267)||ui_value(268)!=(e-1)*2+op||!ui_value(270))return 0;
 mutex=CreateMutexW(0,0,CP_SCREEN_CONTROL_LOCK);if(!mutex)goto done;map=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(*m),CP_SCREEN_CONTROL_MAP);if(!map)goto done;m=MapViewOfFile(map,2,0,0,sizeof(*m));if(!m)goto done;
 while(GetTickCount()-at<12000){r=WaitForSingleObject(mutex,0);if(r==0||r==0x80){locked=1;if(r==0x80)goto done;
   if(cp_screen_control_valid(m,GetTickCount())&&m->epoch==e&&m->last_sequence==op&&m->last_operation==op&&m->last_result==0&&m->last_status==200&&m->known&&m->entity==(op==1?2:1)){snapshot=*m;ok=1;}
   while(locked){if(ReleaseMutex(mutex))locked=0;else Sleep(10);}if(ok)break;
  }Sleep(10);
 }
done:while(locked){if(ReleaseMutex(mutex))locked=0;else Sleep(10);}while(m){if(UnmapViewOfFile(m))m=0;else Sleep(10);}while(map){if(CloseHandle(map))map=0;else Sleep(10);}while(mutex){if(CloseHandle(mutex))mutex=0;else Sleep(10);}
 if(!ok)return 0;main_ui_name(path,L("\\DiskB\\usb-navigation-control-"),e,op);return write(path,&snapshot,sizeof snapshot);
}
static int navigation_cycle(U32 e){W path[100];U32 data[7]={0x46555a41,1,e};
 /* Cancel the held pointer through the real WndProc, then use normal footer
  * navigation. No page, control mapping or resource state is injected. */
 SendMessageW(ui_app,0x1f,0,0);if(!main_pen_wait(e,6)||ui_value(262))return 0;
 if(!ui_tap(95,448)||!ui_wait(17,0,5000)||!ui_wait(251,0,5000)||!ui_wait(258,0,5000)||!navigation_snapshot(e,1))return 0;
 data[3]=ui_value(251);data[4]=ui_value(258);data[5]=ui_value(262);data[6]=ui_value(17);main_ui_name(path,L("\\DiskB\\usb-focus-withdrawn-"),e,0);if(!write(path,data,sizeof data))return 0;
 if(!ui_tap(400,448)||!ui_wait(17,2,5000)||!ui_tap(585,273)||!ui_wait(17,20,5000)||!navigation_snapshot(e,2))return 0;return 1;
}

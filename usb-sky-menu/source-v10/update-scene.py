from pathlib import Path
SRC=Path(__file__).resolve().parent
s=(SRC/'scene.c').read_text()
s=s.replace('now-gaze_started<520','now-gaze_started<1600').replace('now-gaze_started>=520','now-gaze_started>=1600')
s=s.replace('const W *names[5]={L("AM"),L("FM"),L("SAT"),L("MEDIA"),L("OEM settings")}', 'const W *names[4]={L("AM"),L("FM"),L("SAT"),L("Bluetooth")}')
s=s.replace('for(i=0;i<5;i++){\n  int x=36', 'for(i=0;i<4;i++){\n  int x=36')
s=s.replace('i<3?30:i==4?18:27','i<3?30:22')
s=s.replace('PCM selection submitted: MEDIA.','PCM selection submitted: Bluetooth.').replace('PCM selection submitted: SETUP.','PCM selection submitted: Wi-Fi.')
s=s.replace('for(i=0;i<5;i++)if(y>=40+i*82', 'for(i=0;i<4;i++)if(y>=40+i*82')
s=s.replace('controller_source(i);break;', 'if(i==3){bluetooth_select_source();controller_status=bluetooth_request_text();}else controller_source(i);break;')
s=s.replace('selected=(selected+(w==38?4:1)+5)%5','selected=(selected+(w==38?3:1)+4)%4')
s=s.replace('controller_source(selected);','if(selected==3){bluetooth_select_source();controller_status=bluetooth_request_text();}else controller_source(selected);')
s=s.replace('selected=controller_active_source;', 'selected=controller_active_source;if(selected==3&&!bluetooth_source_active())selected=-1;')
s=s.replace('radio v7','radio v8').replace('Radio v7','Radio v10')
(SRC/'scene.c').write_text(s)
for name in ('prepare.py','build.py','wifi-launch.c','validate.py','validate-controller.py'):
 p=SRC/name;p.write_text(p.read_text().replace('v7','v8'))

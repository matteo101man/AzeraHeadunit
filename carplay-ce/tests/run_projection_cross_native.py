"""Original-ROM separate CE UI/receiver processes and vanished-client release."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=(HERE/'tests/run_touch_input_native.py').read_text()
exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace('build/touch-input-native-tests','build/projection-cross-native-tests').replace("('touch-input-'+str(time.time_ns()))","('projection-cross-'+str(time.time_ns()))").replace("'touch-input-native-host'","'projection-cross-native-host'").replace("tag='touch-input'","tag='projection-cross'").replace('azera-touch-input-boot.log','azera-projection-cross-boot.log')
source=source.replace("'hid-touch.c','touch-input.c'","'hid-touch.c','touch-input.c','projection-input.c','projection-input-owner.c'")
source=source.replace('from touch_native_compose import native as compose_native','from projection_cross_compose import native as compose_native').replace('from event_service_native_compose import peer as compose','from projection_cross_compose import peer as compose')
source=source.replace('ce-touch-window-helper.c','ce-projection-cross-helper.c')
source=source.replace('[(0,0,1),(800,480,0),(401,241,0)]','[(0,0,1),(800,480,0),(401,241,1),(401,241,0)]')
anchor="touch_arm=checked(HERE/'build/touch-input-tests/validation.json');";assert source.count(anchor)==1
source=source.replace(anchor,"pin(HERE/'tests/run_touch_input_native.py');pin(HERE/'tests/projection_cross_compose.py');projection_arm=checked(HERE/'build/projection-input-tests/validation.json');assert projection_arm['groups']==10;client_arm=checked(HERE/'build/projection-client-tests/validation.json');assert client_arm['groups']==6\n"+anchor)
# Build a separate EXE from the real frontend client and window fixture.
anchor="(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)";assert source.count(anchor)==1
source=source.replace(anchor,"""ui_dir=fixture/'ui-process';ui_dir.mkdir();(ui_dir/'collector.c').write_text(expand(HERE/'tests/ce-projection-ui-client.c'),encoding='utf-8');ui_builder=builder.replace("exe=OUT/'AzeraUsbStartupProbe.exe'","exe=OUT/'AzeraProjectionInputUI.exe'");(ui_dir/'build.py').write_text(ui_builder);subprocess.run([sys.executable,str(ui_dir/'build.py')],check=True,stdout=subprocess.DEVNULL);pin(ui_dir/'collector.c');pin(ui_dir/'build.py')
"""+anchor)
anchor="peer_source=HERE/'tests/linux-screen-setup-peer.py';";assert source.count(anchor)==1
source=source.replace(anchor,"ui_exe=share/'AzeraProjectionInputUI.exe';ui_pe=pefile.PE(str(ui_exe));assert all(d.dll.lower()==b'coredll.dll' and all(i.name in available for i in d.imports) for d in ui_pe.DIRECTORY_ENTRY_IMPORT);pin(ui_exe)\n"+anchor)
# Four commands: down/up, second down, then automatic lease-expiry all-up.
source=source.replace('[0x45565a41,1,1,3,21,1,3,3,2,2,1]','[0x45565a41,1,1,3,21,2,4,4,2,2,1]').replace('service_values[24]==3','service_values[24]==4')
start=source.index("touch_values=list(struct.unpack('<16I'");end=source.index("shutil.copyfile(log,fixture/'boot.log');",start)
source=source[:start]+"""cross=list(struct.unpack('<32I',(share/'cross-input-info.bin').read_bytes()));ui=list(struct.unpack('<32I',(share/'cross-ui-info.bin').read_bytes()))
cross_ok=cross[:3]==[0x43585a41,1,1] and cross[3] and cross[4] and cross[3]!=cross[4] and cross[5]==1 and cross[6]>=5 and cross[7:11]==[480,376,52,1] and cross[11]>=1000 and cross[12:14]==[4,0] and cross[14:23]==[0,1,1,1,1,1,1,1,1] and cross[23:32]==[3,2,0,1,1,1,0,64,1]
ui_ok=ui[:3]==[0x43555a41,1,1] and ui[3]==cross[4] and ui[4:24]==[900,71,1,3,2,1,1,1,3,1,1,88,3,1,64,1,1,1,1,0] and ui[24]>0 and ui[25:27]==[1,1] and not any(ui[27:])
passed=passed and cross_ok and ui_ok;report.update(passed=bool(passed),crossInputResults=cross,uiClientResults=ui,nativeCEWindowMessagesTested=bool(ui_ok),nativeNamedInputMappingTested=bool(cross_ok),actualCrossProcessMappingTested=bool(cross_ok and ui_ok),vanishedUILeaseReleased=bool(cross_ok and ui_ok),nativeUIInputRouted=False,scope='Original-ROM separate CE UI and receiver processes. Production frontend client opens the named mapping/mutex, queues real CE window messages and closes its first client lifetime. A second client queues down and deliberately exits without close/leave/up; the receiver expires its lease after at least 1000ms and sends all-up over the paired encrypted TCP event channel. Four verified HID commands, out-of-order replies, pipelined/split event requests, timing sync, six authenticated H264 frames and full teardown with two unanswered commands plus partial event input. Synthetic credentials/time, Ethernet bridge and PC decode. Normal GMarket projection UI, CE playback/audio, display/HID advertising, MFi and physical phone/car acceptance remain open.')
"""+source[end:]
exec(compile(source,str(Path(__file__)),'exec'))

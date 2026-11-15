"""Actual input owner, frontend capture and resource retirement evidence."""
assert proof['nativeMainWindowEncryptedHIDOverUSB'] and proof['heldContactAtUnplug'] and not proof['productionHIDAdvertised'] and proof['phoneAcknowledgedTouchReports']==19
long_peer=HERE/'build/mfi-long-tests';peer_meta=json.loads((long_peer/'reference-build.json').read_text())
assert peer_meta['passed'] and peer_meta['lifetimeSeconds']==480 and peer_meta['onlyFixtureLifetimeExtended'] and peer_meta['upstreamHandlerUnmodified'] and not peer_meta['realCredentialsUsed']
for n,h in peer_meta['sourceSHA256'].items():assert sha(ROOT/n)==h,n
assert sha(long_peer/'mfi-reference.exe')==peer_meta['executableSHA256']
assert (long_peer/'mfi-reference-long.rs').read_text()==(HERE/'tests/mfi-reference.rs').read_text().replace('Duration::from_secs(180)','Duration::from_secs(480)')
for name,groups in [('touch-input',8),('projection-input',10),('projection-bound',4)]:
 p=HERE/'build'/f'{name}-tests/validation.json';j=json.loads(p.read_text());assert j['passed'] and j['compiledARM'] and j['groups']==groups
 for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n
 assert sha(p.parent/'harness.elf')==j['armSHA256']
ui_root=ROOT/'usb-sky-menu/source-replacement';p=ui_root/'build/carplay-touch-tests/validation.json';j=json.loads(p.read_text());assert j['passed'] and j['compiledARM'] and j['groups']==4
for n,h in j['source_sha256'].items():assert sha(ui_root/n)==h,n
assert sha(ui_root/'validate-carplay-touch.py')==j['producerSHA256'] and sha(ui_root/'build/phone-ui-tests/collector.elf')==j['fixtureELFSHA256']
for epoch in [1,2,3]:
 r=raw(f'usb-main-input-state-{epoch}.bin');u=raw(f'usb-touch-ui-state-{epoch}.bin');live=int(epoch==3)
 assert r==proof['mainInputRecords'][epoch-1] and u==proof['mainPenRecords'][epoch-1]
 assert r[:4]==[0x48545a41,1,epoch,1] and r[4:10]==[5+live,6+live,6+live,(1<<(6+live))-1,live,0]
 assert r[10]==proof['ResidentResults'][7] and r[11:25]==[1,600,360,100,60,800,480,376,52,480,1,1,1,1] and r[25:28]==[1,0,5+live] and r[28]>=1 and r[29:32]==[109,5+live,1]
 assert u[:5]==[0x55545a41,1,epoch,1,6+live] and u[5]>0 and u[6:10]==[1,1,live,1] and not any(u[10:])
 if epoch>1:assert u[5]>proof['mainPenRecords'][epoch-2][5]
assert 'cp_projection_input_owner_apply(&main_projection' in receiver_source and 'cp_touch_input_step(&main_projection.touch' in receiver_source
assert 'if(main_work_pending)' in receiver_source and 'main_work_applied' in receiver_source
assert 'main_touch_finish();' in receiver_source and 'while(!main_input_unlock())' in receiver_source
assert 'main_pen_message(0x201' in guest and 'main_pen_message(0x202' in guest and 'main_pen_stage(e,i)' in guest
assert 'cp_projection_input_submit' not in guest

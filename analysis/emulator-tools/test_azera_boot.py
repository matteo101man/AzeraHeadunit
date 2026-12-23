"""Bounded, offline test of the local memory-map port using the owner's ROM."""
from pathlib import Path
import subprocess, json, shutil, hashlib, argparse, time, os, sys
ROOT = Path(__file__).resolve().parents[2]
TOOLS = ROOT/'analysis'/'emulator-tools'
HOST = TOOLS/'cerf-source'/'build'/'Release'/'Win32'
DEVICE = HOST/'devices'/'azera-test'

def run(tag='ported', guest_additions=False, application=False, seconds=40, startup="media", readonly_maps=False, map_primary=None, micom_preview=False, window_probe=False, capture_frames=False, input_script=None, control_path=None, cancel_event=None, pcm_preview=False, homebrew_folder=None, ce_helper=None, stop_on_private_exception=False, private_completion_marker=None, readonly_asr_root=None, usb_startup_test_root=None, usb_startup_positive_control=False, extra_logs=(), microphone_fixture=False, private_rom_image=None):
    if microphone_fixture and (application or not usb_startup_test_root or not usb_startup_positive_control):
        raise ValueError('Synthetic microphone requires the private emulator-only USB probe')
    if any(category!='PERIPH' for category in extra_logs):
        raise ValueError('Only the bounded PERIPH diagnostic log extension is supported')
    if private_completion_marker is not None and (not isinstance(private_completion_marker,(tuple,list)) or len(private_completion_marker)!=2):
        raise ValueError('private_completion_marker must contain a UTF-16 file path and marker text')
    assert (HOST/'cerf.exe').is_file(), 'Build the experimental CERF executable first'
    DEVICE.mkdir(parents=True, exist_ok=True)
    source = ROOT/'analysis'/'firmware'/'original-os.nb0'
    assert hashlib.sha256(source.read_bytes()).hexdigest()=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
    rom_source=source
    if private_rom_image:
        # Explicit disposable firmware experiment, never a normal app boot.
        assert usb_startup_test_root and usb_startup_positive_control and guest_additions and not application
        fixture_root=Path(usb_startup_test_root).resolve()
        assert fixture_root.is_relative_to(TOOLS.parent/'prototypes/usb-startup')
        rom_source=Path(private_rom_image).resolve()
        assert rom_source.is_file() and rom_source.is_relative_to(fixture_root.parent)
        assert rom_source.stat().st_size==source.stat().st_size
    shutil.copyfile(rom_source, DEVICE/'original-os.nb0')
    if guest_additions:
        # Official CERF 6.7 release guest drivers, never an owner firmware edit.
        for arch in ('arm','arm_thumb'):
            target=HOST/'ce_apps'/arch
            target.mkdir(parents=True,exist_ok=True)
            for name in ('cerf_guest.dll','cerf_guest_stub.dll'):
                shutil.copyfile(TOOLS/'cerf-6.7'/'ce_apps'/arch/name,target/name)
    additions={'enabled':guest_additions}
    if usb_startup_test_root:
        # Disposable USB-only fixture. Normal boot tests intentionally supply no
        # host autorun: emulator injection must not be called firmware autorun.
        assert guest_additions and not application
        usb_fixture=Path(usb_startup_test_root).resolve()
        assert usb_fixture.is_dir() and usb_fixture.is_relative_to(TOOLS.parent/'prototypes/usb-startup')
        additions.update(share_folder=str(usb_fixture),shared_folder_mount_point='DiskB')
        if readonly_asr_root:
            if readonly_maps:
                raise ValueError('ASR backup and map roots must be tested separately')
            asr_root=Path(readonly_asr_root).resolve()
            if not (asr_root/'ASR_DB').is_dir():
                raise ValueError('Read-only ASR root must contain ASR_DB')
            (usb_fixture/'__maps_DiskA2').mkdir(exist_ok=True)
            additions['azera_readonly_map_folder']=str(asr_root)
        if readonly_maps:
            maps=ROOT/'My Device'/'DiskA2'
            assert maps.is_dir()
            (usb_fixture/'__maps_DiskA2').mkdir(exist_ok=True)
            additions['azera_readonly_map_folder']=str(maps.resolve())
            primary=ROOT/'Azera-map-backup'/'Run00000001'/'NA_LE.hafp'
            if primary.is_file(): additions['azera_readonly_map_primary']=str(primary.resolve())
        if usb_startup_positive_control:
            additions['autorun']=[r'\DiskB\AzeraUsbStartupProbe.exe']
    elif usb_startup_positive_control:
        raise ValueError('Positive control requires a disposable USB fixture')
    staged_homebrew=None
    if application:
        assert guest_additions
        if readonly_asr_root and readonly_maps:
            raise ValueError('ASR backup and map roots must be tested separately')
        homebrew_source=Path(homebrew_folder).resolve() if homebrew_folder else ROOT/'usb-sky-menu'/'AzeraSkyMenu'
        share=TOOLS/'virtual-DiskA'
        if not share.exists():
            shutil.copytree(ROOT/'My Device'/'DiskA',share)
        # Restore this disposable path before each run; a preceding adapter
        # startup test must not silently change later OEM boot tests.
        shutil.copyfile(ROOT/'My Device/DiskA/application/BT/btNeoP.exe',share/'application/BT/btNeoP.exe')
        if readonly_asr_root:
            asr_root=Path(readonly_asr_root).resolve()
            if not (asr_root/'ASR_DB').is_dir():
                raise ValueError('Read-only ASR root must contain ASR_DB')
            (share/'__maps_DiskA2').mkdir(exist_ok=True)
            # Reuse the existing host-enforced read-only external-volume alias.
            additions['azera_readonly_map_folder']=str(asr_root)
        # Adapt only the disposable guest config to the single-mount guest driver.
        # The host resolves the alias directly to original files, enforcing reads only.
        nav_config=share/'application'/'NAVI'/'NaviCfg.inf'
        original_config=ROOT/'My Device'/'DiskA'/'application'/'NAVI'/'NaviCfg.inf'
        data=original_config.read_bytes()
        if readonly_maps:
            maps=ROOT/'My Device'/'DiskA2'
            assert maps.is_dir()
            (share/'__maps_DiskA2').mkdir(exist_ok=True)
            additions['azera_readonly_map_folder']=str(maps.resolve())
            primary=ROOT/'Azera-map-backup'/'Run00000001'/'NA_LE.hafp'
            if primary.is_file(): additions['azera_readonly_map_primary']=str(primary.resolve())
            data=data.replace(b'/DiskA2/',b'/DiskA/__maps_DiskA2/')
            if map_primary:
                assert map_primary in ('NA_LE.hafp01','NA_LE.hafp02')
                assert (maps/'MAP'/'MAPDATA'/map_primary).is_file()
                data=data.replace(b'NA_LE.hafp',map_primary.encode('ascii'))
        nav_config.write_bytes(data)
        additions.update({'share_folder':str(share),
            'shared_folder_mount_point':'DiskA',
            'autorun':([r'\DiskA\application\UComH_New.exe',r'\DiskA\application\AV\HGAMedia.exe'] if startup in ('hyundai','navigation','navigation-first') else [r'\DiskA\application\UComH_New.exe' if startup=='controller' else r'\DiskA\application\AV\HGAMedia.exe'])})
        if startup in ('homebrew','homebrew-test'):
            target=share/'__homebrew_test'
            target.mkdir(exist_ok=True)
            name='AzeraSkyMenuTest.exe' if startup=='homebrew-test' else 'AzeraSkyMenu.exe'
            shutil.copyfile(homebrew_source/'AzeraSkyMenu.exe',target/name)
            if (homebrew_source/'AzeraScene.dll').is_file():
                shutil.copyfile(homebrew_source/'AzeraScene.dll',target/'AzeraScene.dll')
            staged_homebrew=target/name
            additions['autorun']=[str(Path(r'\DiskA\__homebrew_test')/name)]
        if startup=='navigation-controller':
            # Bring up navigation before the controller's real peripheral
            # handshake can automatically launch Media. No OEM binary edits.
            additions['autorun']=[r'\DiskA\application\Navi\HMA2Navi.exe',
                                  r'\DiskA\application\UComH_New.exe']
        if startup=='controller-plugin':
            stage_command=[sys.executable,str(TOOLS/'build_menu_preview.py'),'--dll',str(homebrew_source/'MatMessage.dll')]
            if (homebrew_source/'AzeraScene.dll').is_file():
                stage_command+=['--scene',str(homebrew_source/'AzeraScene.dll')]
            if ce_helper: stage_command+=['--ce-helper',str(Path(ce_helper).resolve())]
            subprocess.run(stage_command,check=True,
                           capture_output=True,timeout=120)
            # Only in the emulator: stage the candidate into a new RAM
            # directory so the unmodified OEM optional DLL path can load it.
            target=share/'__homebrew_test'
            target.mkdir(exist_ok=True)
            (target/'emulator-only.txt').write_text('Azera emulator RAM staging fixture\n')
            shutil.copyfile(homebrew_source/'MatMessage.dll',target/'MatMessage.dll')
            if (homebrew_source/'AzeraScene.dll').is_file():
                shutil.copyfile(homebrew_source/'AzeraScene.dll',target/'AzeraScene.dll')
            if ce_helper: shutil.copyfile(ce_helper,target/'AzeraDesktop.exe')
            staged_homebrew=target/'MatMessage.dll'
            shutil.copyfile(TOOLS/'menu-preview/native/AzeraMenuPreviewStage.exe',target/'AzeraMenuPreviewStage.exe')
            additions['autorun']=[r'\DiskA\__homebrew_test\AzeraMenuPreviewStage.exe',
                                  r'\DiskA\application\UComH_New.exe']
        if startup=='isv-stage':
            # Emulator only: a stager copies a G Market install into a new RAM
            # \DiskA3 (only \DiskA is mounted) and then starts the ORIGINAL
            # UComH_New.exe, which launches the factory PATH_Isv slot itself.
            assert (share/'__gmarket_isv'/'emulator-only.txt').is_file()
            additions['autorun']=[r'\DiskA\__gmarket_isv\GMarketIsvStage.exe']
        if startup=='audio-probe':
            # Emulator only: the read-only audio path probe (install/audio_probe.c) on the original ROM.
            assert (share/'__aprobe'/'audio_probe.exe').is_file()
            additions['autorun']=[r'\DiskA\__aprobe\audio_probe.exe']
        if startup=='bt-takeover':
            # Emulator only (install/tests/run_bt_native.py): GMarketBoot's
            # Bluetooth takeover against the ORIGINAL HGaPcomH/btNeoP, which a
            # UComH stand-in starts after the takeover has locked btNeoP.exe.
            assert (share/'__bttake'/'emulator-only.txt').is_file()
            additions['autorun']=[r'\DiskA\__bttake\BtTakeTest.exe']
        if startup in ('bluetooth-bridge','bluetooth-owner-startup'):
            # Explicit isolated derived owner. No OEM startup controller or
            # factory Bluetooth process is launched in parallel by this fixture.
            assert ce_helper and homebrew_folder
            target=share/'__btbridge';target.mkdir(exist_ok=True)
            for name in ('btNeoP.exe','ABH.dll','AbProbe.exe'):
                shutil.copyfile(homebrew_source/name,target/name)
            for relative in ('application/BT/BTDB.dll','application/BT/sqlite.dll',
                             'Shared/osapi.dll','Shared/ewclass.dll','Shared/hmi.dll'):
                shutil.copyfile(ROOT/'My Device/DiskA'/relative,target/Path(relative).name)
            additions['autorun']=[r'\DiskA\__btbridge\AbProbe.exe']
            if startup=='bluetooth-owner-startup':
                # Disposable copies only: same path used by original supervisor.
                shutil.copyfile(homebrew_source/'btNeoP.exe',share/'application/BT/btNeoP.exe')
                shutil.copyfile(homebrew_source/'ABH.dll',share/'application/BT/ABH.dll')
                shutil.copyfile(homebrew_source/'AbStartupProbe.exe',target/'AbStartupProbe.exe')
                additions['autorun']=[r'\DiskA\__btbridge\AbStartupProbe.exe']
    if application and startup in ('navigation','navigation-first'):
        additions['autorun'].append(r'\DiskA\application\Navi\HMA2Navi.exe')
        if startup=='navigation-first':
            additions['autorun'][1],additions['autorun'][2]=additions['autorun'][2],additions['autorun'][1]
    if window_probe:
        assert application and guest_additions
        target=share/'__homebrew_test'
        target.mkdir(exist_ok=True)
        shutil.copyfile(TOOLS/'window-probe/native/AzeraWindowProbe.exe',target/'AzeraWindowProbe.exe')
        additions['autorun'].append(r'\DiskA\__homebrew_test\AzeraWindowProbe.exe')
    (DEVICE/'cerf-user.json').write_text(json.dumps({'board':{'id':'omap_3530_evm',
        'configurable_screen_width':800,'configurable_screen_height':480},
        'rom':{'primary':'original-os.nb0'},'network':{'enabled':False},
        'guest_additions':additions}, indent=2))
    # No automatic downloads of third-party ROM bundles.
    config={'device':'azera-test','bundle_repositories':[],
            'video_driver_names_for_guest_additions':['ddi.dll','ddi_tievm3530.dll']}
    (HOST/'cerf.json').write_text(json.dumps(config,indent=2))
    command=[str(HOST/'cerf.exe'),'--device=azera-test','--board-id=omap_3530_evm',
        '--rom-primary=original-os.nb0','--disable-network',
        '--boot=cold','--no-focus',f'--timeout={seconds}','--log=BOOT,BOARD,NKDBG,CAUTION,GUEST_HOST,GUEST'+''.join(','+category for category in extra_logs),'--flush-outputs','--log-file=azera-boot.log']
    timed_out=False
    fatal_reported=False
    private_exception=False
    # Hide only the console window; guest rendering remains the emulator's job.
    environment=os.environ.copy()
    environment.pop('CERF_AZERA_MICOM_PREVIEW',None)
    environment.pop('CERF_AZERA_CAPTURE_FRAMES',None)
    environment.pop('CERF_AZERA_CONTROL_FILE',None)
    environment.pop('CERF_AZERA_PCM_PREVIEW',None)
    environment.pop('CERF_AZERA_MICROPHONE_FIXTURE',None)
    if microphone_fixture: environment['CERF_AZERA_MICROPHONE_FIXTURE']='1'
    if pcm_preview: environment['CERF_AZERA_PCM_PREVIEW']='1'
    scheduled=[]; sent=[]; control_file=None
    if input_script or control_path:
        scheduled=sorted(json.loads(Path(input_script).read_text()),key=lambda row:row['at']) if input_script else []
        for row in scheduled:
            assert isinstance(row['at'],(int,float)) and 0<=row['at']<seconds
            assert row['action'] in ('RADIO','NAVI','CLOCK','PENDOWN','PENUP')
            assert micom_preview or row['action'].startswith('PEN'), 'Display selection requires the explicit Micom preview'
            if row['action'].startswith('PEN'):
                assert isinstance(row['x'],int) and isinstance(row['y'],int)
                assert 0<=row['x']<800 and 0<=row['y']<480
        control_file=Path(control_path) if control_path else TOOLS/f'azera-{tag}-control-{time.time_ns()}.txt'
        control_file.write_text('')
        environment['CERF_AZERA_CONTROL_FILE']=str(control_file.resolve())
    frames=None
    if capture_frames:
        frames=TOOLS/f'azera-{tag}-frames-{time.time_ns()}'
        frames.mkdir()
        environment['CERF_AZERA_CAPTURE_FRAMES']=str(frames.resolve())
    if micom_preview: environment['CERF_AZERA_MICOM_PREVIEW']='1'
    process=subprocess.Popen(command,cwd=HOST,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,env=environment,
        creationflags=subprocess.CREATE_NO_WINDOW)
    log=HOST/'azera-boot.log'
    started=time.time()
    deadline=time.monotonic()+seconds+5
    private_complete=False
    while True:
        if cancel_event is not None and cancel_event.is_set():
            process.terminate()
            output,_=process.communicate(timeout=5)
            break
        elapsed=time.time()-started
        if scheduled and elapsed>=scheduled[0]['at']:
            row=scheduled.pop(0)
            action=row['action']
            payload=f'{len(sent)+1} {action}'
            if action.startswith('PEN'): payload+=f" {row['x']} {row['y']}"
            staging=control_file.with_suffix('.pending')
            staging.write_text(payload+'\n')
            # The Windows emulator briefly opens this file while polling.
            # Preserve atomic commands and retry a transient sharing lock.
            for attempt in range(20):
                try:
                    os.replace(staging,control_file)
                    break
                except PermissionError:
                    if attempt==19:
                        process.terminate()
                        process.communicate(timeout=5)
                        raise
                    time.sleep(0.05)
            sent.append(dict(row,sentAt=elapsed))
        try:
            output,_=process.communicate(timeout=1)
            break
        except subprocess.TimeoutExpired:
            tail=log.read_text(errors='replace')[-2000:] if log.exists() else ''
            fatal_reported='CERF is halting (fatal code' in tail
            if stop_on_private_exception and log.exists():
                private_exception=any("Exception '" in line and "'AzeraSkyMenu.exe'" in line
                    for line in log.read_text(errors='replace')[-100000:].splitlines())
            private_complete=False
            if private_completion_marker is not None:
                marker_path, marker_text=private_completion_marker
                marker_path=Path(marker_path)
                if marker_path.exists() and marker_path.stat().st_mtime >= started:
                    private_complete=marker_text in marker_path.read_text(encoding='utf-16', errors='replace')
            if fatal_reported or private_exception or private_complete or time.monotonic() >= deadline:
                timed_out=not (fatal_reported or private_exception or private_complete)
                process.terminate()
                output,_=process.communicate(timeout=10)
                break
    if log.exists(): shutil.copyfile(log,TOOLS/f'azera-{tag}-boot.log')
    image=DEVICE/'live_state.png'
    fresh_image=image.exists() and image.stat().st_mtime >= started
    if fresh_image: shutil.copyfile(image,TOOLS/f'azera-{tag}-screen.png')
    (TOOLS/f'azera-{tag}-console.txt').write_bytes(output)
    report={'host':str(HOST/'cerf.exe'),'exitCode':process.returncode,
            'stoppedAfterDeadline':timed_out,'timeoutSeconds':seconds,'freshScreenshot':fresh_image,'guestAdditions':guest_additions,'network':False,
            'fatalReported':fatal_reported,'applicationRequested':application,'startup':startup,
            'stoppedOnPrivateException':private_exception,
            'stoppedOnPrivateCompletion':private_complete,
            'readonlyMaps':readonly_maps,'mapsCopied':False,
            'readonlyASRRoot':str(Path(readonly_asr_root).resolve()) if readonly_asr_root else None,
            'simulatedMicom':micom_preview,
            'nativePcmHostMirror':pcm_preview,
            'syntheticMicrophoneFixture':microphone_fixture,
            'homebrewSource':str(homebrew_source) if application else None,
            'stagedHomebrewSha256':hashlib.sha256(staged_homebrew.read_bytes()).hexdigest() if staged_homebrew else None,
            'stagedCEHelperSha256':hashlib.sha256((share/('__btbridge/AbProbe.exe' if startup=='bluetooth-bridge' else '__btbridge/AbStartupProbe.exe' if startup=='bluetooth-owner-startup' else '__homebrew_test/AzeraDesktop.exe')).read_bytes()).hexdigest() if ce_helper else None,
            'windowProbe':window_probe,
            'capturedFrames':str(frames) if frames else None,
            'controlFile':str(control_file) if control_file else None,
            'scheduledInputSent':sent,
            'diagnosticMapPrimary':map_primary,
            'guestAbi':'CERF 6.7 (90987af)' if guest_additions else None,
            'usbStartupTestRoot':str(usb_fixture) if usb_startup_test_root else None,
            'usbStartupHostInjectedPositiveControl':usb_startup_positive_control,
            'romSha256':hashlib.sha256((DEVICE/'original-os.nb0').read_bytes()).hexdigest(),
            'originalROMSha256':hashlib.sha256(source.read_bytes()).hexdigest(),
            'privateROMImage':str(rom_source) if private_rom_image else None}
    (TOOLS/f'azera-{tag}-boot-result.json').write_text(json.dumps(report,indent=2)+'\n')
    if map_primary:
        nav_config.write_bytes(original_config.read_bytes().replace(b'/DiskA2/',b'/DiskA/__maps_DiskA2/'))
    print(json.dumps(report,indent=2))
    if log.exists(): print('\n'.join(log.read_text(errors='replace').splitlines()[-35:]))
    return report

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--tag',default='ported')
    parser.add_argument('--guest-additions',action='store_true')
    parser.add_argument('--application',action='store_true')
    parser.add_argument('--readonly-maps',action='store_true')
    parser.add_argument('--micom-preview',action='store_true',help='Experimental simulated parked-car Micom peripheral; not captured car responses')
    parser.add_argument('--window-probe',action='store_true',help='Read-only native CE window geometry diagnostic')
    parser.add_argument('--capture-frames',action='store_true',help='Save native framebuffer snapshots every half second')
    parser.add_argument('--pcm-preview',action='store_true',help='Mirror bounded native PCM selections to PC speakers; does not emulate the car DSP')
    parser.add_argument('--input-script',help='JSON schedule of simulated display selection and pointer input')
    parser.add_argument('--homebrew-folder',help='Candidate native app/plugin folder to stage only in the disposable emulator')
    parser.add_argument('--map-primary',choices=('NA_LE.hafp01','NA_LE.hafp02'),help='Diagnostic only: override the disposable navigation configuration')
    parser.add_argument('--seconds',type=int,default=40)
    parser.add_argument('--startup',choices=('media','controller','controller-plugin','hyundai','navigation','navigation-first','navigation-controller','homebrew','homebrew-test'),default='media')
    options=parser.parse_args()
    assert options.tag.replace('-','').isalnum(), 'Use an alphanumeric log tag'
    assert 1 <= options.seconds <= 600
    assert not options.map_primary or options.readonly_maps
    run(options.tag,options.guest_additions,options.application,options.seconds,options.startup,options.readonly_maps,options.map_primary,options.micom_preview,options.window_probe,options.capture_frames,options.input_script,pcm_preview=options.pcm_preview,homebrew_folder=options.homebrew_folder)

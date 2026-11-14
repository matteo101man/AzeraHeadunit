"""Local desktop workbench; never accesses the car or physical USB drives."""
from pathlib import Path
import argparse, json, threading, webbrowser, urllib.request
from flask import Flask, request, jsonify, send_from_directory
from werkzeug.exceptions import HTTPException
from resources import build as extract, OUT
from runtime import Runtime, ROOT
from native_preview import preview as native_preview
import project

WEB = ROOT/'desktop-emulator'/'web'
app = Flask(__name__, static_folder=None)
app.config['MAX_CONTENT_LENGTH'] = 256*1024
lock = threading.Lock()
runtime = None
@app.before_request
def local_only():
    if request.host not in ('127.0.0.1:8765', 'localhost:8765'):
        return jsonify(error='Use the local workbench address'), 403
    if request.method=='POST' and (request.headers.get('Sec-Fetch-Site')=='cross-site' or
        request.headers.get('Origin') not in (None, 'http://127.0.0.1:8765', 'http://localhost:8765')):
        return jsonify(error='Cross-origin request rejected'), 403

@app.errorhandler(Exception)
def error(exc):
    return jsonify(error=str(exc)), exc.code if isinstance(exc, HTTPException) else 400

@app.get('/api/status')
def status():
    return jsonify(name='Azera desktop workbench', version=1, fullFirmwareBoot=False)

@app.get('/api/firmware/status')
def firmware_status(): return jsonify(native_preview.status())

@app.post('/api/firmware/start')
def firmware_start():
    data=request.get_json() or {}
    return jsonify(native_preview.start(mode=data.get('mode','firmware')))

@app.post('/api/firmware/stop')
def firmware_stop(): return jsonify(native_preview.stop())

@app.post('/api/firmware/input')
def firmware_input():
    data=request.get_json() or {}
    action=data.get('action')
    if action=='TAP': result=native_preview.tap(data.get('x'),data.get('y'))
    else: result=native_preview.command(action,data.get('x'),data.get('y'))
    return jsonify(result)

@app.get('/api/firmware/screen.png')
def firmware_screen():
    if not native_preview.status()['imageReady']:
        return jsonify(error='The native firmware is still booting'), 503
    response=app.response_class(native_preview.image.read_bytes(),mimetype='image/png')
    response.headers['Cache-Control']='no-store'
    return response

@app.get('/api/project')
def get_project():
    return jsonify(project.load())

@app.post('/api/build')
def compile_project():
    global runtime
    data = project.validate(request.get_json())
    with lock:
        dll = project.build(data)
        candidate = Runtime(dll)
        project.save(data)
        runtime = candidate
        return jsonify(runtime.snapshot())

@app.post('/api/reset')
def reset():
    global runtime
    choice = (request.get_json() or {}).get('mode', 'project')
    if choice not in ('project', 'installed'): raise ValueError('Unknown preview mode')
    dll = (ROOT/'usb-menu-app'/'AzeraMenuApp'/'MatMessage.dll') if choice=='installed' else ROOT/'desktop-emulator'/'native'/'MatMessage.dll'
    with lock:
        if not dll.exists(): dll = project.build(project.load())
        runtime = Runtime(dll)
        return jsonify(runtime.snapshot())

@app.post('/api/click')
def click():
    with lock:
        if runtime is None: raise ValueError('Start the ARM preview first')
        return jsonify(runtime.click(int(request.get_json()['hwnd'])))

@app.get('/api/snapshot')
def snapshot():
    with lock:
        return jsonify(runtime.snapshot() if runtime else {'windows': []})

@app.get('/api/source')
def source():
    path = project.GENERATED/'plugin.c'
    return app.response_class(path.read_text(encoding='utf-8') if path.exists() else project.generate(project.load()), mimetype='text/plain')

@app.get('/<path:path>')
def files(path): return send_from_directory(WEB, path)

@app.get('/')
def index(): return send_from_directory(WEB, 'index.html')

if __name__=='__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--open', action='store_true')
    parser.add_argument('--extract', action='store_true')
    args = parser.parse_args()
    try:
        with urllib.request.urlopen('http://127.0.0.1:8765/api/status', timeout=1) as response:
            if json.load(response).get('name')=='Azera desktop workbench':
                if args.open: webbrowser.open('http://127.0.0.1:8765')
                print('Workbench already running at http://127.0.0.1:8765')
                raise SystemExit(0)
    except (OSError, ValueError): pass
    if args.extract or not (OUT/'catalog.json').exists(): extract()
    if not project.PROJECT.exists(): project.save(project.DEFAULT)
    if args.open: threading.Timer(1.5, lambda: webbrowser.open('http://127.0.0.1:8765')).start()
    print('Azera workbench: http://127.0.0.1:8765 ; Ctrl+C stops the local server.')
    app.run(host='127.0.0.1', port=8765, debug=False, threaded=True)

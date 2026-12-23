"""Decode an AzeraIPhone mirror capture (IPMirror header + capture records).

Prints the handshake summary and, with --h264 OUT, rebuilds an Annex-B H.264
elementary stream from the fully captured video frames so it can be played or
measured on a PC (for example: ffprobe OUT). Reads local files only.
"""
import struct,sys,json,argparse
FIELDS=('magic size generation state error steps config_count active_config qt_config qt_interface ep_in ep_out '
        'enable_count session display_w display_h clear_halt width height codec profile level pings syncs asyns feeds '
        'eats rels unknown feed_bytes max_feed start_tick first_feed_tick last_feed_tick end_tick rx_bytes tx_frames '
        'capture_used capture_records capture_truncated last_usb_error mux_values').split()
LOG_AT=4*(len(FIELDS)+5);LOG_MAX=48
HEADER=LOG_AT+4+LOG_MAX*16
EVENTS={1:'attach',2:'set_configuration',3:'enable_request_out',4:'phone_detached',5:'no_detach_10s',6:'session_start',7:'session_end',8:'get_mode',9:'set_mode_valeria',10:'borrowed_trust',11:'tls_session',12:'enable_not_submitted',13:'usbmux_connect',14:'archive_failed',15:'qt_resync',16:'qt_silent'}
TRUST={0:'no HostID file',1:'no usbmux',2:'QueryType/mux failed',3:'StartSession failed',4:'InvalidHostID',5:'lockdown error',6:'session, no TLS',7:'recognized; TLS required',8:'TLS handshake failed',9:'TLS session open',10:'making car identity',11:'Trust prompt showing',12:'phone locked (pairing)',13:'Do not Trust tapped',14:'pairing failed',15:'paired and saved'}
MUX_STAGES={1:'mux endpoints',2:'open IN pipe',3:'open OUT pipe',4:'hello write',5:'hello read',6:'version validation',7:'v2 setup write',8:'SYN write',9:'SYN reply read',10:'phone RST/refused',11:'SYN reply validation',12:'ACK write',13:'connected',14:'lockdown request write',15:'lockdown reply read',16:'reply ACK write'}
TLS_STAGES={1: 'pair key parsing', 2: 'ClientHello build', 3: 'ClientHello send', 4: 'record header read', 5: 'record header validation', 6: 'record body read', 7: 'record authentication', 8: 'ServerHello', 9: 'server certificate', 10: 'ServerKeyExchange', 11: 'CertificateRequest', 12: 'ServerHelloDone', 13: 'client certificate send', 14: 'ClientKeyExchange', 15: 'key derivation', 16: 'CertificateVerify', 17: 'client ChangeCipherSpec', 18: 'client Finished', 19: 'server ChangeCipherSpec', 20: 'server Finished', 21: 'Finished verification', 22: 'handshake complete', 23: 'server alert', 24: 'handshake message framing',25:'random provider'}
MUX_STAGES.update({100+k:v for k,v in TLS_STAGES.items()})
MUX_STAGES.update({21:"TLS write",22:"TLS header read",23:"TLS body read",24:"TLS reply ACK",25:"TLS port reset",26:"TLS ACK limit"})
STEPS=['ping','cwpa','afmt','cvrp','clok','time','feed','stop','rels','unknown_sync']
STATES={10:'enabling',11:'streaming',12:'done',7:'fault'}
ERRORS={0x2120:'capture config present but not selected; registry value must match qt_config',0x2121:'enable sent, phone did not re-enumerate',
        0x2122:'enable limit reached without a capture config',0x2123:'enable request failed',0x2124:'CE interface cache mismatch / clear-halt stuck',
        0x2125:'pipe open failed',0x2126:'read failed or phone detached mid-session',0x2127:'malformed or oversized frame',0x2128:'write failed',
        0x2129:'shared memory unavailable',0x212a:'no video frame within 20 s',0x212b:'SET_MODE not submitted: trust transport abandoned or detached'}
def tag(b):return b[::-1].decode('latin1')
def atoms(b,at,end):
    while at+8<=end:
        n=struct.unpack_from('<I',b,at)[0]
        if n<8 or at+n>end:return
        yield tag(b[at+4:at+8]),at,n;at+=n
def avcc(b):
    """SPS/PPS from the first avcC record (inside a 'datv' value)."""
    i=b.find(b'vtad')
    while i>=0:
        if i+11<len(b) and b[i+4]==1:
            p=i+4;nsps=b[p+5]&31;q=p+6;sps=[];pps=[]
            try:
                for _ in range(nsps):n=struct.unpack_from('>H',b,q)[0];sps.append(b[q+2:q+2+n]);q+=2+n
                npps=b[q];q+=1
                for _ in range(npps):n=struct.unpack_from('>H',b,q)[0];pps.append(b[q+2:q+2+n]);q+=2+n
                if sps and pps:return sps,pps,(b[p+4]&3)+1
            except (struct.error,IndexError):pass
        i=b.find(b'vtad',i+4)
    return None
def decode(raw,h264=None):
    head=dict(zip(FIELDS,struct.unpack_from('<%dI'%len(FIELDS),raw)))
    if head['magic']!=0x314d4941:raise ValueError('not a mirror capture')
    log=[]
    if len(raw)>=LOG_AT+4:
        for i in range(min(struct.unpack_from('<I',raw,LOG_AT)[0],LOG_MAX)):
            t,e,a,b=struct.unpack_from('<4I',raw,LOG_AT+4+16*i);code=e&0xffff;row={'tick':t,'generation':e>>16,'event':EVENTS.get(code,code)}
            if code==1:row.update(configs=a&255,active=a>>8&255,capture_config=a>>16&255,capture_active=a>>24,mux_configs=[c for c in range(32) if b>>c&1])
            elif code==2:row.update(value=a,completed=bool(b&255),usb_error=hex(b>>8))
            elif code==3:row.update(completed=bool(a&255),usb_error=hex(a>>8),elapsed_ms=b)
            elif code==4:row.update(after_ms=a)
            elif code==6:row.update(capture_config=a,display=f'{b>>16}x{b&0xffff}')
            elif code==7:row.update(frames=a,steps=hex(b))
            elif code==8:row.update(mode_bytes=list(a.to_bytes(4,'little')),completed=bool(b&255),returned=b>>8&255,usb_error=hex(b>>16))
            elif code==9:row.update(completed=bool(a&255),reply=a>>8&255,returned=a>>16,usb_error=hex(b&0xffff),elapsed_ms=b>>16)
            elif code==10:row.update(trust=TRUST.get(a&255,a&255),have_hostid=bool(a>>8&1),have_pair=bool(a>>16&1),extra=b)
            elif code==11:row.update(cipher=hex(a),ok=bool(b))
            elif code==13:row.update(stage=MUX_STAGES.get(a&0xffff,a&0xffff),failed=bool(a&0x10000),usb_error=hex(b))
            elif code==14:row.update(file={1:'transfers',2:'mirror',3:'visit manifest'}.get(a,a),file_error=hex(b))
            elif code==12:row.update(trust=TRUST.get(a,a),usb_error=hex(b),submitted=False)
            elif code==15:row.update(resyncs=a,skipped_bytes=b&0xffff,buffered=b>>16)
            elif code==16:row.update(**({'after_ms':a} if a>2 else {'step':{1:'paired, capture mode restarted',2:'second silence: pair, then capture'}[a],'trust':TRUST.get(b,b)}))
            else:row.update(a=a,b=b)
            log.append(row)
    used=min(head['capture_used'],max(0,len(raw)-HEADER));at=HEADER;records=[];investigation=[];mux_reads=[];tls_writes=[];mux_pending=bytearray();params=None;frames=[];sizes=[]
    while at+16<=HEADER+used:
        flags,tick,full,kept=struct.unpack_from('<4I',raw,at);data=raw[at+16:at+16+kept];at+=16+((kept+3)&~3)
        if flags&16:
            row={'tick':tick,'bytes':full,'stored_bytes':kept,'data_hex':data.hex()}
            if len(data)>=5:row.update(record_type=data[0],version=hex(int.from_bytes(data[1:3],'big')),record_length=int.from_bytes(data[3:5],'big'))
            tls_writes.append(row);continue
        if flags&4:
            keys='event_code phase handle result last_error stopping abandoned abandoned_transfer device in_pipe out_pipe packet_buffered tcp_buffered tx_tcp rx_tcp transfer_flags'.split()
            if len(data)==64:
                row=dict(zip(keys,struct.unpack('<16I',data)));row['tick']=tick
                row['event']={1:'bulk_submit_before',2:'bulk_submit_after',3:'abort_result',4:'transfer_close_result',5:'pipe_close_result',6:'write_guard_blocked',7:'response_ack_before',8:'response_ack_after',9:'detach_callback',10:'cleanup_skipped_abandoned',11:'receive_wait_exit',12:'visit_identity',13:'pending_status_probe',14:'cancel_unresolved',15:'reap_complete_check',16:'reap_close_result',17:'tls_stage',18:'tls_record',19:'mux_tcp_input',20:'ack_only_consumed',21:'tls_record_send_before',22:'tls_record_send_after',23:'mux_port_reset',24:'lockdown_length',25:'lockdown_body_failed',26:'mux_read_failed'}.get(row['event_code'],row['event_code'])
                row['phase_name']=MUX_STAGES.get(row['phase'],row['phase'])
                if row['event_code'] in (11,14):row['cause']={1:'detach',2:'timeout',3:'short packet'}.get(row['result'],row['result'])
                if row['event_code']==17:row.update(tls_stage=TLS_STAGES.get(row['handle'],row['handle']),failed=bool(row['result']&0x80000000),detail=row['result']&0x7fffffff,cipher=hex(row['last_error']))
                if row['event_code']==18:row.update(record_type=row['handle'],record_length=row['result'],alert_level=row['last_error']>>8,alert_description=row['last_error']&255)
                if row['event_code']==13:row['status_ok']=bool(row['result']&0x80000000);row['reported_bytes']=row['result']&0x7fffffff
                investigation.append(row)
            continue
        if flags&2:
            row={'completed':not bool(flags&8),'tick':tick,'direction':'host_attempt' if flags&1 else 'phone_read','full_bytes':full,'stored_bytes':kept,'first_bytes_hex':data[:64].hex()}
            if len(data)>=8:row['mux_protocol']=int.from_bytes(data[:4],'big');row['mux_length']=int.from_bytes(data[4:8],'big')
            if not flags&1 and not flags&8:mux_pending.extend(data);frame_data=bytes(mux_pending)
            else:frame_data=data
            framed=[];offset=0
            while offset+16<=len(frame_data):
                total=int.from_bytes(frame_data[offset+4:offset+8],'big')
                if total<16 or offset+total>len(frame_data):break
                frame=frame_data[offset:offset+total];item={'length':total,'protocol':int.from_bytes(frame[:4],'big'),'magic':hex(int.from_bytes(frame[8:12],'big'))}
                if item['protocol']==6 and total>=36:
                    h=(frame[28]>>4)*4
                    item.update(source_port=int.from_bytes(frame[16:18],'big'),destination_port=int.from_bytes(frame[18:20],'big'),sequence=int.from_bytes(frame[20:24],'big'),ack=int.from_bytes(frame[24:28],'big'),flags=hex(frame[29]))
                    if 20<=h<=total-16:item['payload_hex']=frame[16+h:].hex()
                framed.append(item);offset+=total
            row['complete_mux_frames']=framed;row['unparsed_bytes']=len(frame_data)-offset
            if not flags&1 and not flags&8:del mux_pending[:offset]
            mux_reads.append(row);continue
        kind=tag(data[4:8]) if len(data)>=8 else '?';sub=tag(data[16:20]) if len(data)>=20 and kind in ('sync','asyn') else ''
        records.append({'dir':'host' if flags&1 else 'phone','tick':tick,'bytes':full,'stored':kept,'type':kind+(' '+sub if sub else '')})
        if not flags&1 and kind=='asyn' and sub=='feed':sizes.append(full)
        if not flags&1 and (sub in ('cvrp','feed')) and params is None:params=avcc(data)
        if not flags&1 and sub=='feed' and kept==full and len(data)>=28:
            for name,a,n in atoms(data,28,len(data)):
                if name=='sdat':frames.append(data[a+8:a+n])
    video={'frames':len(frames),'width':head['width'],'height':head['height'],'sps_pps':bool(params),'annexb_bytes':0}
    if head['codec']:video['codec']=struct.pack('>I',head['codec']).decode('latin1')
    if head['profile']:video['profile']={66:'Baseline',77:'Main',100:'High'}.get(head['profile'],head['profile']);video['level']=head['level']/10
    if params:
        sps,pps,nal_len=params;out=bytearray()
        for s in sps+pps:out+=b'\0\0\0\1'+s
        for f in frames:
            q=0
            while q+nal_len<=len(f):
                n=int.from_bytes(f[q:q+nal_len],'big');q+=nal_len
                if n==0 or q+n>len(f):break
                out+=b'\0\0\0\1'+f[q:q+n];q+=n
        video['annexb_bytes']=len(out)
        if h264:open(h264,'wb').write(out)
    span=(head['last_feed_tick']-head['first_feed_tick'])/1000 if head['feeds']>1 else 0
    summary={k:head[k] for k in FIELDS if k not in ('magic','size')}
    stage,detail=struct.unpack_from('<2I',raw,45*4)
    summary['usbmux_connect']={'stage':MUX_STAGES.get(stage&0xffff,'not attempted'),'failed':bool(stage&0x10000),'usb_error':hex(detail)}
    identity=next((r for r in investigation if r['event']=='visit_identity'),None)
    tls_events=[r for r in investigation if r['event']=='tls_stage']
    summary['tls_handshake']=dict(stage=tls_events[-1]['tls_stage'],failed=tls_events[-1]['failed'],detail=tls_events[-1]['detail'],cipher=tls_events[-1]['cipher']) if tls_events else None
    summary['visit_identity']={'tick':identity['handle'],'device':identity['last_error']} if identity else None
    summary['receive_exit_cause']={1:'detach',2:'timeout',3:'short packet'}.get(struct.unpack_from('<I',raw,44*4)[0]>>16,'none')
    summary['state_name']=STATES.get(head['state'],head['state']);summary['error_name']=ERRORS.get(head['error'],'' if not head['error'] else hex(head['error']))
    summary['steps_reached']=[n for i,n in enumerate(STEPS) if head['steps']>>i&1]
    if span>0:summary['fps']=round((head['feeds']-1)/span,2);summary['video_kbit_s']=round(head['feed_bytes']*8/1000/span,1)
    return {'summary':summary,'attempt_log':log,'video':video,'frame_sizes':sizes[:200],'records':records[:400],'usb_investigation':investigation,'mux_reads':mux_reads,'tls_writes':tls_writes}
if __name__=='__main__':
    ap=argparse.ArgumentParser();ap.add_argument('capture');ap.add_argument('--h264');ap.add_argument('--records',action='store_true')
    a=ap.parse_args();d=decode(open(a.capture,'rb').read(),a.h264)
    if not a.records:d.pop('records')
    print(json.dumps(d,indent=2))

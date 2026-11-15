"""Check DMA snapshots against the latest read-only original-driver render trace."""
import hashlib,struct
def verify(path,control=False):
 raw=path.read_bytes();at=0;records=0;latest={};previous_read={};renders=[0,0];reads=[0,0];nonzero=[0,0];irqs=[0,0];errors=[];matches=[];next_seq=0
 def error(n,reason):errors.append(dict(record=n,reason=reason))
 while at<len(raw):
  if len(raw)-at<32:error(records+1,'truncated header');break
  magic,kind,number,half,aux,n,address,flag=struct.unpack_from('<8I',raw,at);at+=32;records+=1
  if magic!=0x41445043 or number!=records or half>1 or n>8320 or flag!=int(control):error(records,'invalid record identity or control mode');break
  if len(raw)-at<n:error(records,'truncated PCM');break
  pcm=raw[at:at+n];at+=n
  if kind==1:
   if n!=8320 or aux>8320:error(number,'invalid renderer extent');continue
   latest[half]=(number,pcm,address);renders[half]+=1
  elif kind==2:
   if n!=8320 or half!=(aux&1):error(number,'invalid DMA half');continue
   if aux==0:next_seq=0;previous_read.clear()
   if aux!=next_seq:error(number,'DMA sequence gap')
   next_seq=aux+1;reads[half]+=1
   if half not in latest:error(number,'DMA before native render')
   else:
    generation,expected,_=latest[half]
    if pcm!=expected:error(number,'DMA bytes differ from latest native render')
    if half in previous_read and generation<=previous_read[half]:error(number,'DMA reused half without native refill')
    matches.append(dict(record=number,half=half,renderRecord=generation,bytes=n,sha256=hashlib.sha256(pcm).hexdigest()))
   previous_read[half]=number
   if any(pcm):nonzero[half]+=1
  elif kind==3:
   if n or aux!=(8 if half else 4):error(number,'wrong half/frame interrupt')
   irqs[half]+=1
  elif kind==4:error(number,'DMA interrupt rejected by descriptor owner')
  else:error(number,'unknown record type')
 if min(reads)<2:error(records,'insufficient repeated DMA halves')
 if min(renders)<2:error(records,'insufficient native refills')
 if min(nonzero)<1:error(records,'no nonzero native PCM in both halves')
 if min(irqs)<1:error(records,'missing half/frame IRQ observation')
 return dict(passed=not errors,records=records,captureBytes=len(raw),captureSHA256=hashlib.sha256(raw).hexdigest(),nativeRenders=renders,dmaReads=reads,nonzeroReads=nonzero,interrupts=irqs,errors=errors,matches=matches,controlMode=control,scope='Read-only original-renderer outputs compared byte-for-byte with subsequent DMA snapshots. Each reused half requires a new native render. Post-driver memory handoff, not physical DAC/speaker output.')

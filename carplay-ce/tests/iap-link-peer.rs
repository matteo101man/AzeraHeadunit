// Private oracle/peer around the unmodified pinned LIVI engine. GPL-3.0-or-later.
#[path = "@@UPSTREAM@@"] mod reference;
use reference::{Event,LinkConfig,LinkEngine};
use std::{fs,io::{self,BufRead},path::Path,time::{Duration,Instant},thread};
fn engine()->LinkEngine {let mut e=LinkEngine::new(LinkConfig{max_outgoing:8,..Default::default()});e.lsp.max_len=4096;e}
fn hex(p:&[u8])->String {if p.is_empty(){return "-".into()}p.iter().map(|v|format!("{v:02x}")).collect()}
fn bytes(s:&str)->Vec<u8>{if s=="-"{return vec![]}s.as_bytes().chunks(2).map(|c|u8::from_str_radix(std::str::from_utf8(c).unwrap(),16).unwrap()).collect()}
fn event_data(e:Event)->Option<(u8,Vec<u8>)>{match e{Event::Control(d)=>Some((10,d)),Event::Ea{stream_id,data}=>{let mut p=stream_id.to_be_bytes().to_vec();p.extend(data);Some((11,p))},Event::FileTransfer(d)=>Some((12,d)),_=>None}}
fn oracle(){let mut e=engine();for line in io::stdin().lock().lines(){let line=line.unwrap();let v:Vec<_>=line.split_whitespace().collect();if v.is_empty(){continue}
 match v[0]{"init"=>e=engine(),"start"=>e.start(v[1]=="1",v[2].parse().unwrap()),"feed"=>e.feed(&bytes(v[2]),v[1].parse().unwrap()),"tick"=>e.advance_time(v[1].parse().unwrap()),"send"=>e.send(v[2].parse().unwrap(),bytes(v[3]),v[1].parse().unwrap()),"eof"=>e.feed_eof(),_=>panic!("unknown command")};
 let mut events=vec![];while let Some(event)=e.poll_event(){if let Some((s,p))=event_data(event){events.push(format!("{s}:{}",hex(&p)))}}
 println!("{}|{}|{}",e.state() as u8,hex(&e.take_output()),events.join(","));
}}
fn atomic(root:&Path,name:&str,p:&[u8]){let tmp=root.join(format!("{name}.tmp"));fs::write(&tmp,p).unwrap();fs::rename(tmp,root.join(name)).unwrap();}
fn peer(root:&Path){assert!(root.is_dir()&&root.file_name().unwrap()=="share");let mut e=engine();let start=Instant::now();let(mut tx,mut rx,mut dropped,mut dropped_ack,mut echoes)=(0u32,0u32,0u32,0u32,0u32);let mut fragment=0usize;
 e.start(false,0);atomic(root,"iap-peer-ready.json",b"{\"ready\":true}");
 while start.elapsed()<Duration::from_secs(140)&&!root.join("iap-peer-stop").exists(){let now=start.elapsed().as_millis() as u64;
  let p=root.join(format!("iap-tx-{tx:08x}.bin"));if let Ok(data)=fs::read(&p){assert!(data.len()<=4096);fs::remove_file(p).unwrap();tx+=1;
   if dropped_ack==0&&data.len()==9&&data[4]==0x40&&data[7]==0{dropped_ack=1;}
   else if dropped==0&&data.len()>=10&&data[0..2]==[0xff,0x5a]&&data[4]==0x40&&data[7]==10{dropped=1;}else{e.feed(&data,now);}}
  e.advance_time(now);while let Some(event)=e.poll_event(){if let Some((session,data))=event_data(event){echoes+=1;e.send(session,data,now);}}
  let out=e.take_output();let mut off=0;let sizes=[1usize,2,7,19,64,257];while off<out.len(){let n=sizes[fragment%sizes.len()].min(out.len()-off);fragment+=1;atomic(root,&format!("iap-rx-{rx:08x}.bin"),&out[off..off+n]);rx+=1;off+=n;}
  thread::sleep(Duration::from_millis(1));
 }
 atomic(root,"iap-peer-result.json",format!("{{\"state\":{},\"txFramesFromCE\":{tx},\"rxFragmentsToCE\":{rx},\"deliberatelyDroppedData\":{dropped},\"deliberatelyDroppedAck\":{dropped_ack},\"echoedSessions\":{echoes}}}",e.state() as u8).as_bytes());
}
fn main(){let a:Vec<_>=std::env::args().collect();if a.get(1).is_some_and(|s|s=="--oracle"){oracle()}else{peer(Path::new(a.get(1).expect("share path")))}}

// GPL-3.0-or-later. Both protocol engines are unchanged pinned LIVI source.
// Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)
#[path = "@@LINK@@"] mod reference;
use reference::{Event,LinkEngine,LinkConfig};
use iap2_csm::{CsmMessage,frame_header};
use iap2_csm::messages::{identification::*,authentication::*};
use iap2_csm::messages::car_play::*;
use std::{fs,path::Path,time::{Duration,Instant},thread};
fn atomic(root:&Path,name:&str,p:&[u8]){let tmp=root.join(format!("{name}.tmp"));fs::write(&tmp,p).unwrap();fs::rename(tmp,root.join(name)).unwrap();}
fn main(){let a:Vec<_>=std::env::args().collect();let root=Path::new(a.get(1).expect("share"));assert!(root.is_dir()&&root.file_name().unwrap()=="share");
 let mut e=LinkEngine::new(LinkConfig{max_outgoing:8,..Default::default()});e.lsp.max_len=4096;e.start(false,0);
 let start=Instant::now();let(mut tx,mut rx,mut fragment,mut ack_drop,mut data_drop)=(0u32,0u32,0usize,0u32,0u32);
 let(mut started,mut identity,mut certificate,mut response,mut other)=(false,0u32,0u32,0u32,0u32);let mut input=Vec::new();
 let epoch:u32=a[4].parse().unwrap();let mut starts=0u32;
 atomic(root,"iap-peer-ready.json",b"{\"ready\":true,\"fixtureAuthenticationOnly\":true}");
 while start.elapsed()<Duration::from_secs(140)&&!root.join("iap-peer-stop").exists(){let now=start.elapsed().as_millis() as u64;
  let path=root.join(format!("iap-tx-{tx:08x}.bin"));if let Ok(p)=fs::read(&path){assert!(p.len()<=512);fs::remove_file(path).unwrap();tx+=1;
   if ack_drop==0&&p.len()==9&&p[4]==0x40&&p[7]==0{ack_drop=1;}
   else if data_drop==0&&p.len()>=10&&p[0..2]==[0xff,0x5a]&&p[4]==0x40&&p[7]==10{data_drop=1;}else{e.feed(&p,now);}}
  e.advance_time(now);
  if e.state() as u8==3&&!started{let mut p=StartIdentification{}.encode();p.extend(RequestAuthenticationCertificate{}.encode());e.send(10,p,now);started=true;}
  while let Some(event)=e.poll_event(){match event{
   Event::Control(p)=>{input.extend(p);assert!(input.len()<=8192);while input.len()>=6{let n=u16::from_be_bytes([input[2],input[3]]) as usize;assert!((6..=8192).contains(&n));if input.len()<n{break}let wire:Vec<_>=input.drain(..n).collect();let(id,_)=frame_header(&wire).unwrap();match id{
    0x1d01=>{let m=IdentificationInformation::decode(&wire).unwrap();assert_eq!(m.encode(),wire);assert_eq!(m.serial_number,"LAB-ONLY-0001");assert_eq!(m.usb_host_transport_component.len(),1);assert!(!m.usb_host_transport_component[0].supports_car_play);identity+=1;assert_eq!(identity,1);e.send(10,IdentificationAccepted{}.encode(),now);}
    0xaa01=>{let m=AuthenticationCertificate::decode(&wire).unwrap();assert_eq!(m.encode(),wire);assert_eq!(m.certificate,(0..6000).map(|i|(i as u8)^0xc1).collect::<Vec<_>>());certificate+=1;assert_eq!(certificate,1);e.send(10,RequestAuthenticationChallengeResponse{challenge:(0..128).map(|i|i as u8).collect()}.encode(),now);}
    0xaa03=>{let m=AuthenticationResponse::decode(&wire).unwrap();assert_eq!(m.encode(),wire);assert_eq!(m.response,(0..128).map(|i|(i as u8)^0x5a).collect::<Vec<_>>());response+=1;assert_eq!(response,1);
     let mut p=AuthenticationSucceeded{}.encode();p.extend(CarPlayAvailability{wired_attributes:Some(CarPlayAvailabilityWiredAttributes{available:Some(true),usb_transport_identifier:None}),wireless_attributes:None}.encode());p.extend([0x40,0x40,0,6,0xee,0xee]);e.send(10,p,now);
     let mut p=vec![0x12,0x34];p.extend((0..64).map(|i|(i as u8)^0x37));e.send(11,p,now);e.send(12,vec![],now);e.send(12,(0..1024).map(|i|(i as u8)^0xa7).collect(),now);}
    0x4301=>{assert_eq!(response,1);let m=CarPlayStartSession::decode(&wire).unwrap();assert_eq!(m.encode(),wire);assert!(m.wireless_attributes.is_none());let ips=&m.wired_attributes.as_ref().unwrap().ip_address;assert_eq!(ips.len(),1);let ip:std::net::Ipv6Addr=ips[0].parse().unwrap();assert_eq!(ip,"fe80::a0:b0ff:fec0:d0e0".parse::<std::net::Ipv6Addr>().unwrap());assert_eq!(m.port,Some(7000));assert_eq!(m.device_identifier.as_deref(),Some("AZERA-LAB-ONLY"));assert_eq!(m.public_key.as_deref(),Some(""));assert_eq!(m.source_version.as_deref(),Some("0.1-lab"));assert!(m.sdk_version.is_none()&&m.asset.is_none()&&m.supports_mutual_authentication.is_none());starts+=1;assert_eq!(starts,1);atomic(root,&format!("session-endpoint-{epoch}.json"),format!("{{\"epoch\":{epoch},\"address\":\"{ip}\",\"port\":7000,\"requestBytes\":{}}}",wire.len()).as_bytes());}
    _=>panic!("unexpected CSM {id:04x}")
   }}},
   Event::Ea{stream_id,data}=>{assert_eq!(other,0);assert_eq!(stream_id,0x1234);assert_eq!(data,(0..64).map(|i|(i as u8)^0x37).collect::<Vec<_>>());other+=1;}
   Event::FileTransfer(p)=>{if other==1{assert!(p.is_empty())}else{assert_eq!(other,2);assert_eq!(p,(0..1024).map(|i|(i as u8)^0xa7).collect::<Vec<_>>())}other+=1;}
   _=>{}
  }}
  let out=e.take_output();let sizes=[1usize,2,7,19,64,257];let mut at=0;while at<out.len(){let n=sizes[fragment%sizes.len()].min(out.len()-at);fragment+=1;atomic(root,&format!("iap-rx-{rx:08x}.bin"),&out[at..at+n]);at+=n;rx+=1;}
  thread::sleep(Duration::from_millis(1));
 }
 atomic(root,"iap-peer-result.json",format!("{{\"state\":{},\"txPacketsFromCE\":{tx},\"rxFragmentsToCE\":{rx},\"deliberatelyDroppedData\":{data_drop},\"deliberatelyDroppedAck\":{ack_drop},\"identifications\":{identity},\"certificates\":{certificate},\"responses\":{response},\"sessionStarts\":{starts},\"certificateBytes\":6000,\"otherEchoes\":{other},\"fixtureAuthenticationOnly\":true}}",e.state() as u8).as_bytes());
}

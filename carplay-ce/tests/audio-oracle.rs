// Only crypto/API bindings and line-oriented IO live here. Packet construction
// and parsing are the unchanged, pinned upstream Rust modules.
extern crate self as livi_crypto;
extern crate self as livi_output_proto;
extern crate self as livi_base;
use chacha20poly1305::{ChaCha20Poly1305,KeyInit,aead::{Aead,Payload}};
use std::{io::{self,BufRead},sync::{Arc,Mutex}};
pub struct ChaCha(ChaCha20Poly1305);
impl ChaCha {
 pub fn new(k:&[u8;32])->Self {Self(ChaCha20Poly1305::new(k.into()))}
 pub fn seal(&self,n:&[u8;12],p:&[u8],ad:&[u8])->Vec<u8>{self.0.encrypt(n.into(),Payload{msg:p,aad:ad}).unwrap()}
 pub fn open_detached(&self,n:&[u8;12],p:&[u8],tag:&[u8],ad:&[u8])->Option<Vec<u8>>{let mut b=p.to_vec();b.extend_from_slice(tag);self.0.decrypt(n.into(),Payload{msg:&b,aad:ad}).ok()}
}
pub fn nonce64(v:u64)->[u8;12]{let mut n=[0;12];n[4..].copy_from_slice(&v.to_le_bytes());n}
pub fn chacha_seal(k:&[u8;32],n:&[u8;12],p:&[u8],ad:&[u8])->Vec<u8>{ChaCha::new(k).seal(n,p,ad)}
pub fn chacha_open(k:&[u8;32],n:&[u8;12],p:&[u8],ad:&[u8])->Option<Vec<u8>>{if p.len()<16{return None}ChaCha::new(k).open_detached(n,&p[..p.len()-16],&p[p.len()-16..],ad)}
pub mod audio {#[derive(Clone,Copy,PartialEq,Eq,Debug)]pub enum AudioCodec{AacLc,AacRaw,AacEld,Alac,Alac24,Opus,Pcm,PcmLe}}
pub mod hex {pub fn encode(p:&[u8])->String{p.iter().map(|v|format!("{v:02x}")).collect()}}
#[path="@STREAM@"]mod stream;
#[path="@UPLINK@"]mod uplink;
fn unhex(s:&str)->Vec<u8>{if s=="-"{return vec![]}assert_eq!(s.len()%2,0);(0..s.len()).step_by(2).map(|i|u8::from_str_radix(&s[i..i+2],16).unwrap()).collect()}
#[derive(Clone,Default)]struct Seen(Arc<Mutex<Vec<(u32,Vec<u8>)>>>);
impl stream::AudioSink for Seen {
 fn on_started(&mut self,_:u32){}
 fn on_rtp(&mut self,p:&[u8],s:u32){self.0.lock().unwrap().push((s,p.to_vec()));}
}
fn main(){for line in io::stdin().lock().lines(){let line=line.unwrap();let a:Vec<_>=line.split_whitespace().collect();if a.is_empty(){continue}let k:[u8;32]=unhex(a[1]).try_into().unwrap();match a[0]{
 "seal"=>{let mut c=uplink::Counters{seq:a[2].parse().unwrap(),timestamp:a[3].parse().unwrap(),nonce:a[4].parse().unwrap()};let p=uplink::seal_packet(&ChaCha::new(&k),96,&mut c,&unhex(a[6]),a[5].parse().unwrap());println!("{} {} {} {}",hex::encode(&p),c.seq,c.timestamp,c.nonce);},
 "open"=>{let seen=Seen::default();stream::AudioStream::new(k,Box::new(seen.clone())).push(&unhex(a[2]));let s=seen.0.lock().unwrap();if let Some((sample,p))=s.first(){println!("{sample} {}",hex::encode(p))}else{println!("drop")}},
 "pcm"=>println!("{}",hex::encode(&uplink::to_wire_pcm(&unhex(a[2])))),_=>panic!("bad operation")
}}}

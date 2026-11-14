// GPL-3.0-or-later. Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)
use iap2_mfi::{AuthCoprocessor,MfiError,server};
use std::{fs,path::Path,io::{self,Read,Write,BufRead},time::{Duration,Instant},thread};
struct Fixture{fail_cert:bool}
impl AuthCoprocessor for Fixture{
 fn protocol_major(&mut self)->Result<u8,MfiError>{Ok(3)}
 fn read_certificate(&mut self)->Result<Vec<u8>,MfiError>{if self.fail_cert{Err(MfiError::NoChip{probed:vec![]})}else{Ok((0..6000).map(|i|(i as u8)^0xc1).collect())}}
 fn generate_challenge_response(&mut self,p:&[u8])->Result<Vec<u8>,MfiError>{if p[0]==0xff{Err(MfiError::AuthFailed{error_code:Some(5)})}else{Ok(p.iter().map(|b|b^0x5a).collect())}}
}
struct Memory{input:Vec<u8>,at:usize,out:Vec<u8>}
impl Read for Memory{fn read(&mut self,p:&mut[u8])->io::Result<usize>{let n=p.len().min(3).min(self.input.len()-self.at);p[..n].copy_from_slice(&self.input[self.at..self.at+n]);self.at+=n;Ok(n)}}
impl Write for Memory{fn write(&mut self,p:&[u8])->io::Result<usize>{let n=p.len().min(7);self.out.extend_from_slice(&p[..n]);Ok(n)}fn flush(&mut self)->io::Result<()>{Ok(())}}
fn exchange(p:Vec<u8>,fail_cert:bool)->Vec<u8>{let mut io=Memory{input:p,at:0,out:vec![]};server::serve(&mut io,&mut Fixture{fail_cert});io.out}
fn hex(p:&[u8])->String{if p.is_empty(){return "-".into()}p.iter().map(|b|format!("{b:02x}")).collect()}
fn bytes(s:&str)->Vec<u8>{if s=="-"{return vec![]}s.as_bytes().chunks(2).map(|p|u8::from_str_radix(std::str::from_utf8(p).unwrap(),16).unwrap()).collect()}
fn atomic(root:&Path,name:&str,p:&[u8]){let tmp=root.join(format!("{name}.tmp"));fs::write(&tmp,p).unwrap();fs::rename(tmp,root.join(name)).unwrap();}
fn main(){let args:Vec<_>=std::env::args().collect();if args.get(1).is_some_and(|s|s=="--oracle"){for line in io::stdin().lock().lines(){let s=line.unwrap();let v:Vec<_>=s.split_whitespace().collect();if v.is_empty(){continue}println!("{}",hex(&exchange(bytes(v[v.len()-1]),v[0]=="fail-cert")));}return}
 let root=Path::new(args.get(1).expect("share"));assert!(root.is_dir()&&root.file_name().unwrap()=="share");let start=Instant::now();let(mut sequence,mut certs,mut signs,mut failures,mut protocols,mut request_bytes,mut response_bytes)=(0u32,0u32,0u32,0u32,0u32,0usize,0usize);
 atomic(root,"mfi-peer-ready.json",b"{\"ready\":true,\"fixtureOnly\":true}");
 while start.elapsed()<Duration::from_secs(180)&&!root.join("mfi-peer-stop").exists(){let path=root.join(format!("mfi-request-{sequence:08x}.bin"));if let Ok(p)=fs::read(&path){assert!(!p.is_empty()&&p.len()<=131);fs::remove_file(path).unwrap();request_bytes+=p.len();match p[0]{1=>certs+=1,2=>{if p.get(3)==Some(&0xff){failures+=1}else{signs+=1}},3=>protocols+=1,_=>panic!("bad operation")};let fail_cert=root.join("MFI-FAIL-CERT.marker").exists()&&p[0]==1;let reply=exchange(p,fail_cert);if fail_cert&&reply.first()==Some(&1){failures+=1;}response_bytes+=reply.len();atomic(root,&format!("mfi-response-{sequence:08x}.bin"),&reply);sequence+=1;}else{thread::sleep(Duration::from_millis(1))}}
 atomic(root,"mfi-peer-result.json",format!("{{\"requests\":{sequence},\"certificates\":{certs},\"signatures\":{signs},\"failures\":{failures},\"protocolQueries\":{protocols},\"requestBytes\":{request_bytes},\"responseBytes\":{response_bytes},\"fixtureOnly\":true}}").as_bytes());
}

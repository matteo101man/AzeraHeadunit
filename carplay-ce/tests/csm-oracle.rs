// GPL-3.0-or-later. Wrapper around unchanged pinned LIVI CSM code.
// Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)
use iap2_csm::{CsmMessage,put_param,CSM_START};
use iap2_csm::messages::{authentication::*,identification::*};
use std::io::{self,BufRead};
fn bytes(s:&str)->Vec<u8>{if s=="-"{return vec![]}s.as_bytes().chunks(2).map(|c|u8::from_str_radix(std::str::from_utf8(c).unwrap(),16).unwrap()).collect()}
fn hex(p:&[u8])->String{if p.is_empty(){return "-".into()}p.iter().map(|b|format!("{b:02x}")).collect()}
fn typed(p:&[u8])->Vec<u8>{match u16::from_be_bytes([p[4],p[5]]){
 0x1d00=>StartIdentification::decode(p).unwrap().encode(),0x1d01=>IdentificationInformation::decode(p).unwrap().encode(),
 0x1d02=>IdentificationAccepted::decode(p).unwrap().encode(),0x1d03=>IdentificationRejected::decode(p).unwrap().encode(),
 0xaa00=>RequestAuthenticationCertificate::decode(p).unwrap().encode(),0xaa01=>AuthenticationCertificate::decode(p).unwrap().encode(),
 0xaa02=>RequestAuthenticationChallengeResponse::decode(p).unwrap().encode(),0xaa03=>AuthenticationResponse::decode(p).unwrap().encode(),
 0xaa04=>AuthenticationFailed::decode(p).unwrap().encode(),0xaa05=>AuthenticationSucceeded::decode(p).unwrap().encode(),_=>panic!("unsupported typed vector")}}
fn main(){for line in io::stdin().lock().lines(){let s=line.unwrap();let v:Vec<_>=s.split_whitespace().collect();if v.is_empty(){continue}
 let out=if v[0]=="typed"{typed(&bytes(v[1]))}else{let id=u16::from_str_radix(v[1],16).unwrap();let mut params=vec![];for p in &v[2..]{let(a,b)=p.split_once(':').unwrap();put_param(&mut params,u16::from_str_radix(a,16).unwrap(),&bytes(b));}let mut f=CSM_START.to_be_bytes().to_vec();f.extend_from_slice(&((params.len()+6) as u16).to_be_bytes());f.extend_from_slice(&id.to_be_bytes());f.extend(params);f};println!("{}",hex(&out));
}}

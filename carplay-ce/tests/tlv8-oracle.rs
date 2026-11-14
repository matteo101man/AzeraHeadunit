// Test wrapper only. The reference implementation is included unchanged.
#[path="@@TLV8@@"] mod tlv8;
use std::io::{self,BufRead};
fn hex(p:&[u8])->String {p.iter().map(|v|format!("{v:02x}")).collect()}
fn bytes(s:&str)->Vec<u8> {if s=="-"{return Vec::new()} (0..s.len()).step_by(2).map(|i|u8::from_str_radix(&s[i..i+2],16).unwrap()).collect()}
fn main(){for line in io::stdin().lock().lines(){let line=line.unwrap();let mut args=line.split_whitespace();let op=args.next().unwrap();let raw=bytes(args.next().unwrap());
 if op=="D" {let map=tlv8::decode(&raw);println!("{}",map.iter().map(|(k,v)|format!("{k:02x}:{}",hex(v))).collect::<Vec<_>>().join(","));}
 else {let mut at=0;let mut items=Vec::new();while at<raw.len(){let kind=raw[at];let n=u32::from_be_bytes(raw[at+1..at+5].try_into().unwrap()) as usize;at+=5;items.push((kind,&raw[at..at+n]));at+=n;}println!("{}",hex(&tlv8::encode(&items)));}
}}

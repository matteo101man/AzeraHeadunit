// SPDX-License-Identifier: GPL-3.0-or-later
// Test I/O only; unchanged LIVI bplist module by Lasse Heitgres.
#[path="@@BPLIST@@"] mod reference;
use reference::Value;
use std::io::{self,BufRead};
fn number(p:&[u8],at:&mut usize,n:usize)->u64{let v=p[*at..*at+n].iter().fold(0u64,|v,b|(v<<8)|u64::from(*b));*at+=n;v}
fn blob(p:&[u8],at:&mut usize)->Vec<u8>{let n=number(p,at,4) as usize;let b=p[*at..*at+n].to_vec();*at+=n;b}
fn value(p:&[u8],at:&mut usize)->Value{let tag=number(p,at,1);match tag{
 0=>Value::Bool(number(p,at,1)!=0),1=>Value::Int(number(p,at,8)),2=>Value::Real(f64::from_bits(number(p,at,8))),3=>Value::String(String::from_utf8(blob(p,at)).unwrap()),4=>Value::Data(blob(p,at)),
 5=>{let n=number(p,at,4);Value::Array((0..n).map(|_|value(p,at)).collect())},
 6=>{let n=number(p,at,4);Value::Dict((0..n).map(|_|{let k=String::from_utf8(blob(p,at)).unwrap();(k,value(p,at))}).collect())},_=>panic!("bad test tag")}}
fn main(){for l in io::stdin().lock().lines(){let s=l.unwrap();let p:Vec<u8>=s.as_bytes().chunks(2).map(|x|u8::from_str_radix(std::str::from_utf8(x).unwrap(),16).unwrap()).collect();let mut at=0;let v=value(&p,&mut at);assert_eq!(at,p.len());let out=reference::encode(&v);assert_eq!(reference::encode(&reference::decode(&out).unwrap()),out);println!("{}",out.iter().map(|b|format!("{b:02x}")).collect::<String>());}}

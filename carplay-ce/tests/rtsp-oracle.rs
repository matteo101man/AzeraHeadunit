// SPDX-License-Identifier: GPL-3.0-or-later
// Unchanged LIVI rtsp.rs by Lasse Heitgres, wrapped only for test I/O.
#[path="@@RTSP@@"] mod reference;
use std::io::{self,BufRead};
fn bytes(s:&str)->Vec<u8>{if s=="-"{vec![]}else{s.as_bytes().chunks(2).map(|c|u8::from_str_radix(std::str::from_utf8(c).unwrap(),16).unwrap()).collect()}}
fn hex(p:&[u8])->String{if p.is_empty(){"-".into()}else{p.iter().map(|b|format!("{b:02x}")).collect()}}
fn main(){for l in io::stdin().lock().lines(){let s=l.unwrap();let a:Vec<_>=s.split_whitespace().collect();let input=bytes(a[0]);let(reqs,rest)=reference::parse(&input).unwrap();assert_eq!(reqs.len(),1);let q=&reqs[0];
 let mut res=reference::Response{status:Some(a[1].parse().unwrap()),body:bytes(a[2]),..Default::default()};
 if a.len()>3{res.headers.push((String::from_utf8(bytes(a[3])).unwrap(),String::from_utf8(bytes(a[4])).unwrap()));}
 let output=reference::build_response(q,res);
 println!("{} {} {} {} {} {} {} {}",hex(q.method.as_bytes()),hex(q.path.as_bytes()),hex(q.protocol.as_bytes()),hex(q.headers.get("cseq").map(String::as_bytes).unwrap_or(&[])),hex(q.headers.get("content-type").map(String::as_bytes).unwrap_or(&[])),hex(&q.body),hex(&rest),hex(&output));
}}

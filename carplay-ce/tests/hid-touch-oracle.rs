// SPDX-License-Identifier: GPL-3.0-or-later
// Test I/O around unchanged LIVI hid/bplist/num modules.
extern crate self as livi_base;
#[path="@@NUM@@"] pub mod num;
#[path="@@BPLIST@@"] mod bplist;
#[path="@@HID@@"] mod hid;
use std::io::{self,BufRead};
fn main(){for line in io::stdin().lock().lines(){let line=line.unwrap();let p:Vec<&str>=line.split_whitespace().collect();let result=match p[0]{
 "device"=>{let mut v=hid::touch_device(p[1].parse().unwrap(),p[2].parse().unwrap(),p[3]);if let bplist::Value::Dict(ref mut fields)=v{fields.iter_mut().find(|(k,_)|k=="name").unwrap().1=bplist::Value::String("Azera Touchscreen".into());}bplist::encode(&v)},
 "report"=>{let contacts:Vec<hid::Contact>=p[1..].chunks(3).map(|c|hid::Contact{x:c[0].parse().unwrap(),y:c[1].parse().unwrap(),down:c[2]=="1"}).collect();hid::touch_report(&contacts).to_vec()},_=>panic!("bad op")};println!("{}",result.iter().map(|b|format!("{b:02x}")).collect::<String>());}}

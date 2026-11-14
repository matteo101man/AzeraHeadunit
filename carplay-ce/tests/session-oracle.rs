// SPDX-License-Identifier: GPL-3.0-or-later
// Test wrapper around unchanged pinned LIVI code by Lasse Heitgres.
use iap2_csm::{CsmMessage,messages::car_play::*};
use std::io::{self,BufRead};
fn main(){for l in io::stdin().lock().lines(){let s=l.unwrap();let p:Vec<u8>=s.as_bytes().chunks(2).map(|x|u8::from_str_radix(std::str::from_utf8(x).unwrap(),16).unwrap()).collect();
 let out=match u16::from_be_bytes([p[4],p[5]]){
 0x4300=>CarPlayAvailability::decode(&p).unwrap().encode(),
 0x4301=>CarPlayStartSession::decode(&p).unwrap().encode(),
 0x4e0d=>WirelessCarPlayUpdate::decode(&p).unwrap().encode(),
 0x4e0e=>DeviceTransportIdentifierNotification::decode(&p).unwrap().encode(),_=>panic!("unsupported")};
 println!("{}",out.iter().map(|b|format!("{b:02x}")).collect::<String>());
}}

// GPL-3.0-or-later. Routing helpers required to compile the reference crate.
// The tested server::serve receives explicit Read/Write IO and calls neither.
pub fn connect(addr:&str,_timeout:std::time::Duration)->std::io::Result<std::net::TcpStream>{std::net::TcpStream::connect(addr)}
pub mod bridge{pub fn from_usb(listener:&std::net::TcpListener)->impl Iterator<Item=std::net::TcpStream>+'_ {listener.incoming().filter_map(Result::ok)}}

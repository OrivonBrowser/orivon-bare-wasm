// What the kit's standard library and libc crate (rust/) have to answer as on Linux: this program prints the same there.
use std::net::{TcpListener, ToSocketAddrs, UdpSocket};
use std::os::unix::fs::{MetadataExt, PermissionsExt};
use std::sync::Arc;

// build.rs has the linker put this in the place of the C library's, by the word a .pc file uses for it.
extern "C" { fn getppid() -> i32; }
#[no_mangle] pub extern "C" fn __wrap_getppid() -> i32 { 4242 }

fn main() {
    println!("wrapped {}", unsafe { getppid() } == 4242);
    let lock = Arc::new(parking_lot::Mutex::new(0));
    let held = lock.lock();
    let other = { let lock = lock.clone(); std::thread::spawn(move || *lock.lock() += 1) };
    std::thread::sleep(std::time::Duration::from_millis(50));
    drop(held);
    other.join().unwrap();
    println!("lock {}", *lock.lock());
    let to = UdpSocket::bind("127.0.0.1:47200").unwrap();
    let from = UdpSocket::bind("127.0.0.1:47201").unwrap();
    from.send_to(b"x", "127.0.0.1:47200").unwrap();
    println!("sender {}", to.recv_from(&mut [0; 4]).unwrap().1);
    println!("loopback {}", "localhost:80".to_socket_addrs().unwrap().any(|a| a.to_string() == "[::1]:80"));
    let listener = TcpListener::bind("127.0.0.1:0").unwrap();
    let at = listener.local_addr().unwrap();
    let client = std::net::TcpStream::connect(at).unwrap();
    println!("a free port {}", at.port() != 0 && client.peer_addr().unwrap() == at);
    let path = std::env::temp_dir().join("kit-rust");
    std::fs::write(&path, "text").unwrap();
    let file = std::fs::File::open(&path).unwrap();
    println!("descriptor {}", file.try_clone().is_ok());
    file.lock().unwrap();
    println!("locked {}", std::fs::File::open(&path).unwrap().try_lock().is_err());
    std::fs::set_permissions(&path, std::fs::Permissions::from_mode(0o600)).unwrap();
    println!("mode {:o}", std::fs::metadata(&path).unwrap().mode() & 0o777);
    std::fs::remove_file(&path).unwrap();
    let child = std::process::Command::new("sh").env("PATH", "/none:/usr/bin:/bin").args(["-c", "echo out; exit 3"]).output().unwrap();
    println!("child {} {}", child.status.code().unwrap(), String::from_utf8_lossy(&child.stdout).trim());
    // The number 1, which is no function: who asks for the handler before gets it back.
    extern "C" fn handler(_: i32) {}
    unsafe {
        libc::signal(libc::SIGUSR1, libc::SIG_IGN);
        libc::raise(libc::SIGUSR1);
        println!("ignored {}", libc::signal(libc::SIGUSR1, handler as *const () as usize) == libc::SIG_IGN);
    }
    let pair = Arc::new((std::sync::Mutex::new(false), std::sync::Condvar::new()));
    let set = pair.clone();
    let held = pair.0.lock().unwrap();
    std::thread::spawn(move || { *set.0.lock().unwrap() = true; set.1.notify_one(); });
    let (held, waited) = pair.1.wait_timeout_while(held, std::time::Duration::MAX, |done| !*done).unwrap();
    println!("wait ends by the wake {}", *held && !waited.timed_out());
}

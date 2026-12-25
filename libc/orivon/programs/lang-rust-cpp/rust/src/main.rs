#[cfg(unix)]
use mio::net::UnixStream as MioStream;
#[cfg(not(unix))]
use mio::net::{TcpListener as MioListener, TcpStream as MioStream};
use mio::{Events, Interest, Poll, Token, Waker};
use std::io::{Read, Write};
use std::process::Stdio;
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::Arc;
use std::time::{Duration, Instant};
use tokio::io::{AsyncBufReadExt, AsyncReadExt, AsyncWriteExt, BufReader};
#[cfg(unix)]
use tokio::net::{UnixListener, UnixStream};
#[cfg(not(unix))]
use tokio::net::{TcpListener, TcpStream};
use tokio::process::Command;
use tokio::signal::unix::{signal, SignalKind};

static HITS: AtomicUsize = AtomicUsize::new(0);
extern "C" fn hit(_: libc::c_int) {
    HITS.fetch_add(1, Ordering::SeqCst);
}

extern "C" {
    #[link_name = "pipe"]
    fn c_pipe(fds: *mut libc::c_int) -> libc::c_int;
}

unsafe fn unix_listener() {
    let path = format!("/tmp/rt-u{}", std::process::id());
    let mut addr: libc::sockaddr_un = std::mem::zeroed();
    addr.sun_family = libc::AF_UNIX as _;
    for (i, b) in path.bytes().enumerate() {
        addr.sun_path[i] = b as _;
    }
    let len = (std::mem::offset_of!(libc::sockaddr_un, sun_path) + path.len() + 1) as libc::socklen_t;
    let at = (&addr as *const libc::sockaddr_un).cast();
    let server = libc::socket(libc::AF_UNIX, libc::SOCK_STREAM, 0);
    println!("unix bind {} listen {}", libc::bind(server, at, len), libc::listen(server, 4));
    let client = libc::socket(libc::AF_UNIX, libc::SOCK_STREAM, 0);
    println!("unix connect {}", libc::connect(client, at, len));
    let one = libc::accept(server, std::ptr::null_mut(), std::ptr::null_mut());
    libc::write(client, b"via path".as_ptr().cast(), 8);
    let mut buf = [0u8; 16];
    let n = libc::read(one, buf.as_mut_ptr().cast(), 16);
    println!("unix got {}", String::from_utf8_lossy(&buf[..n.max(0) as usize]));
    libc::close(one);
    libc::close(client);
    libc::close(server);
    let _ = std::fs::remove_file(&path);
}

fn libc_part() {
    unsafe {
        let mut fds = [0; 2];
        println!("pipe {}", c_pipe(fds.as_mut_ptr()));
        #[cfg(any(unix, feature = "fork"))]
        {
        let child = libc::fork();
        if child == 0 {
            libc::write(fds[1], b"from child".as_ptr().cast(), 10);
            libc::_exit(7);
        }
        libc::close(fds[1]);
        let mut buf = [0u8; 32];
        let n = libc::read(fds[0], buf.as_mut_ptr().cast(), 32);
        let mut status = 0;
        let got = libc::waitpid(child, &mut status, 0);
        println!(
            "fork read {} exit {} {}",
            std::str::from_utf8(&buf[..n as usize]).unwrap(),
            got == child,
            libc::WEXITSTATUS(status)
        );
        }
        libc::close(fds[0]);
        let mut sa: libc::sigaction = std::mem::zeroed();
        sa.sa_sigaction = hit as usize;
        libc::sigemptyset(&mut sa.sa_mask);
        libc::sigaction(libc::SIGUSR1, &sa, std::ptr::null_mut());
        libc::raise(libc::SIGUSR1);
        println!("signal hits {}", HITS.load(Ordering::SeqCst));
        let mut sv = [0; 2];
        println!("socketpair {}", libc::socketpair(libc::AF_UNIX, libc::SOCK_STREAM, 0, sv.as_mut_ptr()));
        libc::write(sv[0], b"x".as_ptr().cast(), 1);
        let mut p = libc::pollfd { fd: sv[1], events: libc::POLLIN, revents: 0 };
        println!("poll {} {}", libc::poll(&mut p, 1, 1000), p.revents & libc::POLLIN != 0);
        libc::close(sv[0]);
        libc::close(sv[1]);
        unix_listener();
        println!("isatty {} getppid>0 {}", libc::isatty(100), libc::getppid() > 0);
    }
}

// std::fs::read_dir reads struct dirent through the layout Rust's libc crate declares.
fn dir_part() {
    let dir = std::env::temp_dir().join(format!("rt-dir-{}", std::process::id()));
    std::fs::create_dir_all(dir.join("folder")).unwrap();
    std::fs::write(dir.join("file"), b"x").unwrap();
    let mut seen: Vec<String> = std::fs::read_dir(&dir)
        .unwrap()
        .map(|e| {
            let e = e.unwrap();
            format!("{}:{}", e.file_name().to_string_lossy(), e.file_type().unwrap().is_dir())
        })
        .collect();
    seen.sort();
    std::fs::remove_dir_all(&dir).unwrap();
    println!("read_dir {:?} gone {}", seen, !dir.exists());
}

fn mio_part() -> std::io::Result<()> {
    let mut poll = Poll::new()?;
    let mut events = Events::with_capacity(8);
    let waker = Arc::new(Waker::new(poll.registry(), Token(9))?);
    #[cfg(unix)]
    let (mut a, mut b) = MioStream::pair()?;
    #[cfg(not(unix))]
    let (mut a, mut b) = {
        let l = MioListener::bind("127.0.0.1:47811".parse().unwrap())?;
        let a = std::net::TcpStream::connect("127.0.0.1:47811")?;
        a.set_nonblocking(true)?;
        std::thread::sleep(Duration::from_millis(50));
        (MioStream::from_std(a), l.accept()?.0)
    };
    poll.registry().register(&mut b, Token(1), Interest::READABLE)?;
    let w = waker.clone();
    let t = std::thread::spawn(move || {
        std::thread::sleep(Duration::from_millis(50));
        w.wake().unwrap();
    });
    poll.poll(&mut events, Some(Duration::from_secs(5)))?;
    println!("mio waker {}", events.iter().any(|e| e.token() == Token(9)));
    t.join().unwrap();
    a.write_all(b"hello")?;
    poll.poll(&mut events, Some(Duration::from_secs(5)))?;
    println!("mio readable {}", events.iter().any(|e| e.token() == Token(1) && e.is_readable()));
    let mut buf = [0; 16];
    let n = b.read(&mut buf)?;
    println!("mio got {}", String::from_utf8_lossy(&buf[..n]));
    println!("mio wouldblock {:?}", b.read(&mut buf).map_err(|e| e.kind()));
    drop(a);
    poll.poll(&mut events, Some(Duration::from_secs(5)))?;
    println!("mio closed {}", events.iter().any(|e| e.token() == Token(1) && e.is_read_closed()));
    let start = Instant::now();
    poll.poll(&mut events, Some(Duration::from_millis(60)))?;
    println!("mio timeout {} {}", events.is_empty(), start.elapsed() >= Duration::from_millis(55));
    Ok(())
}
#[cfg(unix)]
async fn sockets_part() -> std::io::Result<()> {
    let dir = std::env::temp_dir().join(format!("rt-{}", std::process::id()));
    std::fs::create_dir_all(&dir)?;
    let path = dir.join("s");
    let listener = UnixListener::bind(&path)?;
    let server = tokio::spawn(async move {
        let (mut s, _) = listener.accept().await.unwrap();
        let mut buf = [0; 4];
        s.read_exact(&mut buf).await.unwrap();
        s.write_all(b"pong").await.unwrap();
        String::from_utf8(buf.to_vec()).unwrap()
    });
    let mut c = UnixStream::connect(&path).await?;
    c.write_all(b"ping").await?;
    let mut buf = Vec::new();
    c.read_to_end(&mut buf).await?;
    println!("unix {} {}", server.await.unwrap(), String::from_utf8_lossy(&buf));
    let (mut x, mut y) = UnixStream::pair()?;
    x.write_all(b"pair").await?;
    let mut four = [0; 4];
    y.read_exact(&mut four).await?;
    println!("pair {}", String::from_utf8_lossy(&four));
    std::fs::remove_dir_all(&dir)?;

    Ok(())
}
#[cfg(not(unix))]
async fn sockets_part() -> std::io::Result<()> {
    let listener = TcpListener::bind("127.0.0.1:47812").await?;
    let addr = "127.0.0.1:47812";
    let server = tokio::spawn(async move {
        let (mut s, _) = listener.accept().await.unwrap();
        let mut buf = [0; 4];
        s.read_exact(&mut buf).await.unwrap();
        s.write_all(b"pong").await.unwrap();
        String::from_utf8(buf.to_vec()).unwrap()
    });
    let mut c = TcpStream::connect(addr).await?;
    c.write_all(b"ping").await?;
    let mut buf = Vec::new();
    c.read_to_end(&mut buf).await?;
    println!("tcp {} {}", server.await.unwrap(), String::from_utf8_lossy(&buf));
    Ok(())
}
#[cfg(unix)]
async fn tokio_process() -> std::io::Result<()> {
    let out = Command::new("/bin/sh").args(["-c", "echo out; echo err >&2; exit 3"]).output().await;
    match out {
        Ok(o) => println!("output {:?} {:?} {:?}", String::from_utf8_lossy(&o.stdout), String::from_utf8_lossy(&o.stderr), o.status.code()),
        Err(e) => println!("output error {:?}", e.kind()),
    }
    let me = std::env::args().next().unwrap();
    let out = Command::new(&me).arg("child").env("RT_VAR", "v1").output().await;
    match out {
        Ok(o) => println!("self {:?} {:?}", String::from_utf8_lossy(&o.stdout), o.status.code()),
        Err(e) => println!("self error {e}"),
    }
    let mut child = Command::new(&me).arg("cat").stdin(Stdio::piped()).stdout(Stdio::piped()).spawn()?;
    let mut stdin = child.stdin.take().unwrap();
    stdin.write_all(b"one\ntwo\n").await?;
    drop(stdin);
    let mut lines = BufReader::new(child.stdout.take().unwrap()).lines();
    while let Some(l) = lines.next_line().await? {
        println!("line {l}");
    }
    println!("cat {:?}", child.wait().await?.code());
    let mut sleeper = Command::new(&me).arg("sleep").spawn()?;
    println!("try_wait {}", sleeper.try_wait()?.is_none());
    sleeper.kill().await?;
    let st = sleeper.wait().await?;
    println!("killed {}", !st.success());
    #[cfg(unix)]
    println!("signal {:?}", std::os::unix::process::ExitStatusExt::signal(&st));
    let missing = Command::new("/no/such/program").spawn();
    println!("missing {:?}", missing.map(|_| ()).map_err(|e| e.kind()));

    Ok(())
}

fn std_process() -> std::io::Result<()> {
    use std::io::BufRead;
    use std::process::Command as Std;
    let me = std::env::args().next().unwrap();
    match Std::new(&me).arg("child").env("RT_VAR", "v2").output() {
        Ok(o) => println!("std self {:?} {:?}", String::from_utf8_lossy(&o.stdout), o.status.code()),
        Err(e) => println!("std self error {e}"),
    }
    // A piped stdin that is closed: the child must see its end.
    #[cfg(unix)]
    {
        let mut child = Std::new(&me).arg("cat").stdin(Stdio::piped()).stdout(Stdio::piped()).spawn()?;
        std::io::Write::write_all(&mut child.stdin.take().unwrap(), b"three\nfour\n")?;
        for l in std::io::BufReader::new(child.stdout.take().unwrap()).lines() {
            println!("std line {}", l?);
        }
        println!("std cat {:?}", child.wait()?.code());
    }
    let mut child = Std::new(&me).arg("child").env("RT_VAR", "piped").stdin(Stdio::null()).stdout(Stdio::piped()).spawn()?;
    for l in std::io::BufReader::new(child.stdout.take().unwrap()).lines() {
        println!("std line {}", l?);
    }
    println!("std wait {:?}", child.wait()?.code());
    let mut sleeper = Std::new(&me).arg("sleep").spawn()?;
    println!("std try_wait {}", sleeper.try_wait()?.is_none());
    sleeper.kill()?;
    println!("std killed {}", !sleeper.wait()?.success());
    println!("std missing {:?}", Std::new("/no/such/program").spawn().map(|_| ()).map_err(|e| e.kind()));
    Ok(())
}
async fn tokio_part() -> std::io::Result<()> {
    let start = Instant::now();
    tokio::time::sleep(Duration::from_millis(40)).await;
    println!("sleep {}", start.elapsed() >= Duration::from_millis(40));
    let mut tick = tokio::time::interval(Duration::from_millis(10));
    for _ in 0..3 {
        tick.tick().await;
    }
    println!("interval ok");
    let late = tokio::time::timeout(Duration::from_millis(20), std::future::pending::<()>()).await;
    println!("timeout {}", late.is_err());

    sockets_part().await?;

    std_process()?;
    #[cfg(unix)]
    tokio_process().await?;

    let mut usr2 = signal(SignalKind::user_defined2())?;
    let mut term = signal(SignalKind::terminate())?;
    unsafe { libc::kill(libc::getpid(), libc::SIGUSR2) };
    let got = tokio::time::timeout(Duration::from_secs(2), usr2.recv()).await;
    println!("tokio sigusr2 {}", got.is_ok());
    unsafe { libc::kill(libc::getpid(), libc::SIGTERM) };
    let got = tokio::time::timeout(Duration::from_secs(2), term.recv()).await;
    println!("tokio sigterm {}", got.is_ok());

    let mut hs = Vec::new();
    for i in 0..8u32 {
        hs.push(tokio::spawn(async move {
            tokio::task::spawn_blocking(move || i * i).await.unwrap()
        }));
    }
    let mut sum = 0;
    for h in hs {
        sum += h.await.unwrap();
    }
    println!("blocking {sum}");
    Ok(())
}

fn main() {
    match std::env::args().nth(1).as_deref() {
        Some("child") => {
            println!("child {}", std::env::var("RT_VAR").unwrap_or_default());
            return;
        }
        Some("cat") => {
            std::io::copy(&mut std::io::stdin(), &mut std::io::stdout()).unwrap();
            return;
        }
        Some("sleep") => {
            std::thread::sleep(Duration::from_secs(30));
            return;
        }
        _ => {}
    }
    dir_part();
    libc_part();
    if let Err(e) = mio_part() {
        println!("mio error {e}");
    }
    for multi in [false, true] {
        println!("-- tokio {}", if multi { "multi" } else { "current" });
        let mut b = if multi { tokio::runtime::Builder::new_multi_thread() } else { tokio::runtime::Builder::new_current_thread() };
        let rt = b.enable_all().build().unwrap();
        if let Err(e) = rt.block_on(tokio_part()) {
            println!("tokio error {e}");
        }
    }
}

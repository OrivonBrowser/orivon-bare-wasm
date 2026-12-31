// What a crate that asks pkg-config hands on: words for the compiler that links, not for the linker.
fn main() {
    println!("cargo:rustc-link-arg=-Wl,--wrap=getppid,--error-limit=0");
}

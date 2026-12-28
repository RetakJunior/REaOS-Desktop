#![no_std]
#![no_main]
#[path = "../../apps/mod.rs"]
mod apps;
#[path = "../../desktop/mod.rs"]
mod desktop;
mod disk;
mod fs;
mod input;
#[path = "../../installer/mod.rs"]
mod installer;
mod process;
use boot_info::BootInfo;
use core::arch::{asm, global_asm};

global_asm!(
    ".section .entry,\"ax\"",
    " .global _start",
    "_start:",
    "cli",
    "cld",
    "call main",
    "ud2"
);
fn out(port: u16, val: u8) {
    unsafe { asm!("out dx,al",in("dx")port,in("al")val,options(nostack)) }
}
fn read(port: u16) -> u8 {
    unsafe {
        let v: u8;
        asm!("in al,dx",in("dx")port,out("al")v,options(nostack));
        v
    }
}
fn log(s: &str) {
    for c in s.bytes() {
        for _ in 0..10000 {
            if read(0x3fd) & 32 != 0 {
                break;
            }
        }
        out(0x3f8, c)
    }
    out(0x3f8, 10)
}
#[panic_handler]
fn panic(_: &core::panic::PanicInfo) -> ! {
    log("PANIC");
    loop {
        unsafe { asm!("cli; hlt") }
    }
}
#[no_mangle]
extern "C" fn main(b: &'static BootInfo) -> ! {
    for (p, v) in [(1, 0), (3, 128), (0, 1), (1, 0), (3, 3), (2, 199), (4, 11)] {
        out(0x3f8 + p, v);
    }
    log(if b.efi != 0 {
        "REaOS 0.0.1 UEFI"
    } else {
        "REaOS 0.0.1 BIOS"
    });
    assert!(b.magic == boot_info::MAGIC && b.count > 0 && b.count <= 128);
    assert!(
        b.width >= 800
            && b.height >= 600
            && b.stride >= b.width
            && b.stride <= 8192
            && b.height <= 4096
            && b.pixels > 0
    );
    if fs::mount().is_some() {
        log("DATA OK")
    } else {
        log("DATA FAIL")
    }
    if installer::target().is_some() {
        log("BLANK OK")
    }
    let live = installer::live();
    log(if live { "LIVE" } else { "DISK" });
    input::init();
    desktop::run(b, live)
}

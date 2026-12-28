#![no_std]
#![no_main]
use boot_info::*;
use core::{mem::transmute, ptr};

static KERNEL: &[u8] = include_bytes!("../../../out/kernel.bin");
const ERROR: usize = 1 << 63;
const GOP: [u32; 4] = [0x9042a9de, 0x4a3823dc, 0xde7afb96, 0x6a5180d0];
#[repr(C)]
struct Mode {
    max: u32,
    current: u32,
    info: *const u32,
    size: usize,
    base: u64,
    bytes: usize,
}
#[repr(C)]
struct Graphics {
    query: unsafe extern "efiapi" fn(*mut Self, u32, *mut usize, *mut *const u32) -> usize,
    set: unsafe extern "efiapi" fn(*mut Self, u32) -> usize,
    blt: usize,
    mode: *const Mode,
}
#[panic_handler]
fn panic(_: &core::panic::PanicInfo) -> ! {
    loop {
        core::hint::spin_loop()
    }
}

// UEFI x64 system table and boot services have a 24-byte table header.
#[no_mangle]
unsafe extern "efiapi" fn efi_main(image: usize, table: *const usize) -> usize {
    let bs = (*table.add(12) as *const usize).add(3);
    let allocate: extern "efiapi" fn(u32, u32, usize, *mut u64) -> usize = transmute(*bs.add(2));
    let map: extern "efiapi" fn(*mut usize, *mut u8, *mut usize, *mut usize, *mut u32) -> usize =
        transmute(*bs.add(4));
    let exit: extern "efiapi" fn(usize, usize) -> usize = transmute(*bs.add(26));
    let locate: extern "efiapi" fn(*const u32, usize, *mut *mut Graphics) -> usize =
        transmute(*bs.add(37));
    let free: extern "efiapi" fn(*const u32) -> usize = transmute(*bs.add(6));
    let mut g = ptr::null_mut();
    if locate(GOP.as_ptr(), 0, &mut g) != 0 {
        return ERROR | 14;
    }
    for i in 0..(*(*g).mode).max {
        let mut n = 0;
        let mut info = ptr::null();
        if ((*g).query)(g, i, &mut n, &mut info) == 0 {
            let ok = *info.add(1) == 1024 && *info.add(2) == 768 && *info.add(3) < 2;
            free(info);
            if ok && ((*g).set)(g, i) == 0 {
                break;
            }
        }
    }
    let mode = &*(*g).mode;
    let i = mode.info;
    if *i.add(3) > 1 || mode.base == 0 {
        return ERROR | 3;
    }
    let mut addr = BASE as u64;
    if allocate(2, 2, SIZE / 4096, &mut addr) != 0 {
        return ERROR | 9;
    }
    ptr::write_bytes(BASE as *mut u8, 0, SIZE);
    ptr::copy_nonoverlapping(KERNEL.as_ptr(), BASE as *mut u8, KERNEL.len());
    let data = &mut *((BASE + SIZE - 4096) as *mut BootInfo);
    data.magic = MAGIC;
    data.efi = 1;
    data.pixels = mode.base;
    data.width = *i.add(1);
    data.height = *i.add(2);
    data.stride = *i.add(8);
    data.rgb = (*i.add(3) == 0) as u32;
    let buf = (BASE + SIZE - 0x20000) as *mut u8;
    for _ in 0..3 {
        let (mut len, mut key, mut step, mut ver) = (0x1f000, 0, 0, 0);
        if map(&mut len, buf, &mut key, &mut step, &mut ver) != 0 || step < 40 {
            return ERROR | 9;
        }
        data.count = 0;
        for j in 0..len / step {
            let p = buf.add(j * step) as *const u64;
            if *p as u32 == 7 && data.count < 128 {
                data.regions[data.count as usize] = Region {
                    start: *p.add(1),
                    len: *p.add(3) * 4096,
                    kind: 1,
                    flags: 1,
                };
                data.count += 1;
            }
        }
        if exit(image, key) == 0 {
            core::arch::asm!("cli","cld","mov rsp, 0x1fd0000","jmp rax",in("rax") BASE,in("rdi") data, options(noreturn));
        }
    }
    ERROR | 2
}

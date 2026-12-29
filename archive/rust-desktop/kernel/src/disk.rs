use super::{asm, out, read};
pub type Sector = [u8; 512];
fn wait(base: u16, data: bool) -> Option<()> {
    for _ in 0..1_000_000 {
        let s = read(base + 7);
        if s == 0xff || s == 0 {
            return None;
        }
        if s & 128 == 0 {
            if s & 33 != 0 {
                return None;
            }
            if !data || s & 8 != 0 {
                return Some(());
            }
        }
    }
    None
}
fn select(base: u16, value: u8) {
    out(base + 6, value);
    for _ in 0..5 {
        read(base + 0x206);
    }
}
fn get_words(port: u16, buf: &mut [u8]) {
    for w in buf.chunks_exact_mut(2) {
        let a: u16;
        unsafe { asm!("in ax,dx",in("dx")port,out("ax")a,options(nostack)) }
        w.copy_from_slice(&a.to_le_bytes());
    }
}
fn send(port: u16, buf: &[u8]) {
    for w in buf.chunks_exact(2) {
        unsafe {
            asm!("out dx,ax",in("dx")port,in("ax")u16::from_le_bytes([w[0],w[1]]),options(nostack))
        }
    }
}
pub fn num(a: &[u8], i: usize) -> u32 {
    u32::from_le_bytes(a[i..i + 4].try_into().unwrap())
}
pub fn word(a: &[u8], i: usize) -> usize {
    u16::from_le_bytes([a[i], a[i + 1]]) as usize
}
pub fn identify(data: bool) -> Option<()> {
    select(0x1f0, if data { 0xb0 } else { 0xa0 });
    for i in 2..6 {
        out(0x1f0 + i, 0)
    }
    out(0x1f7, 0xec);
    wait(0x1f0, true)?;
    let mut id = [0; 512];
    get_words(0x1f0, &mut id);
    if &id[54..62] != b"BVXOH RA" || num(&id, 120) != if data { 131072 } else { 65536 } {
        return None;
    }
    Some(())
}
fn cmd(data: bool, n: u32, op: u8) -> Option<()> {
    if n >= if data { 131072 } else { 65536 } {
        return None;
    }
    select(0x1f0, if data { 0xf0 } else { 0xe0 });
    wait(0x1f0, false)?;
    out(0x1f2, 1);
    out(0x1f3, n as u8);
    out(0x1f4, (n >> 8) as u8);
    out(0x1f5, (n >> 16) as u8);
    out(0x1f7, op);
    wait(0x1f0, true)
}
pub fn load(data: bool, n: u32) -> Option<Sector> {
    cmd(data, n, 0x20)?;
    let mut a = [0; 512];
    get_words(0x1f0, &mut a);
    Some(a)
}
pub fn store(data: bool, n: u32, buf: &Sector) -> Option<()> {
    cmd(data, n, 0x30)?;
    send(0x1f0, buf);
    wait(0x1f0, false)?;
    out(0x1f7, 0xe7);
    wait(0x1f0, false)?;
    (load(data, n)? == *buf).then_some(())
}
pub fn cd(n: u32) -> Option<[u8; 2048]> {
    select(0x170, 0xa0);
    out(0x171, 0);
    out(0x174, 0);
    out(0x175, 8);
    out(0x177, 0xa0);
    wait(0x170, true)?;
    let mut packet = [0; 12];
    packet[0] = 0x28;
    packet[2..6].copy_from_slice(&n.to_be_bytes());
    packet[8] = 1;
    send(0x170, &packet);
    let mut a = [0; 2048];
    wait(0x170, true)?;
    if read(0x174) != 0 || read(0x175) != 8 {
        return None;
    }
    get_words(0x170, &mut a);
    wait(0x170, false)?;
    Some(a)
}

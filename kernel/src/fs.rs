//! Small FAT32 volume for the lab. One sector per file, short names only.
use crate::disk::*;
const ROOT: u32 = 32 + 2 * 1009;
pub const NOTE: [u8; 11] = *b"NOT     TXT";
pub const PREF: [u8; 11] = *b"REACFG  DAT";
pub fn mount() -> Option<()> {
    identify(true)?;
    let b = load(true, 0)?;
    (word(&b, 11) == 512
        && b[13] == 1
        && word(&b, 14) == 32
        && b[16] == 2
        && num(&b, 32) == 131072
        && num(&b, 36) == 1009
        && num(&b, 44) == 2
        && num(&b, 67) == 0x52454131
        && &b[71..82] == b"READATA    "
        && word(&b, 510) == 0xaa55)
        .then_some(())
}
pub fn root() -> Option<Sector> {
    mount()?;
    load(true, ROOT)
}
fn entry(dir: &Sector, name: &[u8; 11]) -> Option<usize> {
    (32..512).step_by(32).find(|i| dir[*i..*i + 11] == *name)
}
pub fn note_name() -> Option<[u8; 11]> {
    let d = root()?;
    for e in d.chunks_exact(32) {
        if &e[8..11] == b"TXT" && e[11] == 32 {
            return e[..11].try_into().ok();
        }
    }
    Some(NOTE)
}
pub fn get(name: &[u8; 11], buf: &mut Sector) -> Option<usize> {
    let d = root()?;
    let Some(i) = entry(&d, name) else {
        return Some(0);
    };
    let n = word(&d, i + 26);
    let size = num(&d, i + 28) as usize;
    if !(3..128).contains(&n) || size > 512 || d[i + 11] != 32 {
        return None;
    }
    *buf = load(true, ROOT + n as u32 - 2)?;
    Some(size)
}
pub fn rename(old: &[u8; 11], new: &[u8; 11]) -> Option<()> {
    let mut d = root()?;
    let i = entry(&d, old)?;
    if entry(&d, new).is_some() {
        return None;
    }
    d[i..i + 11].copy_from_slice(new);
    store(true, ROOT, &d)
}
pub fn put(name: &[u8; 11], bytes: &[u8], folder: bool) -> Option<()> {
    if bytes.len() > 512 {
        return None;
    }
    let mut d = root()?;
    let prior = entry(&d, name);
    if prior.is_some() && folder {
        return None;
    }
    let i = prior.or_else(|| (32..512).step_by(32).find(|&j| d[j] == 0))?;
    let old = word(&d, i + 26);
    let mut fat = load(true, 32)?;
    if fat != load(true, 1041)?
        || old >= 128
        || (old != 0 && (old < 3 || num(&fat, old * 4) < 0x0ffffff8))
    {
        return None;
    }
    let n = (3..128).find(|&j| num(&fat, 4 * j) == 0)?;
    let mut a = [0; 512];
    a[..bytes.len()].copy_from_slice(bytes);
    if folder {
        a[..12].copy_from_slice(b".          \x10");
        a[26] = n as u8;
        a[32..44].copy_from_slice(b"..         \x10");
    }
    store(true, ROOT + n as u32 - 2, &a)?;
    fat[n * 4..n * 4 + 4].copy_from_slice(&0x0fffffffu32.to_le_bytes());
    store(true, 32, &fat)?;
    store(true, 1041, &fat)?;
    d[i..i + 11].copy_from_slice(name);
    d[i + 11] = if folder { 16 } else { 32 };
    d[i + 26..i + 28].copy_from_slice(&(n as u16).to_le_bytes());
    d[i + 28..i + 32].copy_from_slice(&(bytes.len() as u32).to_le_bytes());
    store(true, ROOT, &d)?;
    if old >= 3 {
        fat[old * 4..old * 4 + 4].fill(0);
        store(true, 32, &fat)?;
        store(true, 1041, &fat)?
    }
    Some(())
}

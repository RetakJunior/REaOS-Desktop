use crate::{disk::*, fs, log};
pub fn live() -> bool {
    for _ in 0..3 {
        if let Some(d) = cd(16) {
            return &d[1..6] == b"CD001" && &d[40..49] == b"REAOS_001";
        }
    }
    false
}
pub fn target() -> Option<Sector> {
    identify(false)?;
    let s = load(false, 0)?;
    (&s[..16] == b"REAOS-EMPTY-V1!!" && s[32..].iter().all(|x| *x == 0)).then_some(s)
}
pub fn install() -> Option<()> {
    let token = target()?;
    fs::mount()?;
    if !live() {
        return None;
    }
    let record = cd(17)?;
    if &record[7..30] != b"EL TORITO SPECIFICATION" {
        return None;
    }
    let cat = cd(num(&record, 71))?;
    if cat[32] != 0x88 || cat[65] != 0xef || cat[96] != 0x88 {
        return None;
    }
    let bios = num(&cat, 40);
    let efi = num(&cat, 104);
    let first = cd(bios)?;
    let len = num(&first, 16);
    if num(&first, 12) != bios
        || !(4096..=458752).contains(&len)
        || len % 2048 != 0
        || word(&first, 510) != 0xaa55
        || word(&cat, 102) != 16384
    {
        return None;
    }
    log("INSTALL checking blank system VDI");
    for j in 1..65536 {
        if load(false, j)? != [0; 512] {
            return None;
        }
    }
    if target()? != token {
        return None;
    }
    log("INSTALL copying BIOS and ESP");
    for (start, count, base) in [(bios + 1, len / 2048 - 1, 4), (efi, 4096, 2048)] {
        for j in 0..count {
            let block = cd(start + j)?;
            for (k, s) in block.chunks_exact(512).enumerate() {
                if s.iter().any(|v| *v != 0) {
                    store(false, base + j * 4 + k as u32, s.try_into().ok()?)?;
                }
            }
        }
    }
    let mut boot = [0; 512];
    boot[..440].copy_from_slice(&first[..440]);
    boot[8..64].fill(0);
    boot[440..444].copy_from_slice(&token[16..20]);
    boot[446] = 128;
    boot[450] = 0xef;
    boot[454..458].copy_from_slice(&2048u32.to_le_bytes());
    boot[458..462].copy_from_slice(&16384u32.to_le_bytes());
    boot[510] = 85;
    boot[511] = 170;
    if target()? != token {
        return None;
    }
    store(false, 0, &boot)?;
    log("INSTALL OK");
    Some(())
}

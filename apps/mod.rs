use crate::fs;
use core::fmt::Write;
pub const NAMES: [&str; 6] = [
    "Terminal",
    "Hesap Makinesi",
    "Not Defteri",
    "Dosyalar",
    "Ayarlar",
    "Görev Yöneticisi",
];
pub struct Text {
    pub buf: [u8; 512],
    pub len: usize,
}
impl Text {
    pub const fn new() -> Self {
        Self {
            buf: [0; 512],
            len: 0,
        }
    }
    pub fn str(&self) -> &str {
        core::str::from_utf8(&self.buf[..self.len]).unwrap_or("?")
    }
    pub fn set(&mut self, s: &str) {
        self.len = 0;
        let _ = self.write_str(s);
    }
    pub fn load(&mut self, n: &[u8; 11]) -> Option<()> {
        self.len = fs::get(n, &mut self.buf)?;
        core::str::from_utf8(&self.buf[..self.len]).ok()?;
        Some(())
    }
}
impl Write for Text {
    fn write_str(&mut self, s: &str) -> core::fmt::Result {
        let end = self.len + s.len();
        if end > 512 {
            return Err(core::fmt::Error);
        }
        self.buf[self.len..end].copy_from_slice(s.as_bytes());
        self.len = end;
        Ok(())
    }
}
pub fn list(t: &mut Text) {
    t.len = 0;
    if let Some(d) = fs::root() {
        for e in d[32..].chunks_exact(32) {
            if e[0] == 0 {
                break;
            }
            let n = core::str::from_utf8(&e[..8]).unwrap_or("?").trim_end();
            let ext = core::str::from_utf8(&e[8..11]).unwrap_or("").trim_end();
            let _ = writeln!(t, "{}{}{}", n, if e[11] == 16 { "/" } else { "." }, ext);
        }
    } else {
        t.set("Veri diski yok")
    }
}
pub fn terminal(op: u64, t: &Text, result: &mut Text, sub: &mut bool) {
    let s = t.str().trim();
    use rea_abi::*;
    match op {
        HELP => result.set("help  ls  cd  pwd  cat  clear"),
        PWD => result.set(if *sub { "/BELGELER" } else { "/" }),
        LIST => {
            if *sub {
                result.set("")
            } else {
                list(result)
            }
        }
        HOME => {
            *sub = false;
            result.set("/")
        }
        CD if fs::root().is_some_and(|d| d.chunks_exact(32).any(|e| &e[..8] == b"BELGELER")) => {
            *sub = true;
            result.set("/BELGELER")
        }
        CLEAR => result.set(""),
        _ => {
            if !*sub && s.starts_with("cat ") {
                if let Some(n) = fs::note_name() {
                    let name = core::str::from_utf8(&n[..8]).unwrap_or("").trim();
                    if s[4..]
                        .split('.')
                        .next()
                        .unwrap_or("")
                        .eq_ignore_ascii_case(name)
                        && result.load(&n).is_some()
                    {
                        return;
                    }
                }
            }
            result.set("Bulunamadı. Yardım için help")
        }
    }
}

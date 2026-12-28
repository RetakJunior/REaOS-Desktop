use crate::BootInfo;
const FONT: &[u8] = include_bytes!("../out/font.bin");
pub const WHITE: u32 = 0xf6f8ff;
pub const INK: u32 = 0x111a33;
pub const BLUE: u32 = 0x335cde;
pub const MINT: u32 = 0x76ead2;
pub struct Canvas {
    pub w: i32,
    pub h: i32,
    buf: &'static mut [u32],
    old: &'static mut [u32],
}
static mut A: [u32; 1024 * 768] = [0; 1024 * 768];
static mut B: [u32; 1024 * 768] = [0; 1024 * 768];
impl Canvas {
    pub unsafe fn new(b: &BootInfo) -> Self {
        Self {
            w: b.width.min(1024) as i32,
            h: b.height.min(768) as i32,
            buf: &mut *core::ptr::addr_of_mut!(A),
            old: &mut *core::ptr::addr_of_mut!(B),
        }
    }
    pub fn rect(&mut self, x: i32, y: i32, w: i32, h: i32, c: u32) {
        let l = x.max(0);
        let r = (x + w).min(self.w);
        if r <= l {
            return;
        }
        for j in y.max(0)..(y + h).min(self.h) {
            let n = j * self.w;
            self.buf[(n + l) as usize..(n + r) as usize].fill(c);
        }
    }
    pub fn pill(&mut self, x: i32, y: i32, w: i32, h: i32, c: u32) {
        self.rect(x + 5, y, w - 10, h, c);
        self.rect(x + 2, y + 2, w - 4, h - 4, c);
        self.rect(x, y + 5, w, h - 10, c)
    }
    pub fn label(&mut self, x: i32, y: i32, s: &str, color: u32) {
        self.text(x, y, s, color, 1, 100, 1)
    }
    pub fn text(&mut self, x: i32, y: i32, s: &str, color: u32, z: i32, cols: i32, rows: i32) {
        let (mut a, mut b) = (0, 0);
        for ch in s.chars() {
            if ch == '\n' || a == cols {
                a = 0;
                b += 1;
                if ch == '\n' {
                    continue;
                }
            }
            if b >= rows {
                break;
            }
            let n = if ch.is_ascii() {
                ch as usize
            } else {
                "çğıöşüÇĞİÖŞÜ"
                    .chars()
                    .position(|v| v == ch)
                    .map_or(63, |v| 128 + v)
            };
            for r in 0..20 {
                let i = n * 40 + r * 2;
                let bits = u16::from_be_bytes([FONT[i], FONT[i + 1]]);
                for k in 0..10 {
                    if bits & (32768 >> k) != 0 {
                        self.rect(
                            x + (a * 10 + k) * z,
                            y + (b * 20 + r as i32) * z,
                            z,
                            z,
                            color,
                        )
                    }
                }
            }
            a += 1;
        }
    }
    pub fn button(&mut self, x: i32, y: i32, s: &str) {
        self.pill(x, y, 20 + s.chars().count() as i32 * 10, 30, BLUE);
        self.label(x + 10, y + 5, s, WHITE)
    }
    pub fn background(&mut self, theme: u8) {
        let (top, bottom) = match theme {
            1 => (0x312052, 0xf59384),
            2 => (0x083e4a, 0x76cfb6),
            _ => (0x16235f, 0x659ff1),
        };
        for y in 0..self.h {
            let channel =
                |n: i32| (((top >> n) & 255) * (self.h - y) + ((bottom >> n) & 255) * y) / self.h;
            self.rect(
                0,
                y,
                self.w,
                1,
                ((channel(16) << 16) | (channel(8) << 8) | channel(0)) as u32,
            )
        }
        for y in -74..=74 {
            let mut x = 74;
            while x * x + y * y > 74 * 74 {
                x -= 1
            }
            self.rect(self.w * 3 / 4 - x, self.h / 3 + y, 2 * x, 1, 0xffe1ae)
        }
        for (off, k, c) in [(0, 2, 0x394b95), (210, 3, 0x243868), (450, 4, 0x142343)] {
            for x in 0..self.w {
                let s = (x + off) % 720 - 360;
                let y = self.h * (k + 1) / 7 + (s * s / 780);
                self.rect(x, y, 1, self.h - y, c)
            }
        }
    }
    pub fn flush(&mut self, b: &BootInfo) {
        for y in 0..self.h as usize {
            for x in 0..self.w as usize {
                let i = y * self.w as usize + x;
                let c = self.buf[i];
                if c == self.old[i] {
                    continue;
                }
                self.old[i] = c;
                let p = if b.rgb != 0 {
                    (c & 0xff00) | ((c & 255) << 16) | (c >> 16)
                } else {
                    c
                };
                unsafe {
                    (b.pixels as *mut u32)
                        .add(y * b.stride as usize + x)
                        .write_volatile(p)
                }
            }
        }
    }
}

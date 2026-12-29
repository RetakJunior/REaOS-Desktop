mod paint;
use crate::{apps::*, fs, input::*, installer, log, BootInfo};
use paint::*;
const W: i32 = 460;
const H: i32 = 326;
const SHORT: [&str; 6] = [
    "Terminal",
    "Hesap",
    "Notlar",
    "Dosyalar",
    "Ayarlar",
    "Görevler",
];
struct Shell {
    jobs: crate::process::Scheduler,
    open: [bool; 6],
    order: [usize; 6],
    pos: [(i32, i32); 6],
    fields: [Text; 6],
    response: Text,
    sub: bool,
    dirty: bool,
    theme: u8,
    status: &'static str,
    mode: u8,
    down: bool,
    drag: Option<(usize, i32, i32)>,
    x: i32,
    y: i32,
}
impl Shell {
    fn top(&self) -> Option<usize> {
        self.order.iter().rev().copied().find(|&i| self.open[i])
    }
    fn focus(&mut self, i: usize) {
        self.open[i] = true;
        let j = self.order.iter().position(|&n| n == i).unwrap();
        self.order[j..].rotate_left(1);
        self.status = "";
        log(NAMES[i]);
    }
    fn close(&mut self, i: usize) {
        if i == 2 && self.dirty && self.status != "Kaydetmeden kapatmak için tekrar basın" {
            self.status = "Kaydetmeden kapatmak için tekrar basın";
            return;
        }
        if i == 2 {
            self.dirty = false;
            self.fields[2].len = 0;
            if let Some(n) = fs::note_name() {
                self.fields[2].load(&n);
            }
        }
        self.jobs.release(i);
        self.open[i] = false;
        self.status = "";
    }
    fn save(&mut self) {
        if fs::note_name()
            .and_then(|n| fs::put(&n, self.fields[2].str().as_bytes(), false))
            .is_some()
        {
            self.dirty = false;
            self.status = "Kaydedildi";
            log("SAVE OK")
        } else {
            self.status = "Yazılamadı";
            log("SAVE FAIL")
        }
    }
    fn key(&mut self, c: char) {
        if self.mode != 0 {
            match (self.mode, c) {
                (1, '1' | '\n') | (2, '\x1b') => {
                    self.mode = 0;
                    log("DESKTOP")
                }
                (1, '2') => self.mode = 2,
                (2, 'k') => self.mode = 3,
                (4 | 5, '\n') => self.mode = 0,
                _ => (),
            }
            return;
        }
        if (1..=6).contains(&(c as u32)) {
            self.focus(c as usize - 1);
            return;
        }
        let Some(i) = self.top() else { return };
        if c == '\x1b' {
            self.close(i);
            return;
        }
        self.status = "";
        let prev = self.fields[i].len;
        let Some(op) = self.jobs.dispatch(i, c, &mut self.fields[i]) else {
            log("WORKER FAULT");
            self.jobs.release(i);
            self.open[i] = false;
            return;
        };
        use rea_abi::*;
        match (i, op) {
            (0, HELP..=UNKNOWN) => {
                terminal(op, &self.fields[0], &mut self.response, &mut self.sub);
                self.fields[0].len = 0
            }
            (2, SAVE) => self.save(),
            (2, EDIT) => {
                let len = self.fields[2].len;
                self.dirty |= prev != len;
                if prev == len && c != '\x08' {
                    self.status = "Not sınırı 512 bayt"
                }
            }
            (3, OPEN) => self.focus(2),
            (3, CREATE) => {
                self.status = if fs::put(b"BELGELER   ", &[], true).is_some() {
                    "Klasör oluşturuldu"
                } else {
                    "Klasör oluşturulamadı"
                }
            }
            (3, RENAME) => {
                self.status = if fs::note_name()
                    .and_then(|n| {
                        fs::rename(
                            &n,
                            if n == fs::NOTE {
                                b"YAZI    TXT"
                            } else {
                                &fs::NOTE
                            },
                        )
                    })
                    .is_some()
                {
                    "Ad değişti"
                } else {
                    "Önce not kaydedin"
                }
            }
            (4, COLOR) if ('1'..='3').contains(&c) => {
                self.theme = c as u8 - b'1';
                self.status = if fs::put(&fs::PREF, &[self.theme], false).is_some() {
                    log("THEME OK");
                    "Kaydedildi"
                } else {
                    "Kaydedilemedi"
                }
            }
            (5, END) if ('1'..='6').contains(&c) => {
                let n = c as usize - 49;
                if self.open[n] {
                    self.close(n)
                }
            }
            _ => (),
        }
    }
    fn mouse(&mut self, dx: i32, dy: i32, down: bool, p: &Canvas) {
        self.x = (self.x + dx).clamp(0, p.w - 1);
        self.y = (self.y + dy).clamp(0, p.h - 1);
        let (x, y) = (self.x, self.y);
        let pressed = down && !self.down;
        self.down = down;
        if !down {
            self.drag = None;
            return;
        }
        if let Some((i, a, b)) = self.drag {
            self.pos[i] = ((x - a).clamp(0, p.w - W), (y - b).clamp(38, p.h - H - 60));
            return;
        }
        if !pressed {
            return;
        }
        if self.mode != 0 {
            let (a, b) = (x - p.w / 2 + 170, y - p.h / 2);
            if self.mode == 1 && (0..340).contains(&a) {
                if (0..43).contains(&b) {
                    self.key('1')
                } else if (52..95).contains(&b) {
                    self.key('2')
                }
            } else if self.mode == 2 && (55..86).contains(&b) && (0..90).contains(&a) {
                self.mode = 1
            } else if self.mode >= 4 {
                self.key('\n')
            }
            return;
        }
        if y >= p.h - 58 {
            let n = x - (p.w - 732) / 2;
            if (0..732).contains(&n) {
                self.focus((n / 122) as usize)
            }
            return;
        }
        for i in self.order.into_iter().rev() {
            let (a, b) = self.pos[i];
            let (u, v) = (x - a, y - b);
            if !self.open[i] || !(0..W).contains(&u) || !(0..H).contains(&v) {
                continue;
            }
            if v < 40 && u > W - 42 {
                self.close(i);
                return;
            }
            self.focus(i);
            if v < 40 {
                self.drag = Some((i, u, v));
                return;
            }
            match i {
                1 if (30..430).contains(&u) && (91..291).contains(&v) => self.key(
                    b"789/456*123-0c=+"[((v - 91) / 50 * 4 + (u - 30) / 100) as usize] as char,
                ),
                2 if v < 80 && u < 120 => self.save(),
                3 if v < 82 => self.key(if u < 110 {
                    '\n'
                } else if u < 250 {
                    'y'
                } else {
                    'r'
                }),
                4 if (100..160).contains(&v) && (15..435).contains(&u) => {
                    self.key((49 + (u - 15) / 140) as u8 as char)
                }
                5 if (54..288).contains(&v) && u >= 325 => {
                    self.key((49 + (v - 54) / 39) as u8 as char)
                }
                _ => (),
            }
            return;
        }
    }
    fn window(&self, p: &mut Canvas, i: usize) {
        let (x, y) = self.pos[i];
        let active = self.top() == Some(i);
        p.pill(x + 4, y + 6, W, H, 0x121931);
        p.pill(x, y, W, H, WHITE);
        p.pill(x, y, W, 40, if active { BLUE } else { 0x52638b });
        p.label(x + 16, y + 10, NAMES[i], WHITE);
        p.label(x + W - 27, y + 10, "x", WHITE);
        let a = x + 16;
        let s = self.fields[i].str();
        match i {
            0 => {
                p.rect(x, y + 40, W, H - 44, INK);
                p.text(a, y + 52, self.response.str(), MINT, 1, 42, 10);
                p.label(a, y + 280, ">", MINT);
                p.text(a + 20, y + 280, s, WHITE, 1, 40, 1)
            }
            1 => {
                p.text(a, y + 44, s, INK, 2, 21, 1);
                for (j, c) in "789/456*123-0c=+".as_bytes().chunks(1).enumerate() {
                    let (u, v) = (x + 30 + j as i32 % 4 * 100, y + 91 + j as i32 / 4 * 50);
                    p.pill(u, v, 93, 44, if j % 4 == 3 { BLUE } else { INK });
                    p.label(u + 42, v + 11, core::str::from_utf8(c).unwrap(), WHITE)
                }
            }
            2 => {
                p.button(a, y + 48, "Kaydet");
                p.label(
                    a + 100,
                    y + 53,
                    if self.dirty {
                        "*   Ctrl+S"
                    } else {
                        "    Ctrl+S"
                    },
                    BLUE,
                );
                p.text(a, y + 88, s, INK, 1, 42, 10)
            }
            3 => {
                p.button(a, y + 48, "Notu aç");
                p.button(a + 100, y + 48, "Yeni klasör");
                p.button(a + 242, y + 48, "Ad değiştir");
                let mut t = Text::new();
                list(&mut t);
                p.text(a, y + 98, t.str(), INK, 1, 42, 9)
            }
            4 => {
                p.label(a, y + 56, "Masaüstü rengi", INK);
                for (j, c) in [0x3659be, 0xaf567d, 0x126355].iter().enumerate() {
                    let u = a + 140 * j as i32;
                    p.pill(u, y + 100, 128, 60, *c);
                    p.label(
                        u + 15,
                        y + 120,
                        ["1 Deniz", "2 Günbatımı", "3 Orman"][j],
                        WHITE,
                    )
                }
            }
            _ => {
                for j in 0..6 {
                    if self.open[j] {
                        let v = y + 54 + j as i32 * 39;
                        p.label(a, v + 5, NAMES[j], INK);
                        p.button(x + 325, v, "Sonlandır")
                    }
                }
            }
        }
        if active {
            p.label(a, y + 299, self.status, BLUE)
        }
    }
    fn draw(&self, p: &mut Canvas) {
        p.background(self.theme);
        if self.mode != 0 {
            let (x, y) = (p.w / 2 - 170, p.h / 2);
            p.pill(x - 34, y - 143, 408, 280, INK);
            p.text(x, y - 110, "REaOS", WHITE, 3, 10, 1);
            p.label(x, y - 40, "Desktop    /    0.0.1", MINT);
            if self.mode == 1 {
                for (j, s) in ["1   REaOS'u Dene", "2   REaOS'u Kur"].iter().enumerate() {
                    let v = y + j as i32 * 52;
                    p.pill(x, v, 340, 43, if j == 0 { BLUE } else { 0x293757 });
                    p.label(x + 18, v + 11, s, WHITE)
                }
            } else {
                let s = match self.mode {
                    2 => "Hedef: REaOS sistem VDI (32 MiB)\nKurulumu onaylamak için K",
                    3 => "Disk denetleniyor ve kuruluyor...\nMakineyi kapatmayın.",
                    4 => "Kuruldu. ISO'yu çıkarıp yeniden\nbaşlatın. Enter: masaüstü",
                    _ => "Kurulum durdu. Diski kontrol edin.\nEnter: masaüstü",
                };
                p.text(x, y, s, WHITE, 1, 35, 4);
                if self.mode == 2 {
                    p.button(x, y + 55, "Vazgeç")
                }
            }
        } else {
            p.rect(0, 0, p.w, 36, INK);
            p.label(19, 8, "REaOS", MINT);
            p.label(98, 8, "Masaüstü", WHITE);
            p.label(p.w - 155, 8, "v0.0.1   x64", WHITE);
            let x = (p.w - 732) / 2;
            let y = p.h - 58;
            p.pill(x - 5, y, 742, 51, INK);
            for i in 0..6 {
                let a = x + 122 * i as i32;
                if self.top() == Some(i) {
                    p.pill(a, y + 5, 120, 41, BLUE)
                }
                if self.open[i] {
                    p.rect(a + 46, y + 42, 27, 3, MINT)
                }
                p.label(a + 14, y + 14, SHORT[i], WHITE)
            }
            for i in self.order {
                if self.open[i] {
                    self.window(p, i)
                }
            }
        }
        for j in 0..18 {
            p.rect(self.x, self.y + j, j * 2 / 3 + 2, 1, INK);
            if j > 1 && j < 16 {
                p.rect(self.x + 1, self.y + j, j * 2 / 3, 1, WHITE)
            }
        }
    }
}
pub fn run(b: &BootInfo, live: bool) -> ! {
    let mut p = unsafe { Canvas::new(b) };
    let mut shell = Shell {
        jobs: unsafe { crate::process::Scheduler::new(b) },
        open: [false; 6],
        order: [0, 1, 2, 3, 4, 5],
        pos: core::array::from_fn(|i| (50 + 45 * i as i32, 50 + 30 * i as i32)),
        fields: core::array::from_fn(|_| Text::new()),
        response: Text::new(),
        sub: false,
        dirty: false,
        theme: 0,
        status: "",
        mode: live as u8,
        down: false,
        drag: None,
        x: p.w / 2,
        y: p.h / 2,
    };
    shell
        .response
        .set("REaOS Terminal\nYardım için help yazın.");
    let mut cfg = [0; 512];
    if fs::get(&fs::PREF, &mut cfg) == Some(1) {
        shell.theme = cfg[0];
        log("THEME FOUND")
    }
    if let Some(n) = fs::note_name() {
        if shell.fields[2].load(&n).is_some() && shell.fields[2].len > 0 {
            log("NOTE FOUND")
        }
    }
    let mut input = Input::default();
    let mut repaint = true;
    log("SCREEN OK");
    loop {
        if repaint {
            shell.draw(&mut p);
            p.flush(b);
            repaint = false;
        }
        if shell.mode == 3 {
            shell.mode = if installer::install().is_some() {
                4
            } else {
                log("INSTALL FAIL");
                5
            };
            repaint = true;
            continue;
        }
        for _ in 0..32 {
            if let Some(e) = input.poll() {
                match e {
                    Event::Key(c) => shell.key(c),
                    Event::Click(x, y, d) => shell.mouse(x, y, d, &p),
                }
                repaint = true;
            } else if crate::read(0x64) & 1 == 0 {
                break;
            }
        }
        for _ in 0..500 {
            core::hint::spin_loop()
        }
    }
}

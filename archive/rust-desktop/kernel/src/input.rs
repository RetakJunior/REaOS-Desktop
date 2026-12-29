use crate::{out, read};
fn ready() {
    for _ in 0..100000 {
        if read(0x64) & 2 == 0 {
            break;
        }
    }
}
fn cmd(c: u8) {
    ready();
    out(0x64, c)
}
fn data(c: u8) {
    ready();
    out(0x60, c)
}
fn receive() -> u8 {
    for _ in 0..100000 {
        if read(0x64) & 1 != 0 {
            return read(0x60);
        }
    }
    0
}
pub fn init() {
    cmd(0xad);
    cmd(0xa7);
    for _ in 0..64 {
        if read(0x64) & 1 == 0 {
            break;
        }
        read(0x60);
    }
    cmd(0x60);
    data(0x44);
    cmd(0xae);
    cmd(0xa8);
    data(0xf4);
    receive();
    for c in [0xf6, 0xf4] {
        cmd(0xd4);
        data(c);
        receive();
    }
}
#[derive(Default)]
pub struct Input {
    packet: [u8; 3],
    idx: usize,
    ctrl: bool,
    shift: bool,
    prefix: bool,
}
pub enum Event {
    Click(i32, i32, bool),
    Key(char),
}
impl Input {
    pub fn poll(&mut self) -> Option<Event> {
        let s = read(0x64);
        if s & 1 == 0 {
            return None;
        }
        let c = read(0x60);
        if s & 32 != 0 {
            if self.idx == 0 && c & 8 == 0 {
                return None;
            }
            self.packet[self.idx] = c;
            self.idx += 1;
            if self.idx < 3 {
                return None;
            }
            self.idx = 0;
            let [f, x, y] = self.packet;
            if f & 192 != 0 {
                return None;
            }
            return Some(Event::Click(
                x as i32 - ((f as i32 & 16) << 4),
                ((f as i32 & 32) << 3) - y as i32,
                f & 1 != 0,
            ));
        }
        if c == 224 {
            self.prefix = true;
            return None;
        }
        if self.prefix {
            self.prefix = false;
            return None;
        }
        if c & 127 == 42 || c & 127 == 54 {
            self.shift = c < 128;
            return None;
        }
        if c & 127 == 29 {
            self.ctrl = c < 128;
            return None;
        }
        if self.ctrl && c == 31 {
            return Some(Event::Key('\x13'));
        }
        if c >= 128 {
            return None;
        }
        let a = match c {
            1 => '\x1b',
            14 => '\x08',
            28 => '\n',
            57 => ' ',
            55 => '*',
            74 => '-',
            78 => '+',
            59..=64 => char::from(c - 58),
            2..=13 => if self.shift {
                "!\"^+%&/()=?_"
            } else {
                "1234567890*-"
            }
            .chars()
            .nth(c as usize - 2)?,
            16..=27 => "qwertyuıopğü".chars().nth(c as usize - 16)?,
            30..=40 => "asdfghjklşi".chars().nth(c as usize - 30)?,
            44..=53 => "zxcvbnmöç.".chars().nth(c as usize - 44)?,
            43 => ',',
            _ => return None,
        };
        Some(Event::Key(if self.shift {
            if a == 'i' {
                'İ'
            } else {
                a.to_uppercase().next()?
            }
        } else {
            a
        }))
    }
}

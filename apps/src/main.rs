#![no_std]
#![no_main]
use core::{
    arch::{asm, global_asm},
    fmt::Write,
};
use rea_abi::*;
global_asm!(
    ".section .entry,\"ax\"",
    ".global _entry",
    "_entry:",
    "call dispatch",
    "ud2"
);
#[panic_handler]
fn panic(_: &core::panic::PanicInfo) -> ! {
    unsafe { asm!("ud2", options(noreturn)) }
}
struct Buffer<'a>(&'a mut Message);
impl Write for Buffer<'_> {
    fn write_str(&mut self, s: &str) -> core::fmt::Result {
        let n = self.0.len as usize;
        let a = self
            .0
            .text
            .get_mut(n..n + s.len())
            .ok_or(core::fmt::Error)?;
        a.copy_from_slice(s.as_bytes());
        self.0.len += s.len() as u32;
        Ok(())
    }
}
fn calculate(m: &mut Message) {
    let s = core::str::from_utf8(&m.text[..m.len as usize]).unwrap();
    let Some((i, c)) = s.char_indices().skip(1).find(|(_, c)| "+-*/".contains(*c)) else {
        return;
    };
    let (Ok(a), Ok(b)) = (
        s[..i].trim().parse::<i64>(),
        s[i + 1..].trim().parse::<i64>(),
    ) else {
        return;
    };
    let r = match c {
        '+' => a.checked_add(b),
        '-' => a.checked_sub(b),
        '*' => a.checked_mul(b),
        _ => a.checked_div(b),
    };
    m.len = 0;
    if let Some(n) = r {
        let _ = write!(Buffer(m), "{}", n);
    } else {
        let _ = Buffer(m).write_str("Sıfıra bölme veya taşma");
    }
}
fn event(m: &mut Message) -> u64 {
    let c = char::from_u32(m.key).unwrap();
    let s = core::str::from_utf8(&m.text[..m.len as usize]).unwrap();
    match (m.id, c) {
        (0, '\n') => match s.trim() {
            "help" => HELP,
            "ls" => LIST,
            "pwd" => PWD,
            "cd /" | "cd .." => HOME,
            "cd belgeler" | "cd BELGELER" => CD,
            "clear" => CLEAR,
            a if a.starts_with("cat ") => CAT,
            _ => UNKNOWN,
        },
        (1, '=' | '\n') => {
            calculate(m);
            EDIT
        }
        (1, 'c') => {
            m.len = 0;
            EDIT
        }
        (1, _) if !"0123456789+-*/\x08".contains(c) => 0,
        (2, '\x13') => SAVE,
        (0..=2, '\x08') => {
            m.len = s.char_indices().last().map_or(0, |v| v.0 as u32);
            EDIT
        }
        (0..=2, _) => {
            let _ = Buffer(m).write_char(c);
            EDIT
        }
        (3, '\n') => OPEN,
        (3, 'y') => CREATE,
        (3, 'r') => RENAME,
        (4, '1'..='3') => COLOR,
        (5, '1'..='6') => END,
        _ => 0,
    }
}
#[no_mangle]
extern "C" fn dispatch() -> ! {
    let m = unsafe { &mut *((USER + MAIL) as *mut Message) };
    let result = event(m);
    unsafe { asm!("int 0x80",in("rax")result,options(noreturn)) }
}

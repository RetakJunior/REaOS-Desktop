//! Single-CPU event scheduler. Each worker has a private 2 MiB user mapping.
//! Only the validated mailbox and a numeric int 0x80 result reach the desktop.
use super::{asm, global_asm, log, out, BootInfo};
use rea_abi::*;
const IMAGE: &[u8] = include_bytes!("../../out/apps.bin");
const HUGE: usize = 1 << 21;
#[repr(align(4096))]
struct Tables([[u64; 512]; 6]);
static mut TABLES: [Tables; 6] = [const { Tables([[0; 512]; 6]) }; 6];
static mut GDT: [u64; 7] = [
    0,
    0x00af9a000000ffff,
    0x00cf92000000ffff,
    0x00cff2000000ffff,
    0x00affa000000ffff,
    0,
    0,
];
static mut TSS: [u8; 104] = [0; 104];
static mut IDT: [u128; 256] = [0; 256];
static mut STACK: [u128; 4096] = [0; 4096];
#[no_mangle]
static mut SAVED_SP: usize = 0;
#[no_mangle]
static mut TICKS: u64 = 0;
#[no_mangle]
static mut BUDGET: u64 = 0;
extern "C" {
    fn enter(root: usize) -> u64;
    fn reply();
    fn error();
    fn error_code();
    fn tick();
}

global_asm!(
    r#"
.text
enter:
    push rbp
    push rbx
    push r12
    push r13
    push r14
    push r15
    mov [rip+SAVED_SP],rsp
    mov cr3,rdi
    mov qword ptr [rip+BUDGET],10
    push 27
    push 0x20200000
    push 0x202
    push 35
    push 0x20000000
    xor eax,eax
    xor ebx,ebx
    xor ecx,ecx
    xor edx,edx
    xor edi,edi
    xor esi,esi
    xor ebp,ebp
    xor r8,r8
    xor r9,r9
    xor r10,r10
    xor r11,r11
    xor r12,r12
    xor r13,r13
    xor r14,r14
    xor r15,r15
    iretq
tick:
    push rax
    mov al,32
    out 0x20,al
    pop rax
    inc qword ptr [rip+TICKS]
    test byte ptr [rsp+8],3
    jz 2f
    dec qword ptr [rip+BUDGET]
    jz error
2:  iretq
error_code:
    add rsp,8
error:
    test byte ptr [rsp+8],3
    jz fatal
    mov rax,-1
reply:
    cld
    mov rsp,[rip+SAVED_SP]
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbx
    pop rbp
    ret
fatal:
    cli
    mov dx,0x3f8
    mov al,33
    out dx,al
3:  hlt
    jmp 3b
"#
);
#[repr(C, packed)]
struct Descriptor {
    limit: u16,
    base: usize,
}
pub struct Scheduler {
    frames: [usize; 6],
    used: [bool; 6],
    owner: [Option<usize>; 6],
}
impl Scheduler {
    pub unsafe fn new(b: &BootInfo) -> Self {
        let mut frames = [0; 6];
        let mut count = 0;
        for r in &b.regions[..b.count as usize] {
            if r.kind != 1 {
                continue;
            }
            let start = (r.start.max(32 << 20) as usize).saturating_add(HUGE - 1) & !(HUGE - 1);
            let end = r.start.saturating_add(r.len).min(USER as u64) as usize;
            for addr in (start..end).step_by(HUGE) {
                if addr + HUGE <= end && count < 6 && !frames.contains(&addr) {
                    frames[count] = addr;
                    count += 1
                }
            }
        }
        assert!(
            count == 6
                && IMAGE.len() < MAIL
                && b.pixels + u64::from(b.stride) * u64::from(b.height) * 4 <= 1 << 32
        );
        for i in 0..6 {
            let t = &mut TABLES[i].0;
            t[0][0] = t[1].as_ptr() as u64 | 7;
            for j in 0..4 {
                t[1][j] = t[2 + j].as_ptr() as u64 | 7;
                for k in 0..512 {
                    t[2 + j][k] = ((j * 512 + k) * HUGE) as u64 | 0x83
                }
            }
        }
        let rsp = core::ptr::addr_of!(STACK) as usize + 65536;
        TSS[4..12].copy_from_slice(&rsp.to_le_bytes());
        TSS[102] = 104;
        let t = core::ptr::addr_of!(TSS) as u64;
        GDT[5] = 103 | ((t & 0xffffff) << 16) | (0x89 << 40) | ((t & 0xff000000) << 32);
        GDT[6] = t >> 32;
        for i in 0..256 {
            let f = match i {
                128 => reply,
                32 => tick,
                8 | 10..=14 | 17 | 21 | 29 | 30 => error_code,
                _ => error,
            } as *const () as u128;
            let flags = if i == 128 { 0xeeu128 } else { 0x8e };
            IDT[i] = (f & 0xffff) | (8 << 16) | (flags << 40) | ((f & !0xffff) << 32);
        }
        let gd = Descriptor {
            limit: 55,
            base: core::ptr::addr_of!(GDT) as usize,
        };
        let id = Descriptor {
            limit: 4095,
            base: core::ptr::addr_of!(IDT) as usize,
        };
        asm!("lgdt [{}]","push 8","lea rax,[rip+2f]","push rax","retfq","2:",
            "mov ax,16","mov ss,ax","mov ds,ax","mov es,ax","mov ax,40","ltr ax","lidt [{}]",
            "mov cr3,{}",in(reg)&gd,in(reg)&id,in(reg)TABLES[0].0.as_ptr(),out("rax") _);
        for (p, v) in [
            (32, 17),
            (160, 17),
            (33, 32),
            (161, 40),
            (33, 4),
            (161, 2),
            (33, 1),
            (161, 1),
            (33, 254),
            (161, 255),
            (67, 54),
            (64, 155),
            (64, 46),
        ] {
            out(p, v)
        }
        log("IDT PIT MMU OK");
        Self {
            frames,
            used: [false; 6],
            owner: [None; 6],
        }
    }
    pub fn release(&mut self, i: usize) {
        if let Some(n) = self.owner[i].take() {
            self.used[n] = false;
            unsafe { TABLES[i].0[2][256] = USER as u64 | 0x83 }
        }
    }
    pub fn dispatch(&mut self, i: usize, key: char, text: &mut crate::apps::Text) -> Option<u64> {
        unsafe {
            let n = if let Some(n) = self.owner[i] {
                n
            } else {
                let n = self.used.iter().position(|v| !*v)?;
                self.used[n] = true;
                self.owner[i] = Some(n);
                let p = self.frames[n] as *mut u8;
                core::ptr::write_bytes(p, 0, HUGE);
                core::ptr::copy_nonoverlapping(IMAGE.as_ptr(), p, IMAGE.len());
                TABLES[i].0[2][256] = self.frames[n] as u64 | 0x87;
                n
            };
            let p = (self.frames[n] + MAIL) as *mut Message;
            p.write(Message {
                id: i as u32,
                key: key as u32,
                len: text.len as u32,
                text: text.buf,
            });
            let op = enter(TABLES[i].0.as_ptr() as usize);
            let msg = p.read();
            if op > END
                || msg.len > 512
                || core::str::from_utf8(&msg.text[..msg.len as usize]).is_err()
            {
                return None;
            }
            if op == EDIT && i < 3 {
                text.buf = msg.text;
                text.len = msg.len as usize;
            }
            Some(op)
        }
    }
}

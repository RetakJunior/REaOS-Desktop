#![no_std]
// One event per dispatch. Only plain integers cross the privilege boundary.
pub const USER: usize = 0x20000000;
pub const MAIL: usize = 0x100000;
pub const EDIT: u64 = 1;
pub const HELP: u64 = 2;
pub const LIST: u64 = 3;
pub const PWD: u64 = 4;
pub const HOME: u64 = 5;
pub const CD: u64 = 6;
pub const CLEAR: u64 = 7;
pub const CAT: u64 = 8;
pub const UNKNOWN: u64 = 9;
pub const SAVE: u64 = 10;
pub const OPEN: u64 = 11;
pub const CREATE: u64 = 12;
pub const RENAME: u64 = 13;
pub const COLOR: u64 = 14;
pub const END: u64 = 15;
#[repr(C)]
pub struct Message {
    pub id: u32,
    pub key: u32,
    pub len: u32,
    pub text: [u8; 512],
}

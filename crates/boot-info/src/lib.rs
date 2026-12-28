#![no_std]

pub const MAGIC: u64 = 0x31534f614552;
pub const BASE: usize = 0x1000000;
pub const SIZE: usize = 0x1000000;

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Region {
    pub start: u64,
    pub len: u64,
    pub kind: u32,
    pub flags: u32,
}

#[repr(C)]
pub struct BootInfo {
    pub magic: u64,
    pub pixels: u64,
    pub width: u32,
    pub height: u32,
    pub stride: u32,
    pub rgb: u32,
    pub efi: u32,
    pub count: u32,
    pub regions: [Region; 128],
}

/*
 * SPDX-FileCopyrightText: 2026 RasifoX
 * SPDX-License-Identifier: EUPL-1.2
 */
#include <kernel/block.h>
#include <kernel/hal.h>
#include <kernel/pci.h>
#include <kernel/lib/string.h>
#include <kernel/kprintf.h>
#include <asm/mmu.h>

/*
 * virtio-blk legacy (spec 0.9.5) over PCI.
 * PCI vendor=0x1AF4 device=0x1001.
 * Uses BAR0 I/O port space, split-ring virtqueue, polling mode.
 */

/* ── virtio legacy I/O register offsets ─────────────────────── */
#define VIRTIO_DEV_FEATURES   0x00
#define VIRTIO_DRV_FEATURES   0x04
#define VIRTIO_QUEUE_ADDR     0x08   /* queue physical page number */
#define VIRTIO_QUEUE_SIZE     0x0C   /* 16-bit R */
#define VIRTIO_QUEUE_SEL      0x0E   /* 16-bit W */
#define VIRTIO_QUEUE_NOTIFY   0x10   /* 16-bit W */
#define VIRTIO_STATUS         0x12   /* 8-bit RW */
#define VIRTIO_ISR            0x13   /* 8-bit R */
#define VIRTIO_CFG_CAPACITY   0x14   /* 64-bit, device-specific */

#define VIRTIO_STATUS_ACK     0x01
#define VIRTIO_STATUS_DRIVER  0x02
#define VIRTIO_STATUS_OK      0x04
#define VIRTIO_STATUS_FAILED  0x80

/* ── virtio split ring ───────────────────────────────────────── */
#define VRING_Q     256   /* queue depth — must be power of two */

#define VRING_DESC_F_NEXT     1
#define VRING_DESC_F_WRITE    2   /* device writes this descriptor */
#define VRING_AVAIL_F_NO_INTERRUPT 1

typedef struct {
	uint64_t addr;
	uint32_t len;
	uint16_t flags;
	uint16_t next;
} __attribute__((packed)) vring_desc_t;

typedef struct {
	uint16_t flags;
	uint16_t idx;
	uint16_t ring[VRING_Q];
} __attribute__((packed)) vring_avail_t;

typedef struct {
	uint32_t id;
	uint32_t len;
} __attribute__((packed)) vring_used_elem_t;

typedef struct {
	uint16_t flags;
	uint16_t idx;
	vring_used_elem_t ring[VRING_Q];
} __attribute__((packed)) vring_used_t;

/* ── blk request header ──────────────────────────────────────── */
#define VIRTIO_BLK_T_IN   0   /* read */
#define VIRTIO_BLK_T_OUT  1   /* write */
#define VIRTIO_BLK_T_FLUSH 4
#define VIRTIO_BLK_T_GET_ID 8
#define VIRTIO_BLK_F_RO    (1U << 5)
#define VIRTIO_BLK_F_FLUSH (1U << 9)
#define VIRTIO_BLK_ID_BYTES 20

typedef struct {
	uint32_t type;
	uint32_t ioprio;
	uint64_t sector;
} __attribute__((packed)) virtio_blk_req_t;

/* ── driver state ────────────────────────────────────────────── */

typedef struct {
	uint16_t iobase;

	/* vring pages: desc on page 0, avail on page 1, used on page 2 */
	vring_desc_t  *desc;
	vring_avail_t *avail;
	vring_used_t  *used;

	/* request scratch page */
	uint8_t *req_page;

	uint16_t last_used_idx;
	uint16_t queue_size;
	int failed;
} vblk_priv_t;

static uint8_t vblk_vring[3 * 4096] __attribute__((aligned(4096)));
static uint8_t vblk_req[4096]        __attribute__((aligned(4096)));

static vblk_priv_t g_priv;
static block_device_t g_dev;

/* ── port I/O helpers ────────────────────────────────────────── */
#if defined(__x86_64__)
#include <asm/io.h>
static void     vio_outb(uint16_t base, uint8_t  reg, uint8_t  v) { outb((uint16_t)(base+reg), v); }
static void     vio_outw(uint16_t base, uint8_t  reg, uint16_t v) { outw((uint16_t)(base+reg), v); }
static void     vio_outl(uint16_t base, uint8_t  reg, uint32_t v) { outl((uint16_t)(base+reg), v); }
static uint16_t vio_inw(uint16_t base,  uint8_t  reg) { return inw((uint16_t)(base+reg)); }
#else
static void     vio_outb(uint16_t b, uint8_t r, uint8_t  v)  { (void)b;(void)r;(void)v; }
static void     vio_outw(uint16_t b, uint8_t r, uint16_t v)  { (void)b;(void)r;(void)v; }
static void     vio_outl(uint16_t b, uint8_t r, uint32_t v)  { (void)b;(void)r;(void)v; }
static uint8_t  vio_inb(uint16_t b,  uint8_t r)  { (void)b;(void)r; return 0; }
static uint16_t vio_inw(uint16_t b,  uint8_t r)  { (void)b;(void)r; return 0; }
#endif

/* ── read and write ────────────────────────────────────────────
 * One request carries up to VBLK_MAX_SECT sectors through a contiguous bounce
 * buffer: header, data, status, as Linux's virtio_blk queues a whole bio. It
 * sent one 512-byte sector per request and waited for each, so a page was
 * eight round trips to the host and dpkg's fsyncs held a CPU for seconds
 * (softlockup reports during apt install). One request in flight; the wait
 * for it sleeps after a short spin. */
#define VBLK_MAX_SECT 128   /* 64 KB a request: within QEMU's seg_max / size_max */
static uint8_t vblk_data[VBLK_MAX_SECT * 512] __attribute__((aligned(4096)));

static int vblk_used_moved(void *arg)
{
	vblk_priv_t *p = arg;
	return *(volatile uint16_t *)&p->used->idx != p->last_used_idx;
}

/* All requests share one bounce buffer and ring, serialized by block.c.
 * FLUSH has no data descriptor. GET_ID returns at most 20 bytes, not a sector. */
static int vblk_request(vblk_priv_t *p, uint32_t type, uint64_t lba, uint32_t bytes)
{
	if (p->failed) return -1;
	virtio_blk_req_t *hdr = (virtio_blk_req_t *)p->req_page;
	volatile uint8_t *stat = p->req_page + 16;
	hdr->type = type;
	hdr->ioprio = 0;
	hdr->sector = lba;
	*stat = 0xff;

	uint64_t addr = VIRT_TO_PHYS((uint64_t)p->req_page);
	p->desc[0] = (vring_desc_t){addr, 16, VRING_DESC_F_NEXT, bytes ? 1 : 2};
	if (bytes) {
		p->desc[1] = (vring_desc_t){VIRT_TO_PHYS((uint64_t)vblk_data), bytes,
			VRING_DESC_F_NEXT | (type == VIRTIO_BLK_T_OUT ? 0 : VRING_DESC_F_WRITE), 2};
	}
	p->desc[2] = (vring_desc_t){addr + 16, 1, VRING_DESC_F_WRITE, 0};
	uint16_t idx = p->avail->idx;
	p->avail->ring[idx % p->queue_size] = 0;
	__atomic_thread_fence(__ATOMIC_RELEASE);
	p->avail->idx = (uint16_t)(idx + 1);
	__atomic_thread_fence(__ATOMIC_SEQ_CST);
	vio_outw(p->iobase, VIRTIO_QUEUE_NOTIFY, 0);

	if (block_wait(vblk_used_moved, p, 30000000000ULL) != 0) {
		/* Never reuse buffers while an earlier command may still be in flight. */
		p->failed = 1;
		kprintf(KERN_ERR "virtio_blk: timeout op=%u lba=%llu\n", type, lba);
		return -1;
	}
	__atomic_thread_fence(__ATOMIC_ACQUIRE);
	p->last_used_idx = p->used->idx;
	if (*stat && type != VIRTIO_BLK_T_GET_ID)
		kprintf(KERN_ERR "virtio_blk: error op=%u lba=%llu status=%u\n", type, lba, *stat);
	return *stat ? -1 : 0;
}

static int vblk_flush(block_device_t *dev)
{
	return vblk_request(dev->priv, VIRTIO_BLK_T_FLUSH, 0, 0);
}

static int vblk_xfer(vblk_priv_t *p, int write, uint64_t lba, uint8_t *buf, uint64_t count)
{
	while (count) {
		uint32_t n = count < VBLK_MAX_SECT ? (uint32_t)count : VBLK_MAX_SECT;
		if (write) memcpy(vblk_data, buf, n * 512);
		if (vblk_request(p, write ? VIRTIO_BLK_T_OUT : VIRTIO_BLK_T_IN, lba, n * 512))
			return -1;
		if (!write) memcpy(buf, vblk_data, n * 512);
		lba += n; buf += n * 512; count -= n;
	}
	return 0;
}

static int vblk_read(block_device_t *dev, uint64_t lba, void *buf, uint64_t count)
{
	return vblk_xfer(dev->priv, 0, lba, buf, count);
}

static int vblk_write(block_device_t *dev, uint64_t lba, const void *buf, uint64_t count)
{
	return vblk_xfer(dev->priv, 1, lba, (uint8_t *)buf, count);
}

/* ── init ────────────────────────────────────────────────────── */

void virtio_blk_init(void)
{
#if !defined(__x86_64__)
	kprintf(KERN_DEBUG "virtio_blk: not available on this arch\n");
	return;
#else
	uint8_t bus, devn, fn;
	if (pci_find(0x1AF4, 0x1001, &bus, &devn, &fn) != 0) {
		kprintf(KERN_DEBUG "virtio_blk: not found\n");
		return;
	}

	pci_set_driver(bus, devn, fn, "virtio-pci");
	/* enable I/O + Bus Master */
	uint16_t cmd = pci_read16(bus, devn, fn, PCI_COMMAND);
	pci_write16(bus, devn, fn, PCI_COMMAND, cmd | PCI_CMD_IO | PCI_CMD_MASTER);

	/* BAR0: I/O space — bit 0 = 1, bits 31:2 = base */
	uint32_t bar0 = pci_read32(bus, devn, fn, PCI_BAR0);
	uint16_t iobase = (uint16_t)(bar0 & 0xFFFC);

	/* legacy virtio init sequence */
	vio_outb(iobase, VIRTIO_STATUS, 0);                                      /* reset */
	vio_outb(iobase, VIRTIO_STATUS, VIRTIO_STATUS_ACK);
	vio_outb(iobase, VIRTIO_STATUS, VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER);

	/* Only advertise the operations implemented below. */
	uint32_t features = vio_inw(iobase, VIRTIO_DEV_FEATURES) & (VIRTIO_BLK_F_FLUSH | VIRTIO_BLK_F_RO);
	vio_outl(iobase, VIRTIO_DRV_FEATURES, features);

	/* read capacity (2 × 32-bit little-endian, device-specific region at +0x14) */
	uint32_t cap_lo = inl((uint16_t)(iobase + VIRTIO_CFG_CAPACITY));
	uint32_t cap_hi = inl((uint16_t)(iobase + VIRTIO_CFG_CAPACITY + 4));
	uint64_t capacity = ((uint64_t)cap_hi << 32) | cap_lo;

	/* set up virtqueue 0 */
	vio_outw(iobase, VIRTIO_QUEUE_SEL, 0);
	uint16_t qsz = vio_inw(iobase, VIRTIO_QUEUE_SIZE);
	if (qsz < 3 || qsz > VRING_Q || (qsz & (qsz - 1))) {
		vio_outb(iobase, VIRTIO_STATUS, VIRTIO_STATUS_FAILED);
		return;
	}

	memset(vblk_vring, 0, sizeof(vblk_vring));
	memset(vblk_req,  0, sizeof(vblk_req));

	vring_desc_t  *desc  = (vring_desc_t  *)vblk_vring;
	vring_avail_t *avail = (vring_avail_t *)(vblk_vring + sizeof(vring_desc_t) * qsz);
	vring_used_t  *used  = (vring_used_t  *)(vblk_vring + (qsz == 256 ? 8192 : 4096));

	/* Polled driver: an unacknowledged interrupt would hold a shared PCI line
	 * asserted and storm whichever device enabled it. */
	avail->flags = VRING_AVAIL_F_NO_INTERRUPT;
	uint8_t       *req_page = vblk_req;

	uint64_t vring_phys = VIRT_TO_PHYS((uint64_t)vblk_vring);
	uint64_t pfn = vring_phys / 4096;
	vio_outl(iobase, VIRTIO_QUEUE_ADDR, (uint32_t)pfn);

	vio_outb(iobase, VIRTIO_STATUS,
	         VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER | VIRTIO_STATUS_OK);

	/* fill driver state */
	g_priv.iobase        = iobase;
	g_priv.desc          = desc;
	g_priv.avail         = avail;
	g_priv.used          = used;
	g_priv.req_page      = req_page;
	g_priv.last_used_idx = 0;
	g_priv.queue_size = qsz;
	g_priv.failed = 0;

	memset(&g_dev, 0, sizeof(g_dev));
	memcpy(g_dev.name, "vda", 4);   /* Linux's virtio_blk name: udev's disk rules match vd* */
	g_dev.size_blocks = capacity;
	g_dev.read        = vblk_read;
	g_dev.write       = (features & VIRTIO_BLK_F_RO) ? NULL : vblk_write;
	g_dev.flush       = (features & VIRTIO_BLK_F_FLUSH) ? vblk_flush : NULL;
	g_dev.priv        = &g_priv;

	/* Supply the serial to the existing identity-based write policy.
	 * A read-only backend must never acquire a writable identity. */
	if (!(features & VIRTIO_BLK_F_RO) &&
	    vblk_request(&g_priv, VIRTIO_BLK_T_GET_ID, 0, VIRTIO_BLK_ID_BYTES) == 0)
		block_copy_serial(g_dev.serial, sizeof g_dev.serial, (char *)vblk_data, VIRTIO_BLK_ID_BYTES);
	if (block_device_register(&g_dev) == 0)
		kprintf(KERN_INFO "virtio_blk: %llu MB at io 0x%x\n",
		        capacity >> 11, iobase);
#endif
}

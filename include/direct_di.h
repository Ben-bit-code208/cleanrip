/**
 * direct_di.h - Direct Drive Interface (DI) hardware MMIO driver
 *
 * Bypasses IOS /dev/di completely. Requires AHBPROT (HW_AHBPROT in meta.xml).
 * Targets Broadway DI registers at 0x0D806000 (mirrored 0xCD006000).
 */
#ifndef DIRECT_DI_H
#define DIRECT_DI_H

#include <gccore.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* DI register block. Wii: 0x0D006000 (uncached mirror 0xCD006000).
 * GC:  0x0C006000 (uncached mirror 0xCC006000). */
#ifdef HW_RVL
#define DI_BASE          0xCD806000u
#else
#define DI_BASE          0xCC006000u
#endif
#define DI_SR            ((vu32*)(DI_BASE + 0x00)) /* Status */
#define DI_CVR           ((vu32*)(DI_BASE + 0x04)) /* Cover/status */
#define DI_CMDBUF0       ((vu32*)(DI_BASE + 0x08))
#define DI_CMDBUF1       ((vu32*)(DI_BASE + 0x0C))
#define DI_CMDBUF2       ((vu32*)(DI_BASE + 0x10))
#define DI_MAR           ((vu32*)(DI_BASE + 0x14)) /* DMA mem addr (phys) */
#define DI_LENGTH        ((vu32*)(DI_BASE + 0x18)) /* DMA length */
#define DI_CR            ((vu32*)(DI_BASE + 0x1C)) /* Control */
#define DI_IMMBUF        ((vu32*)(DI_BASE + 0x20)) /* Immediate data */
#define DI_CFG           ((vu32*)(DI_BASE + 0x24)) /* Config */

/* Status bits */
#define DI_SR_BRKINT     (1u<<6)
#define DI_SR_BRKINTMASK (1u<<5)
#define DI_SR_TCINT      (1u<<4)
#define DI_SR_TCINTMASK  (1u<<3)
#define DI_SR_DEINT      (1u<<2)
#define DI_SR_DEINTMASK  (1u<<1)
#define DI_SR_BRK        (1u<<0)

/* Control bits */
#define DI_CR_TSTART     (1u<<0)
#define DI_CR_DMA        (1u<<1) /* 1=DMA,0=imm */
#define DI_CR_RW         (1u<<2) /* 1=read,0=write */

/* Common DVD commands */
#define DI_CMD_INQUIRY        0x12000000u
#define DI_CMD_READID         0xA8000000u
#define DI_CMD_READSECTOR     0xD0000000u /* GC/Wii DVD read (0xD0) */
#define DI_CMD_READ_A8        0xA8000000u /* read w/ offset form */
#define DI_CMD_SEEK           0xAB000000u
#define DI_CMD_REQERROR       0xE0000000u
#define DI_CMD_STOPMOTOR      0xE3000000u
#define DI_CMD_AUDIOCONFIG    0xE4000000u
#define DI_CMD_READBCA        0xDA000000u

/* Wii U disc constants */
#define WUD_SECTOR_SIZE       2048u
#define WUD_TOTAL_SECTORS     0xBA7400u /* 23,575,552 sectors = 25GB */
#define WUD_TOTAL_BYTES       ((u64)WUD_TOTAL_SECTORS * (u64)WUD_SECTOR_SIZE)

/* Drive types */
typedef enum {
    DRIVE_TYPE_UNKNOWN = 0,
    DRIVE_TYPE_GC_DVD,
    DRIVE_TYPE_WII_DVD,
    DRIVE_TYPE_WIIU_WUD,
} di_disc_type_t;

typedef enum {
    DRIVE_CHIP_UNKNOWN = 0,
    DRIVE_CHIP_DMS,
    DRIVE_CHIP_D2A,
    DRIVE_CHIP_D2B,
    DRIVE_CHIP_D2C,
    DRIVE_CHIP_D2E,
    DRIVE_CHIP_D3,
    DRIVE_CHIP_D4,
} di_drive_chip_t;

typedef struct {
    u32 inquiry[8];          /* raw inquiry words (32 bytes) */
    u32 drive_date;          /* from inquiry, if available */
    u32 drive_revision;      /* real revision */
    di_drive_chip_t chip;
    int raw_debug_supported; /* best-effort: DMS/D2x */
    char chip_name[16];
} di_drive_info_t;

typedef struct {
    int ahbprot_ok;
    int initialized;
    int last_error;
    u32 last_di_sr;
    u32 last_di_cr;
    di_drive_info_t drive;
} di_state_t;

int  direct_di_init(void);
void direct_di_shutdown(void);
int  direct_di_check_ahbprot(void);
const di_state_t* direct_di_get_state(void);

int  direct_di_reset(void);
int  direct_di_inquiry(di_drive_info_t *out);
int  direct_di_read_id(void *id_out_32_aligned);
int  direct_di_request_error(u32 *err_out);
const char* direct_di_chip_name(di_drive_chip_t chip);
int  direct_di_probe_drive(di_drive_info_t *out);

/* Read sectors via MMIO DMA. dst must be 32-byte aligned, len multiple of 32. */
int  direct_di_read(void *dst, u32 len, u64 offset);
int  direct_di_read_sector(void *dst_2048, u32 lba);
int  direct_di_read_bca(void *dst_64_aligned);

/* Wii U specific helpers */
int  direct_di_is_wiiu_disc(void);
int  direct_di_read_wud_sector(void *dst_2048, u32 lba);
int  direct_di_read_unencrypted(void *dst, u32 len_bytes, u32 word_offset); /* debug-style */
int  direct_di_enable_debug_access(void); /* best-effort */

#ifdef __cplusplus
}
#endif
#endif

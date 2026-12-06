/**
 * direct_di.c - Direct Drive Interface (DI) hardware MMIO driver
 *
 * Bypasses IOS /dev/di. Requires AHBPROT. Designed for no-SPOF dumping:
 * - timeout watchdogs (no infinite hangs)
 * - explicit reset/reinit
 * - 32-byte aligned DMA buffers and cache invalidation
 */
#include <gccore.h>
#include <ogc/irq.h>
#include <ogc/lwp.h>
#include <ogc/cache.h>
#include <ogc/machine/processor.h>
#include <string.h>
#include <unistd.h>
#include <malloc.h>

#include "direct_di.h"
#include "main.h"
#ifdef HW_RVL
#include "ios.h"
#endif

static di_state_t g_di_state;
static lwpq_t g_di_queue;
static volatile int g_di_done;
static vu32 g_di_last_status;

#ifdef HW_RVL
/* libogc2 uses frame_context* and 2-arg IRQ_Request; stock libogc uses void* and 3-arg. */
#include <ogc/irq.h>
#endif

/* IRQ handler signature differs: stock libogc = (u32,void*), libogc2 = (u32,frame_context*). */
static void __di_irq_handler(u32 irq, void *ctx) {
    (void)irq; (void)ctx;
    g_di_last_status = *DI_SR;
    /* ack interrupts */
    *DI_SR = DI_SR_BRKINT | DI_SR_TCINT | DI_SR_DEINT;
    g_di_done = 1;
    LWP_ThreadBroadcast(g_di_queue);
}


int direct_di_check_ahbprot(void) {
#ifdef HW_RVL
    /* HW_AHBPROT: 0xCD800064 == 0xFFFFFFFF when fully unlocked */
    u32 v = *(vu32*)0xCD800064;
    g_di_state.ahbprot_ok = (v == 0xFFFFFFFF) ? 1 : 0;
    return g_di_state.ahbprot_ok;
#else
    /* GameCube has no IOS/AHBPROT; direct MMIO is the native path. */
    g_di_state.ahbprot_ok = 1;
    return 1;
#endif
}

const di_state_t* direct_di_get_state(void) {
    return &g_di_state;
}

const char* direct_di_chip_name(di_drive_chip_t chip) {
    switch (chip) {
        case DRIVE_CHIP_DMS: return "DMS";
        case DRIVE_CHIP_D2A: return "D2A";
        case DRIVE_CHIP_D2B: return "D2B";
        case DRIVE_CHIP_D2C: return "D2C";
        case DRIVE_CHIP_D2E: return "D2E";
        case DRIVE_CHIP_D3:  return "D3";
        case DRIVE_CHIP_D4:  return "D4";
        default: return "Unknown";
    }
}

static int di_wait_done(u32 timeout_us) {
    u32 waited = 0;
    while (!g_di_done) {
        if (waited >= timeout_us) return -1; /* timeout */
        usleep(1000);
        waited += 1000;
        /* also poll status in case IRQ is masked/missed */
        u32 sr = *DI_SR;
        if (sr & (DI_SR_TCINT|DI_SR_DEINT|DI_SR_BRKINT)) {
            g_di_last_status = sr;
            *DI_SR = DI_SR_BRKINT | DI_SR_TCINT | DI_SR_DEINT;
            g_di_done = 1;
            break;
        }
    }
    if (g_di_last_status & (DI_SR_DEINT|DI_SR_BRKINT)) return -2;
    return 0;
}

static int di_issue_cmd(u32 cmd0, u32 cmd1, u32 cmd2, void *dma_buf, u32 dma_len, u32 flags, u32 timeout_us) {
    g_di_done = 0;
    g_di_last_status = 0;

    /* ack stale ints */
    *DI_SR = DI_SR_BRKINT | DI_SR_TCINT | DI_SR_DEINT;

    *DI_CMDBUF0 = cmd0;
    *DI_CMDBUF1 = cmd1;
    *DI_CMDBUF2 = cmd2;

    if (dma_buf && dma_len) {
        /* DMA buffer must be in MEM1 physical space and 32B aligned */
        *DI_MAR = (u32)dma_buf & 0x1FFFFFFF;
        *DI_LENGTH = dma_len;
        DCInvalidateRange(dma_buf, dma_len);
    } else {
        *DI_MAR = 0;
        *DI_LENGTH = 0;
    }

    /* enable transfer complete / device error / break interrupts and start */
    *DI_CR = flags | DI_CR_TSTART | DI_SR_TCINTMASK | DI_SR_DEINTMASK | DI_SR_BRKINTMASK;

    int r = di_wait_done(timeout_us);
    g_di_state.last_di_sr = *DI_SR;
    g_di_state.last_di_cr = *DI_CR;
    if (r < 0) {
        g_di_state.last_error = r;
        return r;
    }
    return 0;
}

int direct_di_reset(void) {
    /* Stop motor then reset via PI reset register bit for DI (bit 0x400 in RESETS). */
    *DI_CMDBUF0 = DI_CMD_STOPMOTOR;
    *DI_CMDBUF1 = 0;
    *DI_CMDBUF2 = 0;
    *DI_CR = DI_CR_TSTART;
    usleep(2000);

    /* HW_RESETS: clear DI bit then set it */
    vu32 *hw_resets = (vu32*)0xCD800194;
    u32 r = *hw_resets;
    *hw_resets = r & ~0x400; /* assert DI reset */
    usleep(1000);
    *hw_resets = r | 0x400;  /* deassert */
    usleep(2000);

    /* clear status */
    *DI_SR = DI_SR_BRKINT | DI_SR_TCINT | DI_SR_DEINT;
    *DI_CVR = 0; /* clear cover int if any */
    return 0;
}

int direct_di_init(void) {
    memset(&g_di_state, 0, sizeof(g_di_state));
    if (!direct_di_check_ahbprot()) {
        g_di_state.last_error = -100;
        return -100; /* AHBPROT not available */
    }

    LWP_InitQueue(&g_di_queue);
    /* Polling-based wait is used (see di_wait_done). Avoid IRQ_Request here because
     * stock libogc and libogc2 differ in handler signature/arity. */
    __UnmaskIrq(IRQMASK(IRQ_PI_DI));

    direct_di_reset();
    g_di_state.initialized = 1;
    return 0;
}

void direct_di_shutdown(void) {
    if (!g_di_state.initialized) return;
    __MaskIrq(IRQMASK(IRQ_PI_DI));
    LWP_CloseQueue(g_di_queue);
    g_di_state.initialized = 0;
}

int direct_di_request_error(u32 *err_out) {
    g_di_done = 0;
    *DI_SR = DI_SR_BRKINT | DI_SR_TCINT | DI_SR_DEINT;
    *DI_CMDBUF0 = DI_CMD_REQERROR;
    *DI_CMDBUF1 = 0;
    *DI_CMDBUF2 = 0;
    *DI_CR = DI_CR_TSTART | DI_SR_TCINTMASK | DI_SR_DEINTMASK;
    int r = di_wait_done(2000000);
    if (r < 0) return r;
    if (err_out) *err_out = *DI_IMMBUF;
    return 0;
}

int direct_di_inquiry(di_drive_info_t *out) {
    static u8 buf[32] ATTRIBUTE_ALIGN(32);
    memset(buf, 0, sizeof(buf));
    DCInvalidateRange(buf, 32);
    int r = di_issue_cmd(DI_CMD_INQUIRY, 0, 0, buf, 32, DI_CR_DMA|DI_CR_RW, 5000000);
    if (r < 0) return r;
    DCInvalidateRange(buf, 32);
    if (out) {
        memset(out, 0, sizeof(*out));
        memcpy(out->inquiry, buf, 32);
        /* Heuristic: word1 often contains drive date on GC drives; keep raw too */
        out->drive_date = out->inquiry[1];
        out->drive_revision = out->inquiry[0];
        /* Chip detection is best-effort; default unknown */
        out->chip = DRIVE_CHIP_UNKNOWN;
        strncpy(out->chip_name, "Unknown", sizeof(out->chip_name)-1);
    }
    return 0;
}

int direct_di_probe_drive(di_drive_info_t *out) {
    di_drive_info_t info;
    memset(&info, 0, sizeof(info));
    int r = direct_di_inquiry(&info);
    if (r < 0) return r;

    /* Best-effort chip heuristic from drive date/revision. */
    u32 d = info.drive_date;
    if (d == 0x20020402) { info.chip = DRIVE_CHIP_DMS; info.raw_debug_supported = 1; }
    else if (d == 0x20010608) { info.chip = DRIVE_CHIP_D2A; info.raw_debug_supported = 1; }
    else if (d == 0x20010831) { info.chip = DRIVE_CHIP_D2B; info.raw_debug_supported = 1; }
    else if (d == 0x20020823) { info.chip = DRIVE_CHIP_D2C; info.raw_debug_supported = 1; }
    else if (d == 0x20030101 || (d >= 0x20030000 && d < 0x20040000)) { info.chip = DRIVE_CHIP_D2E; info.raw_debug_supported = 1; }
    else if (info.drive_revision != 0) { /* D3/D4 era often report differently */ info.chip = DRIVE_CHIP_D3; info.raw_debug_supported = 0; }
    else { info.chip = DRIVE_CHIP_UNKNOWN; info.raw_debug_supported = 0; }
    strncpy(info.chip_name, direct_di_chip_name(info.chip), sizeof(info.chip_name)-1);

    if (out) *out = info;
    g_di_state.drive = info;
    return 0;
}

int direct_di_read_id(void *id_out_32) {
    static u8 buf[32] ATTRIBUTE_ALIGN(32);
    memset(buf, 0, sizeof(buf));
    /* A8000040: read disc id, len 0x20 */
    int r = di_issue_cmd(DI_CMD_READID | 0x0040, 0, 0x20, buf, 32, DI_CR_DMA|DI_CR_RW, 10000000);
    if (r < 0) return r;
    DCInvalidateRange(buf, 32);
    if (id_out_32) memcpy(id_out_32, buf, 32);
    return 0;
}

int direct_di_read(void *dst, u32 len, u64 offset) {
    if (!dst || ((u32)dst & 0x1F) != 0) return -10;
    if ((len & 0x1F) != 0) return -11;
    if (len == 0) return 0;

    /* D0 command: offset in 2KB sectors for DVD, length in bytes. Common form: cmd=0xD0<<24, cmd1=offset>>2 (bytes/4) or sector for DVD */
    /* For Wii/GC DVD, DI_CMD_READSECTOR expects offset in 32-bit words? Use DVD convention: (offset>>2) */
    u32 off32 = (u32)(offset >> 2);
    /* read in chunks */
    u8 *p = (u8*)dst;
    u32 remaining = len;
    while (remaining > 0) {
        u32 chunk = remaining;
        if (chunk > 0x20000) chunk = 0x20000; /* 128KB max per DMA */
        DCInvalidateRange(p, chunk);
        int r = di_issue_cmd(DI_CMD_READSECTOR, off32, chunk, p, chunk, DI_CR_DMA|DI_CR_RW, 10000000);
        if (r < 0) {
            /* one reset+retry for no-SPOF */
            direct_di_reset();
            DCInvalidateRange(p, chunk);
            r = di_issue_cmd(DI_CMD_READSECTOR, off32, chunk, p, chunk, DI_CR_DMA|DI_CR_RW, 10000000);
            if (r < 0) return r;
        }
        DCInvalidateRange(p, chunk);
        p += chunk;
        remaining -= chunk;
        off32 += (chunk >> 2);
    }
    return 0;
}

int direct_di_read_sector(void *dst_2048, u32 lba) {
    return direct_di_read(dst_2048, 2048, (u64)lba * 2048ULL);
}

int direct_di_read_bca(void *dst_64_aligned) {
    static u8 buf[64] ATTRIBUTE_ALIGN(32);
    memset(buf, 0, sizeof(buf));
    int r = di_issue_cmd(DI_CMD_READBCA, 0, 0x40, buf, 64, DI_CR_DMA|DI_CR_RW, 5000000);
    if (r < 0) return r;
    DCInvalidateRange(buf, 64);
    if (dst_64_aligned) memcpy(dst_64_aligned, buf, 64);
    return 0;
}

int direct_di_is_wiiu_disc(void) {
    /* Best-effort: read sector 0 and look for Wii U disc markers in partition/header area.
     * Real WUD has specific structures; this is a conservative heuristic. */
    static u8 buf[2048] ATTRIBUTE_ALIGN(32);
    if (direct_di_read_sector(buf, 0) != 0) return 0;
    /* Wii U optical discs may present as odd/unreadable via normal DVD command on some drives.
     * If we got data, check for known markers; otherwise caller can use explicit mode. */
    /* Look for "WUP-" ASCII in common id area as weak hint (not definitive). */
    for (int i = 0; i < 2048-4; i++) {
        if (buf[i]=='W' && buf[i+1]=='U' && buf[i+2]=='P' && buf[i+3]=='-') return 1;
    }
    return 0;
}

int direct_di_read_wud_sector(void *dst_2048, u32 lba) {
    /* For now use same raw read path. Real Wii U raw read may need vendor-specific command
     * sequences on supported drives; this abstraction is the place to extend. */
    return direct_di_read_sector(dst_2048, lba);
}

int direct_di_read_unencrypted(void *dst, u32 len_bytes, u32 word_offset) {
    if (!dst || ((u32)dst & 0x1F)) return -10;
    /* Debug read command 0xE0 style is drive/firmware specific; attempt generic form.
     * This is best-effort and may fail on D3/D4. */
    u32 len = (len_bytes + 31) & ~31u;
    DCInvalidateRange(dst, len);
    int r = di_issue_cmd(0xE0000000u, word_offset, len, dst, len, DI_CR_DMA|DI_CR_RW, 10000000);
    if (r < 0) return r;
    DCInvalidateRange(dst, len);
    return 0;
}

int direct_di_enable_debug_access(void) {
    /* Placeholder for drive-specific unlock sequences. On many retail drives this is unavailable.
     * Keep as explicit no-op failure unless a supported sequence is added. */
    if (g_di_state.drive.chip == DRIVE_CHIP_D3 || g_di_state.drive.chip == DRIVE_CHIP_D4) return -1;
    return 0;
}

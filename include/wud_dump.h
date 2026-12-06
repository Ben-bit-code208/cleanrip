/**
 * wud_dump.h - Wii U disc dump (WUD/WUX), key/info extraction, resume, no-SPOF
 */
#ifndef WUD_DUMP_H
#define WUD_DUMP_H

#include <gccore.h>
#include <stdint.h>
#include <stdio.h>

#define WUD_SECTOR_SIZE      0x8000u /* 32KB read blocks for performance */
#define WUD_RAW_SECTOR       2048u
#define WUD_TOTAL_BYTES      ((u64)0xBA7400ULL * 2048ULL) /* 23,575,552 * 2048 = 25GB */
#define WUD_MAX_RETRIES      5
#define WUD_RETRY_BACKOFF_US 200000u

typedef enum {
    WUD_FMT_WUD = 0,
    WUD_FMT_WUX = 1,
} wud_format_t;

typedef struct {
    u64 total_bytes;
    u64 bytes_dumped;
    u64 bad_sectors;
    u64 retried_sectors;
    u32 last_good_lba;
    u32 format; /* wud_format_t */
    u32 crc32;
    u8  sha1[20];
    u8  md5[16];
    char game_id[16];
    char disc_path[1024];
} wud_resume_t;

typedef struct {
    int active;
    wud_format_t format;
    char out_path[1024];
    char resume_path[1100];
    char bad_path[1100];
    char key_path[1100];
    char info_path[1100];
    FILE *fp;
    FILE *fp_bad;
    u64 bytes_written;
    u64 bytes_total;
    u64 bad_sectors;
    u64 retries;
    u32 start_lba;
    u32 next_lba;
    u32 end_lba;
    /* checksums */
    void *sha1_ctx; /* allocated */
    void *md5_ctx;  /* allocated */
    u32 crc32;
    int cancelled;
    int read_errors;
} wud_dump_ctx_t;

int  wud_dump_init(wud_dump_ctx_t *ctx, const char *mount_path, const char *game_id, wud_format_t fmt, int resume);
int  wud_dump_run(wud_dump_ctx_t *ctx);
void wud_dump_close(wud_dump_ctx_t *ctx);
int  wud_write_resume(const wud_dump_ctx_t *ctx);
int  wud_load_resume(const char *resume_path, wud_resume_t *out);
int  wud_extract_key_info(const char *mount_path, const char *game_id);
int  wud_verify_against_dat(const char *mount_path, const char *sha1_hex, const char *md5_hex, u32 crc32);

/* WUX helpers */
int  wux_write_header(FILE *fp, u64 total_sectors, u32 sector_size);
u32  wux_hash_sector(const u8 *data, u32 len);

#endif

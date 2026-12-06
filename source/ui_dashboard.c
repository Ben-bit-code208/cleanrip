#include <gccore.h>
#include <stdio.h>
#include <string.h>
#include "ui_dashboard.h"
#include "FrameBufferMagic.h"
#include "IPLFontWrite.h"
#include "main.h"

extern GXRModeObj *vmode;
extern char txtbuffer[];

static void draw_header(const char *title) {
    DrawFrameStart();
    DrawEmptyBox(10, 20, vmode->fbWidth-10, vmode->efbHeight-20, COLOR_BLACK);
    WriteFontStyled(320, 40, title ? title : "CleanRip WUD Suite", 1.0f, true, defaultColor);
    WriteFontStyled(320, 70, "Direct-DI MMIO  |  IOS58 USB2  |  No-SPOF", 0.7f, true, defaultColor);
}

void ui_dashboard_init(void) {
    /* textures/font already initialized by main */
}

void ui_show_status(const char *title, const char *line1, const char *line2, const char *line3) {
    draw_header(title);
    if (line1) WriteCentre(160, (char*)line1);
    if (line2) WriteCentre(200, (char*)line2);
    if (line3) WriteCentre(240, (char*)line3);
    WriteCentre(380, "Press A to continue");
    DrawAButton(240, 360);
    DrawFrameFinish();
    while (PAD_ButtonsHeld(0) & PAD_BUTTON_A) { VIDEO_WaitVSync(); PAD_ScanPads(); }
    while (!(PAD_ButtonsHeld(0) & PAD_BUTTON_A)) { VIDEO_WaitVSync(); PAD_ScanPads(); }
}

int ui_confirm(const char *title, const char *question) {
    int sel = 1;
    while (1) {
        draw_header(title);
        WriteCentre(180, (char*)question);
        DrawSelectableButton(120, 300, -1, 330, "Yes", sel ? B_SELECTED : B_NOSELECT, -1);
        DrawSelectableButton(380, 300, -1, 330, "No", !sel ? B_SELECTED : B_NOSELECT, -1);
        DrawFrameFinish();
        while (!(PAD_ButtonsHeld(0) & (PAD_BUTTON_LEFT|PAD_BUTTON_RIGHT|PAD_BUTTON_A|PAD_BUTTON_B))) { VIDEO_WaitVSync(); PAD_ScanPads(); }
        u32 b = PAD_ButtonsHeld(0);
        if (b & (PAD_BUTTON_LEFT|PAD_BUTTON_RIGHT)) sel = !sel;
        if (b & PAD_BUTTON_A) { while(PAD_ButtonsHeld(0)&PAD_BUTTON_A){PAD_ScanPads();VIDEO_WaitVSync();} return sel; }
        if (b & PAD_BUTTON_B) { while(PAD_ButtonsHeld(0)&PAD_BUTTON_B){PAD_ScanPads();VIDEO_WaitVSync();} return 0; }
        while (PAD_ButtonsHeld(0) & (PAD_BUTTON_LEFT|PAD_BUTTON_RIGHT|PAD_BUTTON_A|PAD_BUTTON_B)) { VIDEO_WaitVSync(); PAD_ScanPads(); }
    }
}

ui_action_t ui_dashboard_show(const char *iosver, const char *ahb, const char *drive_chip, const char *disc_type, const char *storage_line) {
    static const char *items[] = {
        "Dump WUD (Raw)",
        "Dump WUX (Compressed)",
        "Extract Keys & Info",
        "Resume Dump",
        "Verify Dump / Redump Check",
        "Drive Diagnostics",
        "Exit"
    };
    const int n = 7;
    int sel = 0;
    while (1) {
        draw_header("Wii/GC/Wii U Disc Dumping Suite");
        sprintf(txtbuffer, "IOS: %s   AHBPROT: %s   Drive: %s", iosver?iosver:"?", ahb?ahb:"?", drive_chip?drive_chip:"?");
        WriteFontStyled(320, 100, txtbuffer, 0.65f, true, defaultColor);
        sprintf(txtbuffer, "Disc: %s   Storage: %s", disc_type?disc_type:"None", storage_line?storage_line:"-");
        WriteFontStyled(320, 125, txtbuffer, 0.65f, true, defaultColor);

        for (int i=0;i<n;i++) {
            DrawSelectableButton(120, 160 + i*34, vmode->fbWidth-120, 190 + i*34, (char*)items[i], sel==i?B_SELECTED:B_NOSELECT, -1);
        }
        WriteFontStyled(320, 420, "D-Pad/IR: move  A: select  B: exit  Reset/Power: safe stop", 0.6f, true, defaultColor);
        DrawFrameFinish();

        while (!(PAD_ButtonsHeld(0) & (PAD_BUTTON_UP|PAD_BUTTON_DOWN|PAD_BUTTON_A|PAD_BUTTON_B|PAD_BUTTON_START))) { VIDEO_WaitVSync(); PAD_ScanPads(); }
        u32 b = PAD_ButtonsHeld(0);
        if (b & PAD_BUTTON_UP) { sel = (sel + n - 1) % n; }
        if (b & PAD_BUTTON_DOWN) { sel = (sel + 1) % n; }
        if (b & PAD_BUTTON_A) {
            while(PAD_ButtonsHeld(0)&PAD_BUTTON_A){PAD_ScanPads();VIDEO_WaitVSync();}
            switch(sel) {
                case 0: return UI_ACTION_DUMP_WUD;
                case 1: return UI_ACTION_DUMP_WUX;
                case 2: return UI_ACTION_EXTRACT_KEY;
                case 3: return UI_ACTION_RESUME;
                case 4: return UI_ACTION_VERIFY;
                case 5: return UI_ACTION_DIAGNOSTICS;
                case 6: return UI_ACTION_BACK;
            }
        }
        if (b & (PAD_BUTTON_B|PAD_BUTTON_START)) { while(PAD_ButtonsHeld(0)&(PAD_BUTTON_B|PAD_BUTTON_START)){PAD_ScanPads();VIDEO_WaitVSync();} return UI_ACTION_BACK; }
        while (PAD_ButtonsHeld(0) & (PAD_BUTTON_UP|PAD_BUTTON_DOWN|PAD_BUTTON_A|PAD_BUTTON_B|PAD_BUTTON_START)) { VIDEO_WaitVSync(); PAD_ScanPads(); }
    }
}

void ui_draw_dump_screen(int pct, double speed_mbs, double eta_sec, u64 written, u64 total, u64 bad, u64 retries, const char *fmt, const char *msg) {
    draw_header("Dumping Disc");
    sprintf(txtbuffer, "Format: %s   Progress: %d%%", fmt?fmt:"?", pct);
    WriteCentre(130, txtbuffer);
    /* simple bar */
    int x1=80, x2=vmode->fbWidth-80, y1=160, y2=190;
    DrawEmptyBox(x1,y1,x2,y2, 0x333333FF);
    int fill = x1 + ((x2-x1) * pct / 100);
    if (fill > x1+2) DrawEmptyBox(x1+2,y1+2,fill-2,y2-2, COLOR_GREEN);

    sprintf(txtbuffer, "Written: %llu / %llu MB", (unsigned long long)(written/1024/1024), (unsigned long long)(total/1024/1024));
    WriteCentre(230, txtbuffer);
    sprintf(txtbuffer, "Speed: %.2f MB/s   ETA: %u:%02u:%02u", speed_mbs, ((unsigned)eta_sec)/3600, (((unsigned)eta_sec)/60)%60, ((unsigned)eta_sec)%60);
    WriteCentre(260, txtbuffer);
    sprintf(txtbuffer, "Bad sectors: %llu   Retries: %llu", (unsigned long long)bad, (unsigned long long)retries);
    WriteCentre(290, txtbuffer);
    if (msg) WriteCentre(330, (char*)msg);
    WriteCentre(380, "B = cancel (resume saved)   Reset/Power = safe stop");
    DrawFrameFinish();
}

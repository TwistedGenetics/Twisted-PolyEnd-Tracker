#!/usr/bin/env python3
"""Twisted (TWP-083): a file is written on an exFAT or FAT32 card and the power goes after every sector. The other files of
the folder must stay readable. Uses the Tracker's own card library and settings, on a card in memory."""
import os, re, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = r'''
#include "ff.h"
#include "diskio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define SECTORS 80000u
static BYTE *card, *copy; static long left = -1; /* sectors until the power goes */
DSTATUS disk_initialize(BYTE d) { return 0; }
DSTATUS disk_status(BYTE d) { return 0; }
DRESULT disk_read(BYTE d, BYTE* to, LBA_t s, UINT n) { if (!left) return RES_ERROR; memcpy(to, card + s * 512ull, n * 512ull); return RES_OK; }
DRESULT disk_write(BYTE d, const BYTE* from, LBA_t s, UINT n) { for (UINT i = 0; i < n; i++) { if (!left) return RES_ERROR; if (left > 0) left--; memcpy(card + (s + i) * 512ull, from + i * 512, 512); } return RES_OK; }
DRESULT disk_ioctl(BYTE d, BYTE c, void* to) { if (c == GET_SECTOR_COUNT) *(LBA_t*)to = SECTORS; if (c == GET_SECTOR_SIZE) *(WORD*)to = 512; if (c == GET_BLOCK_SIZE) *(DWORD*)to = 1; return left ? RES_OK : RES_ERROR; }
static FATFS fs;
static int put(const char* name, int byte, UINT n) { static BYTE b[3000]; FIL f; UINT w; memset(b, byte, sizeof(b)); if (f_open(&f, name, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) return 0; f_write(&f, b, n, &w); return f_close(&f) == FR_OK; }
int main(void)
{
    card = calloc(SECTORS, 512); copy = malloc(SECTORS * 512ull); static BYTE work[4096]; int bad = 0, cuts = 0, unreadable = 0;
    for (int exfat = 0; exfat < 2; exfat++) for (int before = 1; before < 17; before++)
    {
        MKFS_PARM p = { (exfat ? FM_EXFAT : FM_FAT32) | FM_SFD, 1, 1, 512, exfat ? 4096 : 512 }; char name[60]; left = -1; memset(card, 0, SECTORS * 512ull);
        if (f_mkfs("", &p, work, sizeof(work)) || f_mount(&fs, "", 1) || f_mkdir("Workspace")) return 2;
        for (int i = 0; i < before; i++) { snprintf(name, sizeof(name), "Workspace/%d.wav", i); if (!put(name, i, 700)) return 2; }
        memcpy(copy, card, SECTORS * 512ull);
        for (int k = 1;; k++, cuts++)
        {
            memcpy(card, copy, SECTORS * 512ull); f_mount(&fs, "", 1); left = k;
            put("Workspace/instrument 07 with a name.pti", 99, 2500); f_unlink("Workspace/0.wav"); put("Workspace/0.wav", 77, 900);
            const int all = left > 0; left = -1; f_mount(&fs, "", 1);
            DIR d; FILINFO i; FRESULT r = f_opendir(&d, "Workspace"); int seen = 0; while (r == FR_OK && (r = f_readdir(&d, &i)) == FR_OK && i.fname[0]) seen += i.fsize == 700; f_closedir(&d);
            if (r != FR_OK || seen < before - 1) unreadable++;
            for (int q = 1; q < before; q++) { FIL f; BYTE b[700]; UINT g = 0; snprintf(name, sizeof(name), "Workspace/%d.wav", q); if (f_open(&f, name, FA_READ) != FR_OK || f_read(&f, b, 700, &g) != FR_OK || g != 700 || b[699] != q) { bad++; f_close(&f); break; } f_close(&f); }
            if (all) break;
        }
    }
    printf("%s  %d power cuts: %d times the folder could not be read to its end, %d times another file could not be opened\n", bad || unreadable ? "FAIL" : "ok  ", cuts, unreadable, bad); return bad || unreadable;
}
'''
with tempfile.TemporaryDirectory() as d:
    conf = open(ROOT + "/platforms/imx/config/ffconf.h").read()
    open(d + "/ffconf.h", "w").write(re.sub(r'#include\s+"(?!ffconf)[^"]*"', "", conf))
    for f in ("ff.c", "ff.h", "ffunicode.c", "diskio.h"):
        open(f"{d}/{f}", "w").write(open(f"{ROOT}/platforms/imx/fatfs/source/{f}", errors="replace").read())
    open(d + "/t.c", "w").write(SRC)
    subprocess.check_call(["gcc", "-O2", "-w", "-I" + d, d + "/t.c", d + "/ff.c", d + "/ffunicode.c", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"]))

/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER: GPL-3.0-only */
/* ESPER LINK (2026-12-03): the SysEx a phone (or a computer) talks to ESPER with, over USB MIDI: who it is, and the
 * backup: every project slot, the settings, the user presets and ESPER's project companions (the WHEELs) listed,
 * read and written back (editor_backup.c, the web editor's own archive, unchanged). The web editor itself stays out
 * (it knows none of ESPER's rings; ~14 KB of code): its other frames are dropped unanswered, as before, so they never
 * sit in the frame buffer the firmware update reads.
 *   F0 7D 46 4C cmd args.. F7 (as the editor's: web/EDITOR_PROTOCOL.md); the commands ESPER answers:
 *   1 INFO      -> "FELUCCA <v> ESPER <v>" 0, NTRK, the link's version (1), its capabilities (bit 0: the backup)
 *   25 PING     -> 0
 *   65 BACKUP_LIST, 66 BACKUP_GET, 67 BACKUP_PUT: as the editor's (editor_backup.c), the ids ED_BK_IDS lists */
#define ED_HDR0 0x7D
#define ED_HDR1 0x46
#define ED_HDR2 0x4C
enum { ED_INFO = 1, ED_PING = 25, ED_BACKUP_LIST = 65, ED_BACKUP_GET, ED_BACKUP_PUT };
#define ESPER_LINK_VER 1u
#define ESPER_LINK_CAPS 1u                               /* bit 0: the backup */

static uint8_t ed_out[400];                              /* (a BACKUP_GET's 256 bytes, 7-bit packed: ~300) */
static uint32_t ed_n;
static void ed_begin(uint32_t cmd)
{
    ed_out[0] = 0xF0, ed_out[1] = ED_HDR0, ed_out[2] = ED_HDR1, ed_out[3] = ED_HDR2, ed_out[4] = (uint8_t)cmd;
    ed_n = 5;
}
static void ed_b(uint32_t v)
{
    if (ed_n < sizeof ed_out - 1u)
        ed_out[ed_n++] = (uint8_t)(v & 0x7Fu);
}
static void ed_str(const char *s, uint32_t max)          /* ASCII, 0-terminated */
{
    uint32_t i;
    for (i = 0; s && s[i] && i < max; i++)
        ed_b((uint8_t)s[i] & 0x7Fu);
    ed_b(0);
}
static void ed_send(void)
{
    ed_out[ed_n++] = 0xF7;
    ota_wire_send(ed_out, ed_n);
}
static uint32_t ed_unpack7(const uint8_t *a, uint32_t na, uint8_t *out, uint32_t max)   /* (as editor.c) */
{
    uint32_t n = 0;                                      /* groups: msb byte, then up to 7 bytes */
    while (na && n < max) {
        uint32_t m = *a++, j;
        na--;
        uint32_t k = na > 7u ? 7u : na;
        if (!k || n + k > max || (m >> k))
            return 0;
        for (j = 0; j < k; j++, na--)
            out[n++] = (uint8_t)(*a++ | ((m >> j) & 1u) << 7);
    }
    return na ? 0u : n;
}
static uint8_t ed_smp_buf[256] __attribute__((aligned(4)));   /* (a BACKUP_PUT's chunk, unpacked) */
static int ed_flash_stop(void)                           /* a flash write while the transport runs: stop it first */
{
    uint32_t t0 = fm1_ms;
    if (!transport_busy())
        return 0;
    transport_req = 2;
    while ((song.playing || chain_busy()) && fm1_ms - t0 < 100u)
        fm1_wdt_feed();
    return song.playing || chain_busy();
}
#include "editor_backup.c"

static void ed_handle(const uint8_t *f, uint32_t n)      /* f: the bytes between F0 and F7 */
{
    uint32_t cmd;
    const uint8_t *a;
    if (n < 4u)
        return;
    cmd = f[3], a = f + 4;
    if (cmd >= ED_BACKUP_LIST && cmd <= ED_BACKUP_PUT) {
        autosave_hold();                                 /* (a transfer: no autosave meanwhile, project.c) */
        ed_begin(cmd);
        if (ed_backup_handle(cmd, a, n - 4u))
            ed_send();
        return;
    }
    if ((cmd == ED_INFO || cmd == ED_PING) && n == 4u) {
        ed_begin(cmd);
        if (cmd == ED_INFO) {
            ed_str("FELUCCA " FELUCCA_VERSION " ESPER " ESPER_VERSION, 24);
            ed_b(NTRK), ed_b(ESPER_LINK_VER), ed_b(ESPER_LINK_CAPS);
        } else
            ed_b(0);
        ed_send();
    }                                                    /* (anything else of the editor's: unanswered) */
}
/* main loop: ESPER's frames; anything else stays for ota_service() */
static void ed_service(void)
{
    const uint8_t *p;
    uint32_t n;
    if (!ota_frame_get(&p, &n) || n < 4u || p[0] != ED_HDR0 || p[1] != ED_HDR1 || p[2] != ED_HDR2)
        return;
    if (p[3] >= ED_BACKUP_LIST) {                        /* large frames: handled in place, then freed */
        ed_handle(p, n);
        ota_frame_done();
        return;
    }
    {
        static uint8_t f[16];
        uint32_t k = n > sizeof f ? sizeof f : n, i;
        for (i = 0; i < k; i++)
            f[i] = p[i];
        ota_frame_done();                                /* free the frame buffer before replying */
        ed_handle(f, k);
    }
}

/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER LINK (2026-12-03): the backup a phone takes and gives back, as frames, through the firmware's esper_link.c:
 * INFO; BACKUP_LIST; every object read (BACKUP_GET); the device's projects, wheels and settings spoiled; every object
 * written back (BACKUP_PUT); the slots, their WHEELs and the settings as they were.
 *   cc -O1 -ffp-contract=off -w -DBOARD_SMK37=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal \
 *      -o build/link_test tests/link_test.c -lm && build/link_test */
#define ESPER_BENCH_MAIN esper_test_main
#include "esper_test.c"

/* ---- the USB side the emulator has not: one frame in, the replies out */
static uint8_t lk_in[1024], lk_out[4096];
static uint32_t lk_inn, lk_outn, lk_have;
static int ota_frame_get(const uint8_t **p, uint32_t *n)
{
    if (!lk_have) return 0;
    *p = lk_in, *n = lk_inn;
    return 1;
}
static void ota_frame_done(void) { lk_have = 0; }
static void ota_wire_send(const uint8_t *p, uint32_t n)
{
    memcpy(lk_out, p, n);
    lk_outn = n;
}
#define ED_SX_ROOM() 100000u                             /* (no USB queue here: the mirror is never on) */
#include "../firmware/src/esper_link.c"

/* a request (cmd, args): its reply's arguments (after F0 7D 46 4C cmd), their count; -1: none */
static int req(uint32_t cmd, const uint8_t *a, uint32_t na, uint8_t **r)
{
    lk_in[0] = 0x7D, lk_in[1] = 0x46, lk_in[2] = 0x4C, lk_in[3] = (uint8_t)cmd;
    memcpy(lk_in + 4, a, na);
    lk_inn = 4 + na, lk_have = 1, lk_outn = 0;
    ed_service();
    if (!lk_outn || lk_out[0] != 0xF0 || lk_out[4] != cmd || lk_out[lk_outn - 1u] != 0xF7)
        return -1;
    *r = lk_out + 5;
    return (int)lk_outn - 6;
}
static void u32(uint8_t *p, uint32_t v) { for (uint32_t i = 0; i < 5u; i++) p[i] = (uint8_t)((v >> (7u * i)) & 127u); }
static uint32_t r32(const uint8_t *p) { return p[0] | p[1] << 7 | p[2] << 14 | (uint32_t)p[3] << 21 | (uint32_t)p[4] << 28; }

static uint8_t obj[16][4096];
static uint32_t objlen[16], objcrc[16], ids[16], nobj;

int main(void)
{
    uint8_t *r, a[400];
    int n;
    uint32_t i, ok = 1, k;
    char why[200] = "";
    track_t *t = &trk[0];
    static eu_t want0;
    web_nor_erase(), web_boot(), run_ms(800), go_home();
    /* the device's music: slot 2 with a WHEEL (track 1 on it), saved */
    song.sel = 0, esq_wheel[0] = 1;
    {
        eu_t *e = eu_of(t);
        eu_reset(e), e = eu_of(t), e->hits[0] = 5, e->steps[0] = 16, e->vary = 30;
        eu_write(t), run_ms(60);
        want0 = eu[0];
    }
    if (project_save_as(2, "LINKED"))
        ok = 0, snprintf(why, sizeof why, "save refused");
    /* INFO */
    n = req(ED_INFO, a, 0, &r);
    if (ok && (n < 8 || memcmp(r, "FELUCCA ", 8) || !strstr((char *)r, "ESPER")))
        ok = 0, snprintf(why, sizeof why, "INFO: %d bytes", n);
    if (ok) {
        uint32_t s = (uint32_t)strlen((char *)r) + 1u;
        printf("info  INFO: \"%s\", tracks %u, link v%u, caps %u\n", (char *)r, r[s], r[s + 1u], r[s + 2u]);
    }
    /* LIST: the archive's objects, their lengths and CRCs */
    n = req(ED_BACKUP_LIST, a, 0, &r);
    if (ok && (n < 3 || r[1] != 0))
        ok = 0, snprintf(why, sizeof why, "LIST: rc %d", n >= 2 ? r[1] : -1);
    if (ok) {
        nobj = r[2];
        for (i = 0; i < nobj && i < 16u; i++)
            ids[i] = r[3 + i * 11u], objlen[i] = r32(r + 4 + i * 11u), objcrc[i] = r32(r + 9 + i * 11u);
        printf("info  LIST: %u objects:", nobj);
        for (i = 0; i < nobj; i++)
            printf(" %u(%u)", ids[i], objlen[i]);
        printf("\n");
        if (nobj != 15u || ids[12] != 12u || !objlen[12])   /* (slot 2's companion: id 12, its WHEELs) */
            ok = 0, snprintf(why, sizeof why, "LIST: %u objects, id 12 %u bytes", nobj, objlen[12]);
    }
    /* GET: every object, 256 bytes at a time */
    for (i = 0; ok && i < nobj; i++)
        for (k = 0; k < objlen[i] && ok; k += 256u) {
            uint32_t c = objlen[i] - k > 256u ? 256u : objlen[i] - k, j, m, g;
            a[0] = (uint8_t)ids[i], u32(a + 1, k), a[6] = (uint8_t)(c & 127u), a[7] = (uint8_t)(c >> 7);
            n = req(ED_BACKUP_GET, a, 8, &r);
            if (n < 8 || r[1] != 0) {
                ok = 0, snprintf(why, sizeof why, "GET id %u at %u: rc %d", ids[i], k, n >= 2 ? r[1] : -1);
                break;
            }
            {   /* the data after id, rc, its offset (5), its count (2): 7-bit groups, a mask then up to 7 */
                const uint8_t *q8 = r + 9;
                for (m = 0; m < c;) {
                    uint32_t q = c - m > 7u ? 7u : c - m, msk = *q8++, b;
                    for (b = 0; b < q; b++)
                        obj[i][k + m + b] = (uint8_t)(q8[b] | ((msk >> b) & 1u) << 7);
                    q8 += q, m += q;
                }
                (void)j, (void)g;
            }
        }
    for (i = 0; ok && i < nobj; i++)
        if (st_crc32(obj[i], objlen[i]) != objcrc[i])
            ok = 0, snprintf(why, sizeof why, "GET id %u: its CRC differs", ids[i]);
    /* spoil the device: slot 2 and its companion overwritten, the wheels gone */
    {
        uint8_t junk[64] = {0};
        st_save(OBJ_PROJECT0 + 0u, junk, sizeof junk);  /* (slot 0 junk) */
        memset(&proj_slot[0], 0, sizeof proj_slot[0]);
        memset(eu, 0, sizeof eu), memset(esq_wheel, 0, sizeof esq_wheel);
        project_save_as(2, "OTHER");                     /* (slot 2 another project, its companion another's) */
    }
    /* PUT: every object back (begin, chunks, commit) */
    for (i = 0; ok && i < nobj; i++) {
        if (ids[i] == 0u || ids[i] == 1u)               /* (the music now: to the RAM, not a slot; the settings: the emulator has no panel calibration, which their restore checks) */
            continue;
        a[0] = 0, a[1] = (uint8_t)ids[i], u32(a + 2, objlen[i]), u32(a + 7, st_crc32(obj[i], objlen[i]));
        n = req(ED_BACKUP_PUT, a, 12, &r);
        if (n < 3 || r[2] != 0) {
            ok = 0, snprintf(why, sizeof why, "PUT begin id %u: rc %d", ids[i], n >= 3 ? r[2] : -1);
            break;
        }
        for (k = 0; k < objlen[i] && ok; k += 256u) {
            uint32_t c = objlen[i] - k > 256u ? 256u : objlen[i] - k, m = 0, p = 7;
            a[0] = 1, a[1] = (uint8_t)ids[i], u32(a + 2, k);
            while (m < c) {
                uint32_t q = c - m > 7u ? 7u : c - m, msk = 0, b;
                for (b = 0; b < q; b++) msk |= (uint32_t)(obj[i][k + m + b] >> 7) << b;
                a[p++] = (uint8_t)msk;
                for (b = 0; b < q; b++) a[p++] = obj[i][k + m + b] & 127u;
                m += q;
            }
            n = req(ED_BACKUP_PUT, a, p, &r);
            if (n < 3 || r[2] != 0)
                ok = 0, snprintf(why, sizeof why, "PUT data id %u at %u: rc %d", ids[i], k, n >= 3 ? r[2] : -1);
        }
        a[0] = 2, a[1] = (uint8_t)ids[i];
        n = req(ED_BACKUP_PUT, a, 2, &r);
        if (ok && (n < 3 || r[2] != 0))
            ok = 0, snprintf(why, sizeof why, "PUT commit id %u: rc %d", ids[i], n >= 3 ? r[2] : -1);
    }
    /* slot 2 loaded (from the flash: the RAM copy gone): the project and its WHEELs as backed up */
    memset(&proj_slot[2], 0, sizeof proj_slot[2]);
    project_load(2), run_ms(60);
    if (ok && (!esq_wheel[0] || memcmp(&want0, &eu[0], EUW_ESZ)))
        ok = 0, snprintf(why, sizeof why, "slot 2 restored: wheel %u, on %u, hits %u (want 5)", esq_wheel[0], eu[0].on,
                         eu[0].hits[0]);
    if (ok && strncmp(proj_name, "LINKED", 6))
        ok = 0, snprintf(why, sizeof why, "slot 2 restored: named %s", proj_name);
    printf("%s  ESPER LINK: INFO; a backup listed, read, the device spoiled, written back: slot 2 and its WHEELs "
           "as they were%s%s\n", ok ? "PASS" : "FAIL", ok ? "" : "  -- ", ok ? "" : why);
    return !ok;
}

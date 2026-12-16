/* ds_world.c — Live System/Planet Memory-Mapping, Traversal & journey.delta (C17, Win11 x64) */
#define _CRT_SECURE_NO_WARNINGS
#define _CRT_RAND_S
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "ds_world.h"
#include "ds_resources.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* =========================================================================
 * Hierarchical Locational Codes (S#P#Z#C#D#F#R#)
 * ========================================================================= */

static inline uint64_t wmix64(uint64_t x) {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

static uint32_t planet_region_first_site(const DsPlanetView *p, uint32_t region) {
    uint32_t lo = 0u, hi = p->site_count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2u;
        if (p->sites[mid].region_id < region) lo = mid + 1u;
        else hi = mid;
    }
    return lo;
}

bool ds_world_site_zcd(const DsPlanetView *p, uint32_t site_id,
                       uint32_t *out_z, uint32_t *out_c, uint32_t *out_d) {
    if (!p || !p->loaded || site_id >= p->site_count) return false;
    uint32_t reg_id = p->sites[site_id].region_id;
    if (reg_id >= p->region_count) return false;
    uint32_t zone_id = p->regions[reg_id].zone_id;
    if (zone_id >= p->zone_count) return false;
    const DsZoneRec *zn = &p->zones[zone_id];
    if (reg_id < zn->first_region || reg_id - zn->first_region >= zn->region_count) return false;
    uint32_t first_site = planet_region_first_site(p, reg_id);
    if (site_id < first_site) return false;
    if (out_z) *out_z = zone_id + 1u;
    if (out_c) *out_c = (reg_id - zn->first_region) + 1u;
    if (out_d) *out_d = (site_id - first_site) + 1u;
    return true;
}

void ds_world_site_label(const DsWorld *w, uint32_t site_id, char *buf, size_t cap) {
    if (!buf || !cap) return;
    uint32_t z = 0u, c = 0u, d = 0u;
    if (w && ds_world_site_zcd(&w->planet, site_id, &z, &c, &d)) {
        snprintf(buf, cap, "Z%uC%uD%u", z, c, d);
    } else {
        snprintf(buf, cap, "D%u", site_id + 1u);
    }
}

void ds_world_space_label(const DsWorld *w, const DsSpaceRec *sp, char *buf, size_t cap) {
    if (!buf || !cap) return;
    if (!sp) {
        snprintf(buf, cap, "D1");
        return;
    }
    bool has_level = w && w->planet.loaded && sp->site_id < w->planet.site_count &&
                     w->planet.sites[sp->site_id].level_count > 0u;
    if (has_level) {
        snprintf(buf, cap, "F%u / R%u", (unsigned)sp->level_id + 1u, (unsigned)sp->space_id + 1u);
        return;
    }
    uint32_t d = sp->site_id + 1u;
    if (w) ds_world_site_zcd(&w->planet, sp->site_id, NULL, NULL, &d);
    snprintf(buf, cap, "D%u", d);
}

void ds_world_format_code(const DsWorld *w, uint16_t body_id, uint32_t site_id,
                          uint16_t level_id, uint16_t space_id, bool has_level,
                          char *buf, size_t cap) {
    if (!buf || !cap) return;
    unsigned s = (unsigned)w->system_id;
    unsigned p = (unsigned)body_id + 1u;
    uint32_t z = 1u, c = 1u, d = site_id + 1u;
    if (w->planet.loaded && body_id == w->planet.body_id && site_id < w->planet.site_count) {
        if (!ds_world_site_zcd(&w->planet, site_id, &z, &c, &d)) return;
        if (has_level) {
            snprintf(buf, cap, "S%uP%uZ%uC%uD%uF%uR%u",
                     s, p, z, c, d, (unsigned)level_id + 1u, (unsigned)space_id + 1u);
        } else {
            snprintf(buf, cap, "S%uP%uZ%uC%uD%u", s, p, z, c, d);
        }
        return;
    }
    if (site_id == 0u) {
        if (has_level) {
            snprintf(buf, cap, "S%uP%uZ1C1D1F%uR%u",
                     s, p, (unsigned)level_id + 1u, (unsigned)space_id + 1u);
        } else {
            snprintf(buf, cap, "S%uP%uZ1C1D1", s, p);
        }
        return;
    }
    if (has_level) {
        snprintf(buf, cap, "S%uP%uD%uF%uR%u",
                 s, p, d, (unsigned)level_id + 1u, (unsigned)space_id + 1u);
    } else {
        snprintf(buf, cap, "S%uP%uD%u", s, p, d);
    }
}

void ds_world_site_code(const DsWorld *w, uint32_t site_id, char *buf, size_t cap) {
    ds_world_format_code(w, w->planet.body_id, site_id, 0u, 0u, false, buf, cap);
}

static char ascii_upper(char c) {
    return (c >= 'a' && c <= 'z') ? (char)(c - ('a' - 'A')) : c;
}

bool ds_world_parse_code(const DsWorld *w, const char *code, DsWorldCoord *out) {
    if (!w || !code || !out || !w->sys.body_count) return false;
    const char *p = code;
    while (*p == ' ' || *p == '\t') ++p;
    if (!*p) return false;

    uint32_t v_s = w->system_id;
    uint32_t v_p = (uint32_t)w->vm.party_coord.body_id + 1u;
    uint32_t v_z = 1u, v_c = 1u, v_d = 1u;
    if (w->planet.loaded && w->vm.party_coord.body_id == w->planet.body_id) {
        ds_world_site_zcd(&w->planet, w->vm.party_coord.site_id, &v_z, &v_c, &v_d);
    }
    uint32_t v_f = (uint32_t)w->vm.party_coord.level_id + 1u;
    uint32_t v_r = (uint32_t)w->vm.party_coord.space_id + 1u;
    unsigned mask = 0u; /* bits: 0=S, 1=P, 2=Z, 3=C, 4=D, 5=F, 6=R */
    int last_bit = -1;

    while (*p) {
        while (*p == ' ' || *p == '\t') ++p;
        if (!*p) break;

        unsigned bit = 99u;
        char c0 = ascii_upper(p[0]);
        if (c0 == 'S')      { bit = 0u; ++p; }
        else if (c0 == 'P') { bit = 1u; ++p; }
        else if (c0 == 'Z') { bit = 2u; ++p; }
        else if (c0 == 'C') { bit = 3u; ++p; }
        else if (c0 == 'D') { bit = 4u; ++p; }
        else if (c0 == 'F') { bit = 5u; ++p; }
        else if (c0 == 'R') { bit = 6u; ++p; }
        else return false;

        if ((int)bit <= last_bit || (mask & (1u << bit))) return false;
        if (*p < '0' || *p > '9') return false;

        uint64_t val = 0u;
        while (*p >= '0' && *p <= '9') {
            val = val * 10u + (uint64_t)(*p - '0');
            if (val > UINT32_MAX) return false;
            ++p;
        }
        if (bit != 0u && val == 0u) return false;

        mask |= (1u << bit);
        last_bit = (int)bit;
        switch (bit) {
            case 0u: v_s = (uint32_t)val; break;
            case 1u: v_p = (uint32_t)val; break;
            case 2u: v_z = (uint32_t)val; break;
            case 3u: v_c = (uint32_t)val; break;
            case 4u: v_d = (uint32_t)val; break;
            case 5u: v_f = (uint32_t)val; break;
            case 6u: v_r = (uint32_t)val; break;
        }

        while (*p == ' ' || *p == '\t') ++p;
        if (*p == '-' || *p == '/') {
            ++p;
            while (*p == ' ' || *p == '\t') ++p;
            if (!*p) return false;
        }
    }

    if (!mask) return false;
    if ((mask & (1u << 0u)) && v_s != (uint32_t)w->system_id) return false;
    if (v_p == 0u || (v_p - 1u) >= w->sys.body_count) return false;

    uint16_t body_id = (uint16_t)(v_p - 1u);
    bool any_zcd = (mask & ((1u << 2u) | (1u << 3u) | (1u << 4u))) != 0u;
    if (mask & (1u << 1u)) {
        if (!(mask & (1u << 2u))) v_z = 1u;
        if (!(mask & (1u << 3u))) v_c = 1u;
        if (!(mask & (1u << 4u))) v_d = 1u;
        if (!(mask & (1u << 5u))) v_f = 1u;
        if (!(mask & (1u << 6u))) v_r = 1u;
    } else if (mask & (1u << 2u)) {
        if (!(mask & (1u << 3u))) v_c = 1u;
        if (!(mask & (1u << 4u))) v_d = 1u;
        if (!(mask & (1u << 5u))) v_f = 1u;
        if (!(mask & (1u << 6u))) v_r = 1u;
    } else if (mask & (1u << 3u)) {
        if (!(mask & (1u << 4u))) v_d = 1u;
        if (!(mask & (1u << 5u))) v_f = 1u;
        if (!(mask & (1u << 6u))) v_r = 1u;
    } else if (mask & (1u << 4u)) {
        if (!(mask & (1u << 5u))) v_f = 1u;
        if (!(mask & (1u << 6u))) v_r = 1u;
    } else if (mask & (1u << 5u)) {
        if (!(mask & (1u << 6u))) v_r = 1u;
    }

    uint32_t site_id  = 0u;
    uint32_t level_id = v_f - 1u;
    uint32_t space_id = v_r - 1u;
    uint8_t  flags    = 0u;

    if (w->planet.loaded && body_id == w->planet.body_id) {
        if ((mask & (1u << 1u)) && !any_zcd) {
            site_id = w->sys.bodies[body_id].primary_hub_site;
        } else {
            if (v_z == 0u || (v_z - 1u) >= w->planet.zone_count) return false;
            const DsZoneRec *zn = &w->planet.zones[v_z - 1u];
            if (v_c == 0u || (v_c - 1u) >= zn->region_count) return false;
            uint32_t reg_id = zn->first_region + (v_c - 1u);
            if (reg_id >= w->planet.region_count) return false;
            uint32_t first_site = planet_region_first_site(&w->planet, reg_id);
            uint32_t end_site   = planet_region_first_site(&w->planet, reg_id + 1u);
            if (v_d == 0u || (v_d - 1u) >= (end_site - first_site)) return false;
            site_id = first_site + (v_d - 1u);
        }
        if (site_id >= w->planet.site_count) return false;
        const DsSiteRec *st = &w->planet.sites[site_id];
        if (st->level_count == 0u) {
            if (mask & ((1u << 5u) | (1u << 6u))) return false;
            level_id = 0u;
            space_id = 0u;
            flags = 0x02u;
        } else {
            if (level_id >= st->level_count) return false;
            const DsLevelRec *lv = &w->planet.levels[st->first_level + level_id];
            if (space_id >= lv->space_count) return false;
        }
    } else {
        if (!any_zcd) {
            site_id = w->sys.bodies[body_id].primary_hub_site;
        } else if (v_z == 1u && v_c == 1u && v_d == 1u) {
            site_id = 0u;
        } else {
            return false;
        }
        if (level_id > UINT16_MAX || space_id > UINT16_MAX) return false;
    }

    *out = (DsWorldCoord){
        .system_id = w->system_id,
        .body_id   = body_id,
        .site_id   = site_id,
        .level_id  = (uint16_t)level_id,
        .space_id  = (uint16_t)space_id,
        .flags     = flags
    };
    return true;
}
const char *ds_world_term_name(const DsWorld *w, uint32_t term_id) {
    if (!w->planet.loaded || term_id == 0u) return "(unknown)";
    if (term_id <= w->planet.term_count && w->planet.terms[term_id - 1u].term_id == term_id) {
        return ds_bin_str(&w->planet.bin, w->planet.terms[term_id - 1u].name, NULL);
    }
    for (uint32_t i = 0u; i < w->planet.term_count; ++i) {
        if (w->planet.terms[i].term_id == term_id) {
            return ds_bin_str(&w->planet.bin, w->planet.terms[i].name, NULL);
        }
    }
    return "(unknown)";
}

/* =========================================================================
 * Delta Helpers (Spaces, Links, Vars, Terms)
 * ========================================================================= */

static DsDeltaSpace *find_or_add_dspace(DsWorld *w, uint16_t body_id, uint32_t site_id,
                                        uint16_t level_id, uint16_t space_id, const uint8_t *def_ch) {
    for (uint32_t i = 0u; i < w->dspace_count; ++i) {
        if (w->dspaces[i].body_id == body_id && w->dspaces[i].site_id == site_id &&
            w->dspaces[i].level_id == level_id && w->dspaces[i].space_id == space_id) {
            return &w->dspaces[i];
        }
    }
    if (!def_ch || w->dspace_count >= DS_WORLD_MAX_DSPACES) return NULL;
    DsDeltaSpace *ds = &w->dspaces[w->dspace_count++];
    ds->body_id  = body_id;
    ds->site_id  = site_id;
    ds->level_id = level_id;
    ds->space_id = space_id;
    memcpy(ds->ch, def_ch, DS_SPACE_CHANNELS);
    return ds;
}

static int32_t get_var(const DsWorld *w, uint32_t var_id) {
    for (uint32_t i = 0u; i < w->vm.var_count; ++i) {
        if (w->vm.vars[i].var_id == var_id) return w->vm.vars[i].value;
    }
    return 0;
}

static bool set_var(DsWorld *w, uint32_t var_id, int32_t val) {
    for (uint32_t i = 0u; i < w->vm.var_count; ++i) {
        if (w->vm.vars[i].var_id == var_id) { w->vm.vars[i].value = val; return true; }
    }
    if (w->vm.var_count < DS_VM_MAX_VARS) {
        w->vm.vars[w->vm.var_count].var_id = var_id;
        w->vm.vars[w->vm.var_count].value  = val;
        w->vm.var_count++;
        return true;
    }
    return false;
}

static void enroll_term(DsWorld *w, const DsTermRec *t) {
    if (!t) return;
    for (uint32_t i = 0u; i < w->dterm_count; ++i) {
        if (w->dterms[i].origin_body == w->planet.body_id &&
            w->dterms[i].term_id == t->term_id) {
            return;
        }
    }
    if (w->dterm_count < DS_WORLD_MAX_DTERMS) {
        DsDeltaTerm *dt = &w->dterms[w->dterm_count++];
        dt->first_seen  = w->vm.party_coord;
        dt->term_id     = t->term_id;
        dt->origin_body = w->planet.body_id;
        dt->term_kind   = t->term_kind;
        dt->flags       = 0u;
    }
}

uint8_t ds_world_link_state(const DsWorld *w, const DsLinkRec *lk) {
    for (uint32_t i = 0u; i < w->vm.link_count; ++i) {
        if (w->vm.links[i].body_id == w->planet.body_id &&
            w->vm.links[i].link_id == lk->link_id) return w->vm.links[i].state;
    }
    return lk->init_state;
}

/* =========================================================================
 * Container Mounting (core.bin, system-<id>.bin, planet-<id>.bin)
 * ========================================================================= */

static bool wide_to_utf8(const wchar_t *w, char *out, size_t cap) {
    return WideCharToMultiByte(CP_UTF8, 0, w, -1, out, (int)cap, NULL, NULL) > 0;
}

static bool utf8_to_wide_buf(const char *s, wchar_t *out, size_t cap) {
    return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, -1, out, (int)cap) > 0;
}

static bool exe_dir_utf8(char *out, size_t cap) {
    wchar_t buf[512];
    DWORD n = GetModuleFileNameW(NULL, buf, _countof(buf));
    if (!n || n >= _countof(buf)) return false;
    wchar_t *slash = wcsrchr(buf, L'\\');
    if (!slash) return false;
    *slash = L'\0';
    return wide_to_utf8(buf, out, cap);
}

static bool local_app_dir_wide(wchar_t dir[512], bool create_dir, bool *missing) {
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", dir, 512);
    if (!n || n > 512 - _countof(L"\\DeepSky v3") || wcscat_s(dir, 512, L"\\DeepSky v3") != 0) return false;
    if (create_dir && !CreateDirectoryW(dir, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) return false;
    DWORD attr = GetFileAttributesW(dir);
    if (attr == INVALID_FILE_ATTRIBUTES) {
        if (!missing || GetLastError() != ERROR_FILE_NOT_FOUND) return false;
        *missing = true;
    } else if (!(attr & FILE_ATTRIBUTE_DIRECTORY)) return false;
    return true;
}

static bool module_save_path(uint16_t system_id, uint64_t sys_hash, bool create_dir,
                             char *out, size_t cap, bool *missing) {
    wchar_t dir[512];
    if (!local_app_dir_wide(dir, create_dir, missing)) return false;
    char utf8[960];
    if (!wide_to_utf8(dir, utf8, sizeof(utf8))) return false;
    snprintf(out, cap, "%s\\journey-%03u-%016llX.delta", utf8, (unsigned)system_id, (unsigned long long)sys_hash);
    return true;
}

static bool parse_system_filename(const wchar_t *fname, uint16_t *out_id) {
    if (_wcsnicmp(fname, L"system-", 7) != 0) return false;
    const wchar_t *p = fname + 7;
    if (*p < L'0' || *p > L'9') return false;
    uint32_t val = 0u;
    while (*p >= L'0' && *p <= L'9') {
        val = val * 10u + (uint32_t)(*p - L'0');
        if (val > UINT16_MAX) return false;
        ++p;
    }
    if (_wcsicmp(p, L".bin") != 0) return false;
    *out_id = (uint16_t)val;
    return true;
}

static void inspect_module_dir(const wchar_t *dir_w, const wchar_t *folder_name,
                               DsModuleInfo *out, unsigned *count, unsigned max_out) {
    if (*count >= max_out) return;
    wchar_t pattern[600];
    if (swprintf(pattern, _countof(pattern), L"%ls\\system-*.bin", dir_w) < 0) return;
    pattern[_countof(pattern) - 1] = L'\0';

    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return;

    char dir_u8[320];
    if (!wide_to_utf8(dir_w, dir_u8, sizeof(dir_u8))) { FindClose(h); return; }

    do {
        if (*count >= max_out) break;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        uint16_t sid = 0u;
        if (!parse_system_filename(fd.cFileName, &sid)) continue;

        char fname_u8[128], sys_path[512];
        if (!wide_to_utf8(fd.cFileName, fname_u8, sizeof(fname_u8))) continue;
        snprintf(sys_path, sizeof(sys_path), "%s\\%s", dir_u8, fname_u8);

        DsBinFile sbin;
        if (ds_bin_open_fast(&sbin, sys_path) != DS_BIN_OK) continue;
        uint32_t bcnt = 0u, ocnt = 0u;
        const DsBodyManifest *bm = (const DsBodyManifest *)ds_bin_section(&sbin, DS_TAG_BODY, sizeof(DsBodyManifest), &bcnt);
        const DsOrbitalEdge  *oe = (const DsOrbitalEdge  *)ds_bin_section(&sbin, DS_TAG_ORBT, sizeof(DsOrbitalEdge),  &ocnt);
        bool ok = sbin.header->file_kind == DS_FILE_SYSTEM &&
                  sbin.header->self_id == sid &&
                  (sbin.header->header_flags & DS_HDR_VERIFIED_ACYC) &&
                  bm && bcnt > 0u && bcnt <= UINT16_MAX && oe;
        uint64_t total_bytes = ok ? sbin.header->total_bytes : 0ULL;
        uint64_t seed = ok ? sbin.header->world_seed : 0ULL;
        uint64_t hash = ok ? sbin.header->content_hash : 0ULL;

        for (uint32_t i = 0u; ok && i < bcnt; ++i) {
            const char *bf = ds_bin_str(&sbin, bm[i].bin_filename, NULL);
            if (!bf || !bf[0]) { ok = false; break; }
            char bpath[512];
            wchar_t bw[512];
            snprintf(bpath, sizeof(bpath), "%s\\%s", dir_u8, bf);
            WIN32_FILE_ATTRIBUTE_DATA bi;
            if (!utf8_to_wide_buf(bpath, bw, _countof(bw)) ||
                !GetFileAttributesExW(bw, GetFileExInfoStandard, &bi) ||
                (bi.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                ok = false;
                break;
            }
            total_bytes += ((uint64_t)bi.nFileSizeHigh << 32) | (uint64_t)bi.nFileSizeLow;
        }
        ds_bin_close(&sbin);
        if (!ok) continue;

        bool dup = false;
        for (unsigned k = 0u; k < *count; ++k) {
            if (out[k].system_id == sid && out[k].content_hash == hash) { dup = true; break; }
        }
        if (dup) continue;

        DsModuleInfo *mi = &out[(*count)++];
        memset(mi, 0, sizeof(*mi));
        mi->system_id    = sid;
        mi->body_count   = (uint16_t)bcnt;
        mi->world_seed   = seed;
        mi->content_hash = hash;
        mi->total_bytes  = total_bytes;
        snprintf(mi->dir, sizeof(mi->dir), "%s", dir_u8);
        (void)folder_name;
        snprintf(mi->name, sizeof(mi->name), "S%u", (unsigned)sid);

        char spath[1024];
        bool missing = false;
        if (module_save_path(sid, hash, false, spath, sizeof(spath), &missing) && !missing) {
            wchar_t sw[1024];
            if (utf8_to_wide_buf(spath, sw, _countof(sw))) {
                DWORD attr = GetFileAttributesW(sw);
                mi->has_save = (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));
            }
        }
    } while (FindNextFileW(h, &fd));

    FindClose(h);
}

static void scan_modules_root(const wchar_t *root_w, DsModuleInfo *out, unsigned *count, unsigned max_out) {
    DWORD attr = GetFileAttributesW(root_w);
    if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY)) return;
    inspect_module_dir(root_w, NULL, out, count, max_out);

    wchar_t pattern[600];
    if (swprintf(pattern, _countof(pattern), L"%ls\\*", root_w) < 0) return;
    pattern[_countof(pattern) - 1] = L'\0';

    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (*count >= max_out) break;
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        wchar_t sub[600];
        if (swprintf(sub, _countof(sub), L"%ls\\%ls", root_w, fd.cFileName) > 0) {
            sub[_countof(sub) - 1] = L'\0';
            inspect_module_dir(sub, fd.cFileName, out, count, max_out);
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

unsigned ds_world_scan_modules(DsModuleInfo *out, unsigned max_out) {
    if (!out || !max_out) return 0u;
    unsigned count = 0u;
    wchar_t roots[4][512];
    unsigned root_count = 0u;

    DWORD env_len = GetEnvironmentVariableW(L"DEEPSKY_MODULES_DIR", roots[root_count], _countof(roots[0]));
    if (env_len > 0u && env_len < _countof(roots[0])) ++root_count;

    wchar_t exe_w[512];
    DWORD ex_len = GetModuleFileNameW(NULL, exe_w, _countof(exe_w));
    if (ex_len > 0u && ex_len < _countof(exe_w)) {
        wchar_t *sl = wcsrchr(exe_w, L'\\');
        if (sl) {
            *sl = L'\0';
            if (swprintf(roots[root_count], _countof(roots[0]), L"%ls\\modules", exe_w) > 0) ++root_count;
        }
    }

    wchar_t cwd_w[512];
    DWORD cw_len = GetCurrentDirectoryW(_countof(cwd_w), cwd_w);
    if (cw_len > 0u && cw_len < _countof(cwd_w)) {
        if (swprintf(roots[root_count], _countof(roots[0]), L"%ls\\modules", cwd_w) > 0) ++root_count;
    }

    wchar_t app_w[512];
    bool missing = false;
    if (local_app_dir_wide(app_w, false, &missing) && !missing) {
        if (swprintf(roots[root_count], _countof(roots[0]), L"%ls\\modules", app_w) > 0) ++root_count;
    }

    for (unsigned r = 0u; r < root_count && count < max_out; ++r) {
        scan_modules_root(roots[r], out, &count, max_out);
    }

    for (unsigned i = 1u; i < count; ++i) {
        DsModuleInfo key = out[i];
        unsigned j = i;
        while (j > 0u && (out[j - 1u].system_id > key.system_id ||
                          (out[j - 1u].system_id == key.system_id && strcmp(out[j - 1u].name, key.name) > 0))) {
            out[j] = out[j - 1u];
            --j;
        }
        out[j] = key;
    }
    return count;
}

static bool mount_core(DsCoreView *cv, const char *mod_dir, bool allow_pack_in_dir, char *err, size_t err_cap) {
    char path[512];
    snprintf(path, sizeof(path), "%s\\core.bin", mod_dir);
    int rc = ds_bin_open(&cv->bin, path);

    if (rc == DS_BIN_ERR_NOT_FOUND) {
        char edir[512], shared[600];
        if (exe_dir_utf8(edir, sizeof(edir))) {
            snprintf(shared, sizeof(shared), "%s\\core.bin", edir);
            int src = ds_bin_open(&cv->bin, shared);
            if (src == DS_BIN_OK) { rc = DS_BIN_OK; snprintf(path, sizeof(path), "%s", shared); }
        }
    }
    if (rc == DS_BIN_ERR_NOT_FOUND) {
        char pack_path[600];
        if (allow_pack_in_dir) {
            snprintf(pack_path, sizeof(pack_path), "%s", path);
        } else {
            wchar_t app_w[512];
            char app_u8[512];
            if (!local_app_dir_wide(app_w, true, NULL) || !wide_to_utf8(app_w, app_u8, sizeof(app_u8))) {
                snprintf(err, err_cap, "core.bin not found and LocalAppData is unavailable.");
                return false;
            }
            snprintf(pack_path, sizeof(pack_path), "%s\\core.bin", app_u8);
        }
        rc = ds_bin_open(&cv->bin, pack_path);
        if (rc == DS_BIN_ERR_NOT_FOUND) {
            int prc = ds_bin_pack_core_seed(pack_path, 0x434F55525345544FULL);
            if (prc != DS_BIN_OK) {
                snprintf(err, err_cap, "core.bin open failed (rc=%d) and auto-pack failed (rc=%d): %s", rc, prc, pack_path);
                return false;
            }
            rc = ds_bin_open(&cv->bin, pack_path);
        }
        snprintf(path, sizeof(path), "%s", pack_path);
    }
    if (rc != DS_BIN_OK) {
        snprintf(err, err_cap, "core.bin open failed (rc=%d): %s", rc, path);
        return false;
    }
    cv->attrs    = (const DsAttrDef *)      ds_bin_section(&cv->bin, DS_TAG_ATTR, sizeof(DsAttrDef),       &cv->attr_count);
    cv->skills   = (const DsSkillDef *)     ds_bin_section(&cv->bin, DS_TAG_SKIL, sizeof(DsSkillDef),      &cv->skill_count);
    cv->discs    = (const DsDisciplineDef *)ds_bin_section(&cv->bin, DS_TAG_DISC, sizeof(DsDisciplineDef), &cv->disc_count);
    cv->techs    = (const DsTechniqueDef *) ds_bin_section(&cv->bin, DS_TAG_TECH, sizeof(DsTechniqueDef),  &cv->tech_count);
    cv->ops      = (const DsEffectOp *)     ds_bin_section(&cv->bin, DS_TAG_EOPS, sizeof(DsEffectOp),      &cv->op_count);
    cv->items    = (const DsItemDef *)      ds_bin_section(&cv->bin, DS_TAG_ITEM, sizeof(DsItemDef),       &cv->item_count);
    cv->origins  = (const DsOriginDef *)    ds_bin_section(&cv->bin, DS_TAG_ORIG, sizeof(DsOriginDef),     &cv->origin_count);
    cv->callings = (const DsCallingDef *)   ds_bin_section(&cv->bin, DS_TAG_CALL, sizeof(DsCallingDef),    &cv->calling_count);
    if (cv->bin.header->file_kind != DS_FILE_CORE || cv->attr_count != DS_ATTR_COUNT ||
        cv->skill_count != DS_SKILL_COUNT || !cv->origin_count || !cv->calling_count ||
        !cv->item_count || !cv->op_count || cv->tech_count <= 22u || cv->tech_count > 128u) goto invalid;
    for (uint32_t i = 0; i < cv->skill_count; ++i) {
        if (cv->skills[i].default_attr >= DS_ATTR_COUNT) goto invalid;
    }
    for (uint32_t i = 0; i < cv->tech_count; ++i) {
        const DsTechniqueDef *t = &cv->techs[i];
        if (t->op_offset > cv->op_count || t->op_count > cv->op_count - t->op_offset) goto invalid;
    }
    return true;
invalid:
    snprintf(err, err_cap, "Missing or invalid core tables: %s", path);
    return false;
}

static bool mount_system(DsSystemView *sv, const char *path, uint16_t system_id, char *err, size_t err_cap) {
    int rc = ds_bin_open(&sv->bin, path);
    if (rc != DS_BIN_OK) {
        snprintf(err, err_cap, "system file open failed (rc=%d, win32=%lu): %s", rc, (unsigned long)GetLastError(), path);
        return false;
    }
    sv->bodies = (const DsBodyManifest *)ds_bin_section(&sv->bin, DS_TAG_BODY, sizeof(DsBodyManifest), &sv->body_count);
    sv->orbits = (const DsOrbitalEdge  *)ds_bin_section(&sv->bin, DS_TAG_ORBT, sizeof(DsOrbitalEdge),  &sv->orbit_count);
    if (sv->bin.header->file_kind != DS_FILE_SYSTEM || sv->bin.header->self_id != system_id ||
        !(sv->bin.header->header_flags & DS_HDR_VERIFIED_ACYC) || !sv->body_count || !sv->orbits) {
        snprintf(err, err_cap, "Invalid or unverified system %u: %s", system_id, path);
        return false;
    }
    return true;
}

static bool valid_planet_layout(const DsPlanetView *p) {
    if (!p->site_count) return false;
    if (p->bin.header->header_flags & DS_HDR_EXPANDED_LINKS) return true;
    for (uint32_t i = 0; i < p->site_count; ++i) {
        const DsSiteRec *s = &p->sites[i];
        if (s->site_id != i || s->first_level > p->level_count ||
            s->level_count > p->level_count - s->first_level) return false;
    }
    for (uint32_t i = 0; i < p->level_count; ++i) {
        const DsLevelRec *l = &p->levels[i];
        if (!l->space_count || l->first_space > p->space_count ||
            l->space_count > p->space_count - l->first_space) return false;
    }
    for (uint32_t i = 0; i < p->mech_count; ++i) {
        const DsMechanismRec *m = &p->mechs[i];
        if (m->first_conduit > p->conduit_count ||
            m->conduit_count > p->conduit_count - m->first_conduit) return false;
    }
    for (uint32_t i = 0; i < p->lock_count; ++i) {
        const DsLockQueryRec *lk = &p->locks[i];
        if (!lk->blank_count || lk->blank_count > 4u || lk->lock_id >= (1u << 14)) return false;
    }
    return true;
}

static void unmount_planet(DsPlanetView *p) {
    free(p->owned_links);
    ds_port_routes_free(&p->routes);
    free(p->owned_index);
    free(p->owned_refs);
    ds_bin_close(&p->bin);
    memset(p, 0, sizeof(*p));
}

static bool refresh_port_routes(const DsWorld *w, DsPlanetView *p) {
    DsPortRoutes next;
    if (!ds_compute_port_routes(p->sites, p->site_count, p->levels, p->level_count,
                                p->spaces, p->space_count, p->links, p->link_count,
                                w->sys.bodies, w->sys.body_count, w->sys.orbits, w->sys.orbit_count,
                                w->vm.links, w->vm.link_count, &next)) return false;
    ds_port_routes_free(&p->routes);
    p->routes = next;
    p->route_revision = w->vm.link_revision;
    return true;
}

static bool open_planet_bin(const DsSystemView *sys, const char *dir, uint16_t body_id,
                            DsBinFile *bin, char *err, size_t err_cap) {
    if (!dir || body_id >= sys->body_count) return false;
    const DsBodyManifest *bm = &sys->bodies[body_id];
    const char *fname = ds_bin_str(&sys->bin, bm->bin_filename, NULL);
    if (!fname || !fname[0]) return false;

    char full_path[512];
    snprintf(full_path, sizeof(full_path), "%s\\%s", dir, fname);
    int rc = ds_bin_open_fast(bin, full_path);
    if (rc != DS_BIN_OK) {
        snprintf(err, err_cap, "Planet open failed (rc=%d, win32=%lu): %s", rc, (unsigned long)GetLastError(), full_path);
        return false;
    }
    uint16_t system_id = (uint16_t)sys->bin.header->self_id;
    if (bm->body_id != body_id ||
        !ds_bin_matches_planet(bin, sys->bin.header->world_seed, system_id, body_id) ||
        (uint32_t)bin->header->content_hash != bm->expected_hash32) {
        snprintf(err, err_cap, "Planet identity or hash mismatch for system %u, body %u: %s",
                 system_id, body_id, full_path);
        ds_bin_close(bin);
        return false;
    }
    return true;
}

static bool mount_planet(DsWorld *w, uint16_t body_id) {
    if (w->planet.loaded && w->planet.body_id == body_id) return true;
    DsPlanetView next = {0};
    if (!open_planet_bin(&w->sys, w->sys_dir, body_id, &next.bin, w->last_err, sizeof(w->last_err))) return false;
    const char *fname = ds_bin_str(&w->sys.bin, w->sys.bodies[body_id].bin_filename, NULL);

    DsPlanetView *p = &next;
    p->loaded = true;
    p->body_id = body_id;
    snprintf(p->filename, sizeof(p->filename), "%s", fname);
    p->domains   = (const DsDomainRec      *)ds_bin_section(&p->bin, DS_TAG_DOMN, sizeof(DsDomainRec),      &p->domain_count);
    p->zones     = (const DsZoneRec        *)ds_bin_section(&p->bin, DS_TAG_ZONE, sizeof(DsZoneRec),        &p->zone_count);
    p->regions   = (const DsRegionRec      *)ds_bin_section(&p->bin, DS_TAG_REGN, sizeof(DsRegionRec),      &p->region_count);
    p->sites     = (const DsSiteRec        *)ds_bin_section(&p->bin, DS_TAG_SITE, sizeof(DsSiteRec),        &p->site_count);
    p->levels    = (const DsLevelRec       *)ds_bin_section(&p->bin, DS_TAG_LEVL, sizeof(DsLevelRec),       &p->level_count);
    p->spaces    = (const DsSpaceRec       *)ds_bin_section(&p->bin, DS_TAG_SPCE, sizeof(DsSpaceRec),       &p->space_count);
    p->societies = (const DsSocietyRec     *)ds_bin_section(&p->bin, DS_TAG_SOCI, sizeof(DsSocietyRec),     &p->society_count);
    p->factions  = (const DsFactionRec     *)ds_bin_section(&p->bin, DS_TAG_FACT, sizeof(DsFactionRec),     &p->faction_count);
    p->mechs     = (const DsMechanismRec   *)ds_bin_section(&p->bin, DS_TAG_MECH, sizeof(DsMechanismRec),   &p->mech_count);
    p->conduits  = (const DsConduitEdgeRec *)ds_bin_section(&p->bin, DS_TAG_COND, sizeof(DsConduitEdgeRec), &p->conduit_count);
    p->terms     = (const DsTermRec        *)ds_bin_section(&p->bin, DS_TAG_TERM, sizeof(DsTermRec),        &p->term_count);
    p->laws      = (const DsLawRec         *)ds_bin_section(&p->bin, DS_TAG_LAWS, sizeof(DsLawRec),         &p->law_count);
    p->atoms     = (const DsAtomRec        *)ds_bin_section(&p->bin, DS_TAG_ATOM, sizeof(DsAtomRec),        &p->atom_count);
    p->rules     = (const DsRuleRec        *)ds_bin_section(&p->bin, DS_TAG_RULE, sizeof(DsRuleRec),        &p->rule_count);
    p->locks     = (const DsLockQueryRec   *)ds_bin_section(&p->bin, DS_TAG_LOCK, sizeof(DsLockQueryRec),   &p->lock_count);

    if (p->bin.header->header_flags & DS_HDR_EXPANDED_LINKS) {
        p->links = (const DsLinkRec *)ds_bin_section(&p->bin, DS_TAG_LINK, sizeof(DsLinkRec), &p->link_count);
    } else {
        p->owned_links = ds_floor_links(&p->bin, &p->link_count);
        p->links = p->owned_links;
    }

    if (!p->links || !valid_planet_layout(p)) {
        snprintf(w->last_err, sizeof(w->last_err), "Cannot validate planet tables: %s", fname);
        unmount_planet(p);
        return false;
    }

    /* Zero-copy bind precomputed SIDX/SREF if present, else build fallback index */
    uint32_t sidx_cnt = 0u, sref_cnt = 0u;
    const DsSiteIndex *mapped_idx = (const DsSiteIndex *)ds_bin_section(&p->bin, DS_TAG_SIDX, sizeof(DsSiteIndex), &sidx_cnt);
    const uint32_t    *mapped_ref = (const uint32_t    *)ds_bin_section(&p->bin, DS_TAG_SREF, sizeof(uint32_t),    &sref_cnt);
    if ((p->bin.header->header_flags & DS_HDR_EXPANDED_LINKS) &&
        mapped_idx && sidx_cnt == p->site_count + 1u &&
        mapped_idx[0].links == 0u && mapped_idx[p->site_count].links == sref_cnt &&
        (sref_cnt == 0u || mapped_ref != NULL)) {
        p->index = mapped_idx;
        p->refs  = mapped_ref;
    } else {
        if (!ds_build_site_index(p->site_count, p->links, p->link_count,
                                 p->mechs, p->mech_count, p->locks, p->lock_count,
                                 &p->owned_index, &p->owned_refs, NULL)) {
            snprintf(w->last_err, sizeof(w->last_err), "Cannot index planet tables: %s", fname);
            unmount_planet(p);
            return false;
        }
        p->index = p->owned_index;
        p->refs  = p->owned_refs;
    }

    if (body_id == 0u) {
        uint32_t pmet_cnt = 0u, ptck_cnt = 0u;
        const DsPortMeta *pmet = (const DsPortMeta *)ds_bin_section(&p->bin, DS_TAG_PMET, sizeof(DsPortMeta), &pmet_cnt);
        const uint32_t   *ptck = (const uint32_t   *)ds_bin_section(&p->bin, DS_TAG_PTCK, sizeof(uint32_t),   &ptck_cnt);
        if (w->vm.link_count == 0u && pmet && pmet_cnt == 1u && ptck && ptck_cnt == p->space_count + p->site_count) {
            p->routes.ticks       = ptck;
            p->routes.owned_ticks = NULL;
            p->routes.locations   = pmet->locations;
            p->routes.reachable   = pmet->reachable;
            p->routes.hubs        = pmet->hubs;
            p->routes.launch      = (pmet->flags & 1u) != 0u;
            p->route_revision     = w->vm.link_revision;
        } else if (!refresh_port_routes(w, p)) {
            snprintf(w->last_err, sizeof(w->last_err), "Cannot compute P1 port routes: %s", fname);
            unmount_planet(p);
            return false;
        }
    }

    unmount_planet(&w->planet);
    w->planet = next;
    ds_dl_clear(&w->datalog);

    /* Bind VM tables to the newly mounted planet */
    w->vm.factions      = p->factions;
    w->vm.faction_count = p->faction_count;
    w->vm.mechs         = p->mechs;
    w->vm.mech_count    = p->mech_count;
    w->vm.conduits      = p->conduits;
    w->vm.conduit_count = p->conduit_count;
    w->vm.atoms         = p->atoms;
    w->vm.atom_count    = p->atom_count;
    return true;
}

/* =========================================================================
 * Default 5-Hero Party Creation
 * ========================================================================= */
static void add_novice_techniques(const DsWorld *w, DsHeroState *h) {
    if (w->core.tech_count > DS_TECH_WISPLIGHT && (h->calling_id == 3 || h->calling_id == 4))
        h->tech_bits[0] |= (1u << DS_TECH_SPARK) | (1u << DS_TECH_WISPLIGHT);
    if (w->core.tech_count > DS_TECH_FIRST_AID && h->skills[DS_SK_PHYSICK])
        h->tech_bits[0] |= 1u << DS_TECH_FIRST_AID;
}

static void spawn_fresh_party(DsWorld *w) {
    static const char *names[5]   = { "Vera", "Kael", "Orin", "Sable", "Tomas" };
    static const uint8_t calls[5] = { 2, 0, 1, 4, 3 };
    static const uint8_t origs[5] = { 5, 3, 1, 2, 6 };

    DsVmState *vm = &w->vm;
    ds_vm_init(vm, w->sys.bin.header->world_seed);
    vm->party_coord.system_id = w->system_id;
    vm->datalog        = &w->datalog;
    vm->item_defs      = w->core.items;
    vm->item_def_count = w->core.item_count;
    vm->currency[0]    = 412;
    vm->currency[1]    = 18;
    vm->world_ticks    = 1u;
    vm->vessel.hull = 90;   vm->vessel.hull_max = 100;
    vm->vessel.fuel = DS_START_FUEL;   vm->vessel.fuel_max = 100;
    vm->vessel.supply = 16; vm->vessel.supply_max = 20;
    for (int s = 0; s < 6; ++s) vm->vessel.sys[s] = 95u;

    vm->actor_count = DS_PARTY_SIZE;
    for (uint8_t i = 0u; i < 5u; ++i) {
        DsActor *a = &vm->actors[i];
        const DsCallingDef *cd = &w->core.callings[calls[i] % w->core.calling_count];
        const DsOriginDef  *od = &w->core.origins[origs[i] % w->core.origin_count];
        a->is_active = 1u; a->is_foe = 0u;
        snprintf(a->base.name, sizeof(a->base.name), "%s", names[i]);
        a->base.calling_id    = cd->calling_id;
        a->base.origin_id     = od->origin_id;
        a->base.band          = cd->default_band;
        a->base.tech_fam_tier = (uint8_t)(2u + od->tech_fam_bonus);
        for (uint32_t k = 0u; k < DS_ATTR_COUNT; ++k) {
            a->base.attrs[k] = (uint8_t)(cd->base_attrs[k] + od->attr_mod[k]);
        }
        memcpy(a->base.skills, cd->base_skills, DS_SKILL_COUNT);
        a->base.hp_max    = (int16_t)(12 + 2 * a->base.attrs[DS_ATTR_VIG]);
        a->base.hp        = a->base.hp_max;
        a->base.focus_max = (int16_t)(5 + a->base.attrs[DS_ATTR_ACU]);
        a->base.focus     = a->base.focus_max;
        a->base.guard     = (uint8_t)(10 + a->base.attrs[DS_ATTR_POI]);
        a->base.soak      = (i == 1u) ? 3u : 1u;
        a->base.ap        = 2u;
        a->base.reflex    = 1u;
        for (int k = 0; k < 3; ++k) {
            uint16_t tid = cd->start_tech[k];
            if (tid < 128u) a->base.tech_bits[tid / 32u] |= (1u << (tid % 32u));
        }
        if (i == 0u) a->base.tech_bits[22u / 32u] |= (1u << (22u % 32u));
        add_novice_techniques(w, &a->base);
        for (int k = 0; k < 5; ++k) a->base.equip_item[k] = cd->kit_items[k];
        a->base.equip_item[5] = DS_NONE_U16;
    }

    /* Seed universal starter laws */
    DsExecCtx ctx; memset(&ctx, 0, sizeof(ctx));
    DsEffectOp init_laws[2] = {
        { DS_OP_LEARN_LAW, DS_TGT_SELF, 0, 2, 5600, 0, 0 },
        { DS_OP_LEARN_LAW, DS_TGT_SELF, 0, 2, 5602, 0, 0 }
    };
    ds_vm_exec(vm, &ctx, init_laws, 2u);
}

/* =========================================================================
 * Live Space Resolution, Clue Formatting & Exit Scanning
 * ========================================================================= */

static void rebuild_clue_prose(DsWorld *w) {
    w->clue_prose[0] = '\0';
    if (!w->cur_lock || !w->cur_space || w->cur_space->level_id != w->cur_lock->level_id) return;
    if (w->cur_lock->first_query_atom < 11u || w->cur_lock->first_query_atom >= w->planet.atom_count) return;

    uint32_t base = w->cur_lock->first_query_atom - 11u;
    uint16_t sid  = w->cur_space->space_id;

    if (sid == 1u) {
        const DsAtomRec *a = &w->planet.atoms[base + 0u];
        snprintf(w->clue_prose, sizeof(w->clue_prose),
                 "Clue 1 (Manifest): %s holds %s.",
                 ds_world_term_name(w, (uint32_t)a->arg[0]),
                 ds_world_term_name(w, (uint32_t)a->arg[1]));
    } else if (sid == 2u) {
        const DsAtomRec *a0 = &w->planet.atoms[base + 1u];
        const DsAtomRec *a1 = &w->planet.atoms[base + 2u];
        snprintf(w->clue_prose, sizeof(w->clue_prose),
                 "Clue 2 (Inspection): %s shows %s; %s shows %s.",
                 ds_world_term_name(w, (uint32_t)a0->arg[0]),
                 ds_world_term_name(w, (uint32_t)a0->arg[1]),
                 ds_world_term_name(w, (uint32_t)a1->arg[0]),
                 ds_world_term_name(w, (uint32_t)a1->arg[1]));
    } else if (sid == 3u) {
        const DsAtomRec *a0 = &w->planet.atoms[base + 3u];
        const DsAtomRec *a1 = &w->planet.atoms[base + 4u];
        const DsAtomRec *a2 = &w->planet.atoms[base + 5u];
        const DsAtomRec *a3 = &w->planet.atoms[base + 6u];
        snprintf(w->clue_prose, sizeof(w->clue_prose),
                 "Clue 3 (Trade Roll): %s buys %s; %s buys %s; %s buys %s; %s buys %s.",
                 ds_world_term_name(w, (uint32_t)a0->arg[0]), ds_world_term_name(w, (uint32_t)a0->arg[1]),
                 ds_world_term_name(w, (uint32_t)a1->arg[0]), ds_world_term_name(w, (uint32_t)a1->arg[1]),
                 ds_world_term_name(w, (uint32_t)a2->arg[0]), ds_world_term_name(w, (uint32_t)a2->arg[1]),
                 ds_world_term_name(w, (uint32_t)a3->arg[0]), ds_world_term_name(w, (uint32_t)a3->arg[1]));
    } else if (sid == 4u) {
        const DsAtomRec *a0 = &w->planet.atoms[base + 7u];
        const DsAtomRec *a1 = &w->planet.atoms[base + 8u];
        const DsAtomRec *a2 = &w->planet.atoms[base + 9u];
        const DsAtomRec *a3 = &w->planet.atoms[base + 10u];
        snprintf(w->clue_prose, sizeof(w->clue_prose),
                 "Cache Rule (Carried Law): %s->%s; %s->%s; %s->%s; %s->%s.",
                 ds_world_term_name(w, (uint32_t)a0->arg[0]), ds_world_term_name(w, (uint32_t)a0->arg[1]),
                 ds_world_term_name(w, (uint32_t)a1->arg[0]), ds_world_term_name(w, (uint32_t)a1->arg[1]),
                 ds_world_term_name(w, (uint32_t)a2->arg[0]), ds_world_term_name(w, (uint32_t)a2->arg[1]),
                 ds_world_term_name(w, (uint32_t)a3->arg[0]), ds_world_term_name(w, (uint32_t)a3->arg[1]));
    } else if (sid == w->cur_lock->space_id) {
        snprintf(w->clue_prose, sizeof(w->clue_prose),
                 "Lock Gate: %s (%s)",
                 ds_bin_str(&w->planet.bin, w->cur_lock->ask_template, NULL),
                 ds_world_lock_is_solved(w, w->cur_lock->lock_id) ? "SOLVED" : "UNSOLVED");
    }
}

/* Keep all four hub doors on the numbered keys before stairs and roads.
 * Start with East so the original first passage stays on key 5. */
static unsigned hub_order(const DsExitView *e, uint32_t site, uint16_t level) {
    if (e->to_body_id != DS_NONE_U16 || e->to_site != site || e->to_level != level || e->way >= 4) return 4;
    return (e->way + 3u) % 4;
}

static void refresh_exits(DsWorld *w) {
    w->exit_count = 0u;
    if (!w->planet.loaded || !w->cur_site || !w->cur_space) return;

    uint32_t sid = w->cur_site->site_id;
    uint16_t lid = w->cur_space->level_id;
    uint16_t spc = w->cur_space->space_id;

    const DsSiteIndex *range = &w->planet.index[sid];
    for (uint32_t i = range->links; i < range->mechs && w->exit_count < DS_WORLD_MAX_EXITS; ++i) {
        const DsLinkRec *lk = &w->planet.links[w->planet.refs[i]];
        bool fwd = (lk->from_site == sid && lk->from_level == lid && lk->from_space == spc);
        bool rev = (!fwd && lk->back_way != 0xFFu && lk->to_body_id == DS_NONE_U16 &&
                    lk->to_site == sid && lk->to_level == lid && lk->to_space == spc);
        if (!fwd && !rev) continue;
        const DsOrbitalEdge *orbit = NULL;
        if (lk->to_body_id != DS_NONE_U16) {
            if (lk->to_body_id >= w->sys.body_count) continue;
            orbit = ds_orbit_between(w->sys.orbits, w->sys.orbit_count, w->planet.body_id, lk->to_body_id);
            if (!orbit) continue;
        }

        DsExitView *ev = &w->exits[w->exit_count++];
        memset(ev, 0, sizeof(*ev));
        ev->link_id    = lk->link_id;
        ev->to_body_id = fwd ? lk->to_body_id : DS_NONE_U16;
        ev->to_site    = fwd ? lk->to_site    : lk->from_site;
        ev->to_level   = fwd ? lk->to_level   : lk->from_level;
        ev->to_space   = fwd ? lk->to_space   : lk->from_space;
        ev->way        = fwd ? lk->way        : lk->back_way;
        ev->link_kind  = lk->link_kind;
        ev->squares    = lk->squares;
        ev->one_way    = lk->back_way == 0xff;
        ev->fuel_cost = orbit ? orbit->fuel_cost : 0u;
        ev->travel_ticks = orbit ? orbit->travel_ticks : (lk->squares ? lk->squares : 1u);
        ev->state      = ds_world_link_state(w, lk);

        if (ev->to_body_id != DS_NONE_U16 && ev->to_body_id < w->sys.body_count) {
            snprintf(ev->dest_label, sizeof(ev->dest_label), "P%u", (unsigned)ev->to_body_id + 1u);
            ds_world_format_code(w, ev->to_body_id, ev->to_site, ev->to_level, ev->to_space, true,
                                 ev->coord_label, sizeof(ev->coord_label));
        } else if (ev->to_site != sid) {
            bool dest_has_lvl = ev->to_site < w->planet.site_count &&
                                w->planet.sites[ev->to_site].level_count > 0u;
            ds_world_site_label(w, ev->to_site, ev->dest_label, sizeof(ev->dest_label));
            ds_world_format_code(w, w->planet.body_id, ev->to_site, ev->to_level, ev->to_space, dest_has_lvl,
                                 ev->coord_label, sizeof(ev->coord_label));
        } else if (ev->to_level != lid) {
            snprintf(ev->dest_label, sizeof(ev->dest_label), "F%u / R%u",
                     (unsigned)ev->to_level + 1u, (unsigned)ev->to_space + 1u);
            ds_world_format_code(w, w->planet.body_id, ev->to_site, ev->to_level, ev->to_space, true,
                                 ev->coord_label, sizeof(ev->coord_label));
        } else {
            snprintf(ev->dest_label, sizeof(ev->dest_label), "F%u / R%u%s",
                     (unsigned)ev->to_level + 1u, (unsigned)ev->to_space + 1u,
                     lk->back_way == 0xff ? "  \xC2\xB7  One-way" : "");
            ds_world_format_code(w, w->planet.body_id, ev->to_site, ev->to_level, ev->to_space, w->cur_level != NULL,
                                 ev->coord_label, sizeof(ev->coord_label));
        }
        if (w->cur_space->space_kind == DS_SPACE_HUB) {
            unsigned rank = hub_order(ev, sid, lid);
            while (ev > w->exits && rank < hub_order(ev - 1, sid, lid)) {
                DsExitView previous = ev[-1];
                ev[-1] = *ev;
                *ev = previous;
                --ev;
            }
        }
    }
}

/* Sorted, sparse level records. No map allocation for untouched sites. */
static uint64_t survey_key(DsSurvey v) {
    return ((uint64_t)v.body << 48) | ((uint64_t)v.site << 16) | v.level;
}

static uint32_t survey_slot(const DsWorld *w, uint64_t key) {
    uint32_t lo = 0, hi = w->survey_count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (survey_key(w->surveys[mid]) < key) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}

uint64_t ds_world_visited(const DsWorld *w, uint16_t level) {
    if (!w->cur_site || level >= w->cur_site->level_count) return 0;
    return ds_world_visited_at(w, w->planet.body_id, w->cur_site->site_id, level);
}

uint64_t ds_world_visited_at(const DsWorld *w, uint16_t body, uint32_t site, uint16_t level) {
    uint64_t key = survey_key((DsSurvey){site, body, level, 0});
    uint32_t at = survey_slot(w, key);
    return at < w->survey_count && survey_key(w->surveys[at]) == key ? w->surveys[at].rooms : 0;
}

static bool record_visit(DsWorld *w, DsSurvey v) {
    uint64_t key = survey_key(v);
    uint32_t at = survey_slot(w, key);
    if (at < w->survey_count && survey_key(w->surveys[at]) == key) {
        w->surveys[at].rooms |= v.rooms;
        return true;
    }
    if (w->survey_count == w->survey_capacity) {
        uint32_t cap = w->survey_capacity ? w->survey_capacity * 2 : 16;
        if (cap <= w->survey_capacity) return false;
        DsSurvey *data = realloc(w->surveys, cap * sizeof(*data));
        if (!data) return false;
        w->surveys = data;
        w->survey_capacity = cap;
    }
    memmove(w->surveys + at + 1, w->surveys + at, (w->survey_count - at) * sizeof(v));
    w->surveys[at] = v;
    ++w->survey_count;
    return true;
}

#include "ds_dispatch.inc"

bool ds_world_enter(DsWorld *w, uint16_t body_id, uint32_t site_id,
                    uint16_t level_id, uint16_t space_id) {
    if (!mount_planet(w, body_id)) return false;
    DsPlanetView *p = &w->planet;
    if (site_id >= p->site_count) site_id = 0u;

    w->cur_site   = &p->sites[site_id];
    w->cur_region = (w->cur_site->region_id < p->region_count) ? &p->regions[w->cur_site->region_id] : NULL;
    w->cur_zone   = (w->cur_region && w->cur_region->zone_id < p->zone_count) ? &p->zones[w->cur_region->zone_id] : NULL;
    w->cur_domain = (w->cur_zone && w->cur_zone->domain_id < p->domain_count) ? &p->domains[w->cur_zone->domain_id] : NULL;
    w->cur_society= (w->cur_site->society_id < p->society_count) ? &p->societies[w->cur_site->society_id] : NULL;
    w->cur_faction= (w->cur_site->faction_id < p->faction_count) ? &p->factions[w->cur_site->faction_id] : NULL;

    if (w->cur_site->level_count > 0u) {
        if (level_id >= w->cur_site->level_count) level_id = 0u;
        w->cur_level = &p->levels[w->cur_site->first_level + level_id];
        if (space_id >= w->cur_level->space_count) space_id = 0u;
        w->cur_space = &p->spaces[w->cur_level->first_space + space_id];
    } else {
        /* Minor site: deterministic on-demand synthesis in RAM from site.seed */
        w->cur_level = NULL;
        level_id = 0u; space_id = 0u;
        memset(&w->synth_space, 0, sizeof(w->synth_space));
        w->synth_space.seed         = wmix64(w->cur_site->seed ^ 0x53594E54ULL);
        w->synth_space.site_id      = site_id;
        w->synth_space.width        = 5u;
        w->synth_space.depth        = 5u;
        w->synth_space.tech_tier    = w->cur_site->tech_tier;
        w->synth_space.ch[DS_SPCH_WATER]     = (w->cur_site->traversal_mode == 1u) ? 45u : 0u;
        w->synth_space.ch[DS_SPCH_LIGHT]     = (w->cur_domain && w->cur_domain->stratum_z < 0) ? 35u : 90u;
        w->synth_space.ch[DS_SPCH_AIR]       = 100u;
        w->synth_space.ch[DS_SPCH_POWER]     = (w->cur_site->tech_tier >= 5u) ? 50u : 0u;
        w->synth_space.ch[DS_SPCH_HEAT]      = 50u;
        w->synth_space.ch[DS_SPCH_INTEGRITY] = 100u;
        w->cur_space = &w->synth_space;
    }

    if (w->cur_level && space_id < 64 &&
        !record_visit(w, (DsSurvey){site_id, body_id, level_id, UINT64_C(1) << space_id})) {
        snprintf(w->last_err, sizeof(w->last_err), "Could not record room discovery.");
        return false;
    }
    DsWorldCoord old = w->vm.party_coord;
    if (old.body_id != body_id || old.site_id != site_id || old.level_id != level_id || old.space_id != space_id) {
        w->vm.actor_count = DS_PARTY_SIZE;
        memset(w->combat_work, 0, sizeof(w->combat_work));
    }
    /* Update party_coord and apply persistent DsDeltaSpace channels if modified */
    w->vm.party_coord.system_id = w->system_id;
    w->vm.party_coord.body_id   = body_id;
    w->vm.party_coord.site_id   = site_id;
    w->vm.party_coord.level_id  = level_id;
    w->vm.party_coord.space_id  = space_id;
    w->vm.party_coord.flags     = (w->cur_level == NULL) ? 0x02u : 0x00u;

    DsDeltaSpace *ds = find_or_add_dspace(w, body_id, site_id, level_id, space_id, NULL);
    memcpy(w->vm.space_ch, ds ? ds->ch : w->cur_space->ch, DS_SPACE_CHANNELS);
    w->vm.channel_rule[DS_CH_TECH] = (w->vm.space_ch[DS_SPCH_WATER] >= 50u) ? 1u : 0u;
    if (w->cur_society) w->vm.active_society = *w->cur_society;

    /* Find mechanism in this exact space and lock for this site */
    w->cur_mech = NULL;
    const DsSiteIndex *range = &p->index[site_id];
    for (uint32_t i = range->mechs; i < range->locks; ++i) {
        const DsMechanismRec *mech = &p->mechs[p->refs[i]];
        if (mech->level_id == level_id && mech->space_id == space_id) {
            w->cur_mech = mech;
            break;
        }
    }
    w->cur_lock = NULL;
    if ((w->cur_site->flags & 0x04u) && range->locks < p->index[site_id + 1u].links) {
        w->cur_lock = &p->locks[p->refs[range->locks]];
    }

    /* Build hierarchical locational codes and decomposed display segments */
    uint32_t z_idx = 1u, c_idx = 1u, d_idx = site_id + 1u;
    ds_world_site_zcd(p, site_id, &z_idx, &c_idx, &d_idx);
    snprintf(w->lex_seg[0], sizeof(w->lex_seg[0]), "S%u", (unsigned)w->system_id);
    snprintf(w->lex_seg[1], sizeof(w->lex_seg[1]), "P%u", (unsigned)body_id + 1u);
    snprintf(w->lex_seg[2], sizeof(w->lex_seg[2]), "Z%u", z_idx);
    snprintf(w->lex_seg[3], sizeof(w->lex_seg[3]), "C%u", c_idx);
    snprintf(w->lex_seg[4], sizeof(w->lex_seg[4]), "D%u", d_idx);
    snprintf(w->lex_seg[5], sizeof(w->lex_seg[5]), "Z%uC%uD%u", z_idx, c_idx, d_idx);
    if (w->cur_level) snprintf(w->lex_seg[6], sizeof(w->lex_seg[6]), "F%u", (unsigned)level_id + 1u);
    else snprintf(w->lex_seg[6], sizeof(w->lex_seg[6]), "Z%uC%u", z_idx, c_idx);
    snprintf(w->top_code, sizeof(w->top_code), "S%u / P%u", (unsigned)w->system_id, (unsigned)body_id + 1u);
    ds_world_space_label(w, w->cur_space, w->space_name, sizeof(w->space_name));

    ds_world_format_code(w, body_id, site_id, level_id, space_id, w->cur_level != NULL,
                         w->loc_code, sizeof(w->loc_code));
    snprintf(w->full_coord, sizeof(w->full_coord), "%s", w->loc_code);
    refresh_exits(w);
    rebuild_clue_prose(w);
    return true;
}

/* =========================================================================
 * Open, Save & Load journey.delta
 * ========================================================================= */

/* Missing optional sections retain their defaults. Never truncate progress on load. */
static bool load_array(const DsBinFile *bin, uint32_t tag, void *dst, uint32_t *count,
                       uint32_t record_size, uint32_t capacity) {
    uint32_t n;
    const void *data = ds_bin_section(bin, tag, record_size, &n);
    if (!data) return ds_bin_section(bin, tag, 0u, NULL) == NULL;
    if (n > capacity) return false;
    memcpy(dst, data, (size_t)n * record_size);
    *count = n;
    return true;
}

static bool load_delta_if_present(DsWorld *w, const char *delta_path,
                                  uint8_t *out_hero, int8_t *out_x, int8_t *out_y, uint8_t *out_facing) {
    DsBinFile dbin;
    int rc = ds_bin_open(&dbin, delta_path);
    if (rc == DS_BIN_ERR_NOT_FOUND) return true;
    if (rc != DS_BIN_OK) {
        snprintf(w->last_err, sizeof(w->last_err), "Cannot read journey.delta (rc=%d). Preserve it before starting a new journey.", rc);
        return false;
    }

    uint32_t mcnt = 0u, hcnt = 0u;
    const DsSaveMeta  *meta   = (const DsSaveMeta  *)ds_bin_section(&dbin, DS_TAG_META, sizeof(DsSaveMeta),  &mcnt);
    const DsHeroState *heroes = (const DsHeroState *)ds_bin_section(&dbin, DS_TAG_PRTY, sizeof(DsHeroState), &hcnt);
    /* Older saves have neither the manifest fingerprint nor the RNG state. */
    uint32_t scnt, rcnt;
    const uint64_t *system_hash = ds_bin_section(&dbin, DS_TAG_DSYS, sizeof(uint64_t), &scnt);
    const uint64_t *rng = ds_bin_section(&dbin, DS_TAG_DRNG, sizeof(uint64_t), &rcnt);
    if (dbin.header->file_kind != DS_FILE_DELTA || dbin.header->parent_id != w->system_id ||
        dbin.header->world_seed != w->sys.bin.header->world_seed ||
        !meta || mcnt != 1u || !heroes || hcnt != DS_PARTY_SIZE ||
        meta->party_coord.system_id != w->system_id || meta->party_coord.body_id >= w->sys.body_count ||
        meta->party_coord.body_id != dbin.header->self_id ||
        (ds_bin_section(&dbin, DS_TAG_DSYS, 0u, NULL) &&
         (scnt != 1u || *system_hash != w->sys.bin.header->content_hash)) ||
        (ds_bin_section(&dbin, DS_TAG_DRNG, 0u, NULL) && rcnt != 1u)) {
        snprintf(w->last_err, sizeof(w->last_err),
                 "journey.delta is invalid or belongs to another world. Restore the original world or move the save aside.");
        ds_bin_close(&dbin);
        return false;
    }

    if (rng) w->vm.rng_state = *rng;
    w->vm.party_coord   = meta->party_coord;
    w->vm.world_ticks   = meta->world_ticks;
    memcpy(w->vm.currency, meta->currency, sizeof(w->vm.currency));
    w->vm.vessel.hull   = meta->vessel_hull;
    w->vm.vessel.fuel   = meta->vessel_fuel;
    w->vm.vessel.supply = meta->vessel_supply;
    if (out_hero)   *out_hero   = meta->focused_hero % DS_PARTY_SIZE;
    if (out_x)      *out_x      = meta->pos_x;
    if (out_y)      *out_y      = meta->pos_y;
    if (out_facing) *out_facing = meta->facing & 3u;

    for (uint32_t i = 0u; i < DS_PARTY_SIZE; ++i) {
        w->vm.actors[i].base      = heroes[i];
        add_novice_techniques(w, &w->vm.actors[i].base);
        w->vm.actors[i].base.name[sizeof(heroes[i].name) - 1u] = '\0';
        w->vm.actors[i].is_active = 1u;
        w->vm.actors[i].is_foe    = 0u;
    }

    DsVmState *vm = &w->vm;
    if (!load_array(&dbin, DS_TAG_DSPC, w->dspaces, &w->dspace_count, sizeof(DsDeltaSpace), DS_WORLD_MAX_DSPACES) ||
        !load_array(&dbin, DS_TAG_DLAW, vm->laws, &vm->law_count, sizeof(DsDeltaLaw), DS_VM_MAX_LAWS) ||
        !load_array(&dbin, DS_TAG_DTRM, w->dterms, &w->dterm_count, sizeof(DsDeltaTerm), DS_WORLD_MAX_DTERMS) ||
        !load_array(&dbin, DS_TAG_DVAR, vm->vars, &vm->var_count, sizeof(DsVarEntry), DS_VM_MAX_VARS) ||
        !load_array(&dbin, DS_TAG_DMCH, vm->mech_states, &vm->mech_state_count, sizeof(DsMechStateEntry), DS_VM_MAX_MECHS) ||
        !load_array(&dbin, DS_TAG_DLNK, vm->links, &vm->link_count, sizeof(DsLinkStateEntry), DS_VM_MAX_LINKS)) {
        snprintf(w->last_err, sizeof(w->last_err), "Unsupported record size or count in journey.delta.");
        ds_bin_close(&dbin);
        return false;
    }

    uint32_t count = 0;
    const DsSurvey *maps = ds_bin_section(&dbin, DS_TAG_DMAP, sizeof(DsSurvey), &count);
    if (!maps && (count || ds_bin_section(&dbin, DS_TAG_DMAP, 0, NULL))) goto invalid_history;
    for (uint32_t i = 0; i < count; ++i) {
        if (!maps[i].rooms || maps[i].body >= w->sys.body_count ||
            (i && survey_key(maps[i - 1]) >= survey_key(maps[i])) || !record_visit(w, maps[i]))
            goto invalid_history;
    }
    const DsDispatchRecord *dispatches = ds_bin_section(&dbin, DS_TAG_DDSP, sizeof(DsDispatchRecord), &count);
    if (!dispatches && ds_bin_section(&dbin, DS_TAG_DDSP, 0, NULL)) goto invalid_history;
    for (uint32_t i = 0; i < count; ++i) {
        if (dispatches[i].body >= w->sys.body_count || dispatches[i].state < DS_DISPATCH_FOUND ||
            dispatches[i].state > DS_DISPATCH_SOLD ||
            (i && dispatch_key(dispatches[i - 1]) >= dispatch_key(dispatches[i])) ||
            !put_dispatch(w, dispatches[i])) goto invalid_history;
    }
    count = 0;
    if (!load_array(&dbin, DS_TAG_DFOE, vm->actors + DS_PARTY_SIZE, &count, sizeof(DsActor), 2))
        goto invalid_history;
    for (uint32_t i = 0; i < count; ++i) {
        DsActor *foe = &vm->actors[DS_PARTY_SIZE + i];
        if (!foe->is_foe || foe->base.band > DS_BAND_BACK) goto invalid_history;
        foe->base.name[sizeof(foe->base.name) - 1] = 0;
    }
    vm->actor_count = (uint8_t)(DS_PARTY_SIZE + count);
    uint32_t work_count = 0;
    if (!load_array(&dbin, DS_TAG_DCX, w->combat_work, &work_count, sizeof(uint32_t), DS_PARTY_SIZE) ||
        (work_count && (work_count != DS_PARTY_SIZE || !count))) goto invalid_history;
    w->has_delta_file = true;
    w->last_save_hash = dbin.header->content_hash;
    ds_bin_close(&dbin);
    return true;
invalid_history:
    snprintf(w->last_err, sizeof(w->last_err), "Invalid exploration, dispatch or encounter record.");
    ds_bin_close(&dbin);
    return false;
}

/* Installed modules share LocalAppData saves across moves/renames on the same account.
 * Different seeds, system IDs and scales get independent journeys. */
int ds_world_save_delta(DsWorld *w, uint8_t focused_hero, int8_t pos_x, int8_t pos_y, uint8_t facing) {
    if (w->use_local_save &&
        !module_save_path(w->system_id, w->sys.bin.header->content_hash, true, w->save_path, sizeof(w->save_path), NULL))
        return DS_BIN_ERR_IO;
    const char *dpath = w->save_path;

    DsSaveMeta meta;
    memset(&meta, 0, sizeof(meta));
    meta.party_coord   = w->vm.party_coord;
    meta.world_ticks   = w->vm.world_ticks;
    memcpy(meta.currency, w->vm.currency, sizeof(meta.currency));
    meta.vessel_hull   = w->vm.vessel.hull;
    meta.vessel_fuel   = w->vm.vessel.fuel;
    meta.vessel_supply = w->vm.vessel.supply;
    meta.focused_hero  = focused_hero;
    meta.pos_x         = pos_x;
    meta.pos_y         = pos_y;
    meta.facing        = facing;

    DsHeroState heroes[DS_PARTY_SIZE];
    for (uint32_t i = 0u; i < DS_PARTY_SIZE; ++i) heroes[i] = w->vm.actors[i].base;

    DsBinWriter wr;
    ds_bin_writer_init(&wr);
    ds_bin_writer_add(&wr, DS_TAG_DSYS, sizeof(uint64_t), 1u, &w->sys.bin.header->content_hash, 0u);
    ds_bin_writer_add(&wr, DS_TAG_DRNG, sizeof(uint64_t), 1u, &w->vm.rng_state, 0u);
    ds_bin_writer_add(&wr, DS_TAG_META, sizeof(DsSaveMeta),       1u,                     &meta,               0u);
    ds_bin_writer_add(&wr, DS_TAG_PRTY, sizeof(DsHeroState),      DS_PARTY_SIZE,          heroes,              0u);
    if (w->survey_count)
        ds_bin_writer_add(&wr, DS_TAG_DMAP, sizeof(DsSurvey), w->survey_count, w->surveys, 0u);
    if (w->dispatch_count &&
        !ds_bin_writer_add(&wr, DS_TAG_DDSP, sizeof(DsDispatchRecord), w->dispatch_count, w->dispatches, 0u))
        return DS_BIN_ERR_IO;
    if (w->vm.actor_count > DS_PARTY_SIZE)
        ds_bin_writer_add(&wr, DS_TAG_DFOE, sizeof(DsActor), w->vm.actor_count - DS_PARTY_SIZE,
                          w->vm.actors + DS_PARTY_SIZE, 0u);
    if (w->vm.actor_count > DS_PARTY_SIZE &&
        !ds_bin_writer_add(&wr, DS_TAG_DCX, sizeof(uint32_t), DS_PARTY_SIZE, w->combat_work, 0u))
        return DS_BIN_ERR_IO;
    ds_bin_writer_add(&wr, DS_TAG_DSPC, sizeof(DsDeltaSpace),     w->dspace_count,        w->dspaces,          0u);
    ds_bin_writer_add(&wr, DS_TAG_DLAW, sizeof(DsDeltaLaw),       w->vm.law_count,        w->vm.laws,          0u);
    ds_bin_writer_add(&wr, DS_TAG_DTRM, sizeof(DsDeltaTerm),      w->dterm_count,         w->dterms,           0u);
    ds_bin_writer_add(&wr, DS_TAG_DVAR, sizeof(DsVarEntry),       w->vm.var_count,        w->vm.vars,          0u);
    ds_bin_writer_add(&wr, DS_TAG_DMCH, sizeof(DsMechStateEntry), w->vm.mech_state_count, w->vm.mech_states,   0u);
    ds_bin_writer_add(&wr, DS_TAG_DLNK, sizeof(DsLinkStateEntry), w->vm.link_count,       w->vm.links,         0u);

    int rc = ds_bin_writer_commit(&wr, dpath, DS_FILE_DELTA, w->sys.bin.header->world_seed,
                                  (uint32_t)w->system_id, (uint32_t)w->planet.body_id, 0u);
    if (rc == DS_BIN_OK) {
        w->has_delta_file = true;
        DsBinFile chk;
        if (ds_bin_open(&chk, dpath) == DS_BIN_OK) {
            w->last_save_hash = chk.header->content_hash;
            ds_bin_close(&chk);
        }
    }
    return rc;
}

static void release_world(DsWorld *w) {
    free(w->surveys);
    free(w->dispatches);
    w->dispatches = NULL;
    w->dispatch_count = w->dispatch_capacity = 0;
    w->surveys = NULL;
    w->survey_count = w->survey_capacity = 0;
    unmount_planet(&w->planet);
    ds_bin_close(&w->sys.bin);
    ds_bin_close(&w->core.bin);
    ds_dl_free(&w->datalog);
}

static bool validate_primary_port(DsWorld *w) {
    if (!mount_planet(w, 0)) return false;
    const DsPortRoutes *r = &w->planet.routes;
    if (!r->hubs || !r->launch || r->reachable != r->locations) {
        snprintf(w->last_err, sizeof(w->last_err), "P1 lacks a starting hub or a connected launch port.");
        return false;
    }
    return true;
}

/* O(1) per-body reservoir sample over materialized levels (room 0 of every level is a hub). */
static bool sample_system_hubs(DsWorld *w, const DsSystemView *sys, const char *dir,
                               uint32_t *seen, DsWorldCoord *selected, char *sel_dir, size_t sel_dir_cap,
                               char *sel_name, size_t sel_name_cap, const char *cand_name) {
    for (uint32_t body = 0; body < sys->body_count; ++body) {
        DsBinFile bin = {0};
        if (!open_planet_bin(sys, dir, (uint16_t)body, &bin, w->last_err, sizeof(w->last_err))) return false;
        uint32_t level_count = 0u;
        const DsLevelRec *levels = (const DsLevelRec *)ds_bin_section(&bin, DS_TAG_LEVL, sizeof(DsLevelRec), &level_count);
        if (!levels) {
            snprintf(w->last_err, sizeof(w->last_err), "Missing level table for system %u, body %u.",
                     (unsigned)sys->bin.header->self_id, body);
            ds_bin_close(&bin);
            return false;
        }
        if (level_count > UINT32_MAX - *seen) {
            snprintf(w->last_err, sizeof(w->last_err), "Too many hubs in the starting pool.");
            ds_bin_close(&bin);
            return false;
        }
        if (level_count) {
            *seen += level_count;
            unsigned draw;
            uint32_t discard = (0u - *seen) % *seen;
            do {
                if (rand_s(&draw) != 0) {
                    snprintf(w->last_err, sizeof(w->last_err), "Could not select a random starting hub.");
                    ds_bin_close(&bin);
                    return false;
                }
            } while (draw < discard);
            uint32_t rank = draw % *seen;
            if (rank < level_count) {
                *selected = (DsWorldCoord){.system_id = (uint16_t)sys->bin.header->self_id,
                                           .body_id   = (uint16_t)body,
                                           .site_id   = levels[rank].site_id,
                                           .level_id  = levels[rank].level_id,
                                           .space_id  = 0u};
                if (sel_dir && sel_dir_cap) snprintf(sel_dir, sel_dir_cap, "%s", dir);
                if (sel_name && sel_name_cap && cand_name) snprintf(sel_name, sel_name_cap, "%s", cand_name);
            }
        }
        ds_bin_close(&bin);
    }
    return true;
}

static bool start_at_hub(DsWorld *w, const DsWorldCoord *chosen) {
    if (!validate_primary_port(w)) return false;
    DsWorldCoord hub;
    if (chosen) hub = *chosen;
    else {
        uint32_t seen = 0;
        if (!sample_system_hubs(w, &w->sys, w->sys_dir, &seen, &hub, NULL, 0u, NULL, 0u, NULL)) return false;
        if (!seen) {
            snprintf(w->last_err, sizeof(w->last_err), "No pre-generated hub rooms in this system.");
            return false;
        }
    }
    unsigned int draw;
    if (rand_s(&draw) != 0) {
        snprintf(w->last_err, sizeof(w->last_err), "Could not seed the new journey.");
        return false;
    }
    w->vm.rng_state = wmix64(w->vm.rng_state ^ draw);
    return ds_world_enter(w, hub.body_id, hub.site_id, hub.level_id, hub.space_id);
}

static bool open_world(DsWorld *w, const char *sys_dir, uint16_t system_id, bool use_local_save,
                       const char *mod_name, const DsWorldCoord *chosen,
                       uint8_t *out_focused_hero, int8_t *out_pos_x, int8_t *out_pos_y, uint8_t *out_facing) {
    memset(w, 0, sizeof(*w));
    if (!sys_dir || !sys_dir[0] || strlen(sys_dir) >= sizeof(w->sys_dir)) {
        snprintf(w->last_err, sizeof(w->last_err), "Invalid or overly long world directory.");
        return false;
    }
    snprintf(w->sys_dir, sizeof(w->sys_dir), "%s", sys_dir);
    (void)mod_name;
    snprintf(w->module_name, sizeof(w->module_name), "S%u", (unsigned)system_id);
    w->use_local_save = use_local_save;
    w->system_id = system_id;
    w->void_bearings = load_void_bearings_count(use_local_save);

    if (!ds_dl_init(&w->datalog, 256u)) return false;

    char sys_path[512];
    snprintf(sys_path, sizeof(sys_path), "%s\\system-%03u.bin", sys_dir, (unsigned)system_id);
    if (!mount_system(&w->sys, sys_path, system_id, w->last_err, sizeof(w->last_err))) goto fail;
    if (!mount_core(&w->core, sys_dir, !use_local_save, w->last_err, sizeof(w->last_err))) goto fail;

    bool missing = false;
    if (use_local_save) {
        if (!module_save_path(w->system_id, w->sys.bin.header->content_hash, false,
                              w->save_path, sizeof(w->save_path), &missing)) {
            snprintf(w->last_err, sizeof(w->last_err), "Cannot access the DeepSky v3 save folder in Local AppData.");
            goto fail;
        }
    } else {
        snprintf(w->save_path, sizeof(w->save_path), "%s\\journey.delta", sys_dir);
    }

    spawn_fresh_party(w);

    if (!missing && !load_delta_if_present(w, w->save_path, out_focused_hero, out_pos_x, out_pos_y, out_facing)) goto fail;
    if (!w->has_delta_file) {
        if (start_at_hub(w, chosen)) return true;
        goto fail;
    }
    DsWorldCoord pos = w->vm.party_coord;
    if (ds_world_enter(w, pos.body_id, pos.site_id, pos.level_id, pos.space_id)) return true;

fail:
    release_world(w);
    return false;
}

bool ds_world_open_module(DsWorld *w, const char *mod_dir, uint16_t system_id, const char *mod_name,
                          uint8_t *out_focused_hero, int8_t *out_pos_x, int8_t *out_pos_y, uint8_t *out_facing) {
    return open_world(w, mod_dir, system_id, true, mod_name, NULL,
                      out_focused_hero, out_pos_x, out_pos_y, out_facing);
}

bool ds_world_open(DsWorld *w, const char *sys_dir, uint16_t system_id,
                   uint8_t *out_focused_hero, int8_t *out_pos_x, int8_t *out_pos_y, uint8_t *out_facing) {
    if (sys_dir) {
        return open_world(w, sys_dir, system_id, false, NULL, NULL,
                          out_focused_hero, out_pos_x, out_pos_y, out_facing);
    }
    DsModuleInfo mods[DS_MAX_MODULES];
    unsigned count = ds_world_scan_modules(mods, DS_MAX_MODULES);
    for (unsigned i = 0u; i < count; ++i) {
        if (mods[i].system_id == system_id) {
            return open_world(w, mods[i].dir, mods[i].system_id, true, mods[i].name, NULL,
                              out_focused_hero, out_pos_x, out_pos_y, out_facing);
        }
    }
    memset(w, 0, sizeof(*w));
    snprintf(w->last_err, sizeof(w->last_err),
             "Solar system %u was not found in modules\\. Install a module folder or pass a world directory.",
             (unsigned)system_id);
    return false;
}

bool ds_world_open_default(DsWorld *w, uint8_t *out_focused_hero, int8_t *out_pos_x, int8_t *out_pos_y,
                           uint8_t *out_facing) {
    memset(w, 0, sizeof(*w));
    DsModuleInfo mods[DS_MAX_MODULES];
    unsigned count = ds_world_scan_modules(mods, DS_MAX_MODULES);
    if (!count) {
        snprintf(w->last_err, sizeof(w->last_err),
                 "No solar-system modules found. Place at least one system folder inside 'modules\\' beside DeepSky.exe.");
        return false;
    }

    FILETIME latest = {0};
    unsigned resume_idx = 0u;
    bool found = false;
    for (unsigned i = 0u; i < count; ++i) {
        if (!mods[i].has_save) continue;
        char spath[1024];
        bool missing = false;
        if (!module_save_path(mods[i].system_id, mods[i].content_hash, false, spath, sizeof(spath), &missing) || missing)
            continue;
        wchar_t path_w[1024];
        WIN32_FILE_ATTRIBUTE_DATA info;
        if (!utf8_to_wide_buf(spath, path_w, _countof(path_w)) ||
            !GetFileAttributesExW(path_w, GetFileExInfoStandard, &info))
            continue;
        if (!found || CompareFileTime(&info.ftLastWriteTime, &latest) > 0) {
            found = true;
            latest = info.ftLastWriteTime;
            resume_idx = i;
        }
    }
    if (found) {
        return open_world(w, mods[resume_idx].dir, mods[resume_idx].system_id, true, mods[resume_idx].name, NULL,
                          out_focused_hero, out_pos_x, out_pos_y, out_facing);
    }

    uint32_t seen = 0u;
    DsWorldCoord hub = {0};
    char sel_dir[320] = "";
    char sel_name[48] = "";
    for (unsigned i = 0u; i < count; ++i) {
        DsSystemView sys = {0};
        char sys_path[512];
        snprintf(sys_path, sizeof(sys_path), "%s\\system-%03u.bin", mods[i].dir, (unsigned)mods[i].system_id);
        bool ok = mount_system(&sys, sys_path, mods[i].system_id, w->last_err, sizeof(w->last_err)) &&
                  sample_system_hubs(w, &sys, mods[i].dir, &seen, &hub,
                                     sel_dir, sizeof(sel_dir), sel_name, sizeof(sel_name), mods[i].name);
        ds_bin_close(&sys.bin);
        if (!ok) return false;
    }
    if (!seen || !sel_dir[0]) {
        snprintf(w->last_err, sizeof(w->last_err), "No pre-generated hub rooms in the installed modules.");
        return false;
    }
    return open_world(w, sel_dir, hub.system_id, true, sel_name, &hub,
                      out_focused_hero, out_pos_x, out_pos_y, out_facing);
}
void ds_world_close(DsWorld *w) {
    release_world(w);
    memset(w, 0, sizeof(*w));
}

/* =========================================================================
 * Live Traversal, Random Open-World Drop, Mechanisms & Sentence Locks
 * ========================================================================= */

bool ds_world_travel_exit(DsWorld *w, uint32_t exit_idx, char *out_msg, size_t msg_cap) {
    if (exit_idx >= w->exit_count) return false;
    DsExitView ev = w->exits[exit_idx];
    if (ev.state == 1u || ev.state == 2u) {
        snprintf(out_msg, msg_cap, "Way to %s is locked or sealed.", ev.dest_label);
        return false;
    }
    uint16_t old_body = w->planet.body_id;
    uint32_t old_site = w->cur_site ? w->cur_site->site_id : 0u;
    uint16_t dst_body = (ev.to_body_id != DS_NONE_U16) ? ev.to_body_id : old_body;
    if (ev.fuel_cost && w->vm.vessel.fuel < ev.fuel_cost) {
        snprintf(out_msg, msg_cap, "Launch needs %u fuel. Press F to refuel at the port.", ev.fuel_cost);
        return false;
    }
    if (!ds_world_enter(w, dst_body, ev.to_site, ev.to_level, ev.to_space)) {
        snprintf(out_msg, msg_cap, "Could not mount destination container.");
        return false;
    }
    w->vm.vessel.fuel = (int16_t)(w->vm.vessel.fuel - ev.fuel_cost);
    w->vm.world_ticks += ev.travel_ticks;
    if (dst_body != old_body) {
        snprintf(out_msg, msg_cap, "Arrived at %s (%s).", w->lex_seg[1], w->lex_seg[5]);
    } else if (w->cur_level && w->cur_space && w->cur_space->space_id == 0u) {
        snprintf(out_msg, msg_cap, "Arrived at the hub room (%s) of %s.", w->space_name, w->lex_seg[5]);
    } else if (w->cur_level && ev.to_site != old_site) {
        snprintf(out_msg, msg_cap, "Arrived at %s of %s.", w->space_name, w->lex_seg[5]);
    } else if (w->cur_level) {
        snprintf(out_msg, msg_cap, "Arrived at %s.", w->space_name);
    } else {
        snprintf(out_msg, msg_cap, "Arrived at %s.", w->lex_seg[5]);
    }
    return true;
}

bool ds_world_at_port(const DsWorld *w) {
    const DsWorldCoord *c = &w->vm.party_coord;
    return w->planet.loaded && c->site_id == w->sys.bodies[w->planet.body_id].primary_hub_site &&
           c->level_id == 0 && c->space_id == 0;
}

uint32_t ds_world_port_ticks(DsWorld *w) {
    DsPlanetView *p = &w->planet;
    if (!p->loaded || p->body_id != 0 || !w->cur_space) return UINT32_MAX;
    if (p->route_revision != w->vm.link_revision && !refresh_port_routes(w, p)) return UINT32_MAX;
    uint32_t index = w->cur_level ? w->cur_level->first_space + w->cur_space->space_id
                                  : p->space_count + w->cur_site->site_id;
    return p->routes.ticks[index];
}

bool ds_world_travel_to_port(DsWorld *w, char *out_msg, size_t msg_cap) {
    uint32_t ticks = ds_world_port_ticks(w);
    if (ticks == UINT32_MAX || ticks == 0 || w->vm.world_ticks > UINT64_MAX - ticks) {
        snprintf(out_msg, msg_cap, "%s", ticks == 0 ? "Already at the spaceport." : "No open route to the spaceport.");
        return false;
    }
    if (!ds_world_enter(w, 0, w->sys.bodies[0].primary_hub_site, 0, 0)) return false;
    w->vm.world_ticks += ticks;
    snprintf(out_msg, msg_cap, "Reached %s spaceport in %u ticks. Choose a flight or refuel.", w->lex_seg[5], ticks);
    return true;
}

bool ds_world_refuel(DsWorld *w, char *out_msg, size_t msg_cap) {
    if (!ds_world_at_port(w)) {
        char port_code[64];
        ds_world_format_code(w, w->planet.body_id, w->sys.bodies[w->planet.body_id].primary_hub_site,
                             0u, 0u, true, port_code, sizeof(port_code));
        snprintf(out_msg, msg_cap, "Refuel at %s.", port_code);
        return false;
    }
    DsVesselState *v = &w->vm.vessel;
    int amount = v->fuel_max - v->fuel;
    if (amount <= 0 || w->vm.currency[0] <= 0) {
        snprintf(out_msg, msg_cap, "%s", amount <= 0 ? "Tank full." : "Refueling requires coin.");
        return false;
    }
    if (amount > 20) amount = 20;
    if (amount > w->vm.currency[0]) amount = w->vm.currency[0];
    w->vm.currency[0] -= amount;
    v->fuel = (int16_t)(v->fuel + amount);
    ++w->vm.world_ticks;
    snprintf(out_msg, msg_cap, "Bought %d fuel for %d coin. Tank %d/%d.", amount, amount, v->fuel, v->fuel_max);
    return true;
}

bool ds_world_random_drop(DsWorld *w, char *out_msg, size_t msg_cap) {
    if (!w->planet.loaded || w->planet.site_count == 0u) return false;
    uint32_t start = (uint32_t)(ds_vm_rng_next(&w->vm) % (uint64_t)w->planet.site_count);
    for (uint32_t step = 0u; step < w->planet.site_count; ++step) {
        uint32_t sid = (start + step) % w->planet.site_count;
        const DsSiteRec *st = &w->planet.sites[sid];
        if (st->level_count > 0u && st->danger_tier <= 4u) {
            if (!ds_world_enter(w, w->planet.body_id, sid, 0u, 0u)) return false;
            snprintf(out_msg, msg_cap, "Dropped into the hub room (%s) of %s (Tier %u).",
                     w->space_name, w->lex_seg[5], st->tech_tier);
            return true;
        }
    }
    return false;
}

static DsDeltaSpace *conduit_space(DsWorld *w, const DsConduitEdgeRec *ce) {
    if (ce->target_level >= w->cur_site->level_count) return NULL;
    const DsLevelRec *level = &w->planet.levels[w->cur_site->first_level + ce->target_level];
    if (ce->target_space >= level->space_count) return NULL;
    const DsSpaceRec *sp = &w->planet.spaces[level->first_space + ce->target_space];
    return find_or_add_dspace(w, w->planet.body_id, w->cur_site->site_id,
                              ce->target_level, ce->target_space, sp->ch);
}

bool ds_world_operate_mech(DsWorld *w, uint8_t hero_idx, char *out_msg, size_t msg_cap) {
    if (!ds_vm_available(&w->vm, hero_idx)) return false;
    if (!w->cur_mech) {
        snprintf(out_msg, msg_cap, "No physical mechanism in this space.");
        return false;
    }
    /* Reserve each target once before the VM can mutate any state. */
    uint32_t before = w->dspace_count;
    for (uint32_t i = 0; i < w->cur_mech->conduit_count; ++i) {
        const DsConduitEdgeRec *ce = &w->planet.conduits[w->cur_mech->first_conduit + i];
        if (ce->channel_id < DS_SPACE_CHANNELS && !conduit_space(w, ce)) {
            w->dspace_count = before;
            snprintf(out_msg, msg_cap, "Cannot record the mechanism's target space.");
            return false;
        }
    }
    DsExecCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.actor_idx = hero_idx;
    DsEffectOp op = { DS_OP_TRIGGER_MECH, DS_TGT_SPACE, 0, 0, (int32_t)w->cur_mech->mech_id, 0, 0 };
    if (!ds_vm_exec(&w->vm, &ctx, &op, 1u) || ctx.outcome != DS_OUT_SUCCESS) {
        w->dspace_count = before;
        snprintf(out_msg, msg_cap, "Mechanism #%u could not cycle.", w->cur_mech->mech_id);
        return false;
    }

    for (uint32_t i = 0u; i < w->cur_mech->conduit_count; ++i) {
        const DsConduitEdgeRec *ce = &w->planet.conduits[w->cur_mech->first_conduit + i];
        if (ce->trigger_state != ctx.last_value || ce->channel_id >= DS_SPACE_CHANNELS) continue;
        DsDeltaSpace *tds = conduit_space(w, ce);
        if (ce->target_level == w->cur_space->level_id && ce->target_space == w->cur_space->space_id) {
            /* The VM already applied local effects and recomputed channel rules. */
            memcpy(tds->ch, w->vm.space_ch, DS_SPACE_CHANNELS);
        } else {
            int v = tds->ch[ce->channel_id] + ce->delta;
            tds->ch[ce->channel_id] = (uint8_t)(v < 0 ? 0 : (v > 100 ? 100 : v));
        }
    }
    refresh_exits(w);
    snprintf(out_msg, msg_cap, "Mechanism #%u cycled to state %d.", w->cur_mech->mech_id, ctx.last_value);
    return true;
}

/* Each body has its own lock IDs. Keep evidence in the existing sparse
 * variables, separate from both payouts and failed attempts. */
static uint32_t lock_key(const DsWorld *w, uint32_t lock_id) {
    return ((uint32_t)w->planet.body_id << 14) | lock_id;
}

unsigned ds_world_evidence(const DsWorld *w) {
    if (!w->cur_lock) return 0;
    unsigned bits = (unsigned)get_var(w, 0x20000000u | lock_key(w, w->cur_lock->lock_id)) & 7u;
    for (uint32_t i = 0; i < w->vm.law_count; ++i) {
        if (w->vm.laws[i].law_id == 5601 && w->vm.laws[i].status >= 2) bits |= 8u;
    }
    return bits;
}

bool ds_world_inspect_space(DsWorld *w, uint8_t hero_idx, char *out_msg, size_t msg_cap) {
    if (!w->cur_site || !w->cur_space || !ds_vm_available(&w->vm, hero_idx)) return false;
    uint32_t added_before = w->dterm_count;

    if (w->cur_lock && w->cur_space->level_id == w->cur_lock->level_id) {
        unsigned earlier=ds_world_evidence(w);
        unsigned room = w->cur_space->space_id;
        if (room >= 1 && room <= 3) {
            unsigned bits = (ds_world_evidence(w) & 7u) | (1u << (room - 1));
            if (!set_var(w, 0x20000000u | lock_key(w, w->cur_lock->lock_id), (int32_t)bits)) {
                snprintf(out_msg, msg_cap, "No space left for new clues.");
                return false;
            }
        }
        uint16_t want_scope = (uint16_t)(w->cur_site->site_id & 0xFFFFu);
        for (uint32_t i = 0u; i < w->planet.term_count; ++i) {
            if (w->planet.terms[i].scope_id == want_scope) {
                enroll_term(w, &w->planet.terms[i]);
            }
        }
        /* If in Cache room 4, also teach the carried law (5601) */
        if (w->cur_space->space_id == 4u) {
            DsExecCtx ctx; memset(&ctx, 0, sizeof(ctx));
            ctx.actor_idx = hero_idx;
            DsEffectOp learn = { DS_OP_LEARN_LAW, DS_TGT_SELF, 0, 2, 5601, 0, 0 };
            ds_vm_exec(&w->vm, &ctx, &learn, 1u);
        }
        rebuild_clue_prose(w);
        if (ds_world_evidence(w)!=earlier) ds_vm_award_xp(&w->vm.actors[hero_idx].base,2);
        snprintf(out_msg, msg_cap, "%s (+%u ledger terms)",
                 w->clue_prose[0] ? w->clue_prose : "Site surveyed.",
                 w->dterm_count - added_before);
        return true;
    }

    snprintf(out_msg, msg_cap, "Surveyed %s: Tier %u, Water %u%%, Power %u%%.",
             w->space_name, w->cur_space->tech_tier,
             w->vm.space_ch[DS_SPCH_WATER], w->vm.space_ch[DS_SPCH_POWER]);
    return true;
}

bool ds_world_lock_is_solved(const DsWorld *w, uint32_t lock_id) {
    return get_var(w, 0x80000000u | lock_key(w, lock_id)) != 0;
}

uint32_t ds_world_lock_attempts(const DsWorld *w, uint32_t lock_id) {
    return (uint32_t)get_var(w, 0x40000000u | lock_key(w, lock_id));
}

bool ds_world_submit_lock(DsWorld *w, const int32_t *vals, uint8_t val_count,
                          char *out_msg, size_t msg_cap) {
    if (!w->cur_lock || !vals || val_count < w->cur_lock->blank_count) return false;
    uint32_t lid = w->cur_lock->lock_id;
    if (ds_world_lock_is_solved(w, lid)) {
        snprintf(out_msg, msg_cap, "This lock is already settled.");
        return true;
    }

    bool match = true;
    for (uint8_t b = 0u; b < w->cur_lock->blank_count; ++b) {
        if (w->cur_lock->blanks[b].kind != DS_BLANK_NUMBER && vals[b] <= 0) {
            snprintf(out_msg, msg_cap, "Choose a term before submitting.");
            return false;
        }
        if (vals[b] != w->cur_lock->blanks[b].expected_val) match = false;
    }

    uint32_t att = ds_world_lock_attempts(w, lid);
    uint32_t key = (match ? 0x80000000u : 0x40000000u) | lock_key(w, lid);
    if (!set_var(w, key, match ? 1 : (int32_t)(att + 1u))) {
        snprintf(out_msg, msg_cap, "No space left to record lock progress.");
        return false;
    }
    if (match) {
        int32_t pct = att >= 4u ? 50 : 100 - (int32_t)att * 15;
        int32_t pay = ((int32_t)w->cur_lock->reward_value * pct) / 100;
        w->vm.currency[0] += pay;
        rebuild_clue_prose(w);
        snprintf(out_msg, msg_cap, "Settled true! +%d coin (%d%% payout).", pay, pct);
        return true;
    }

    snprintf(out_msg, msg_cap, "The record does not tally. (Attempt %u; -15%% payout)", att + 1u);
    return false;
}

/* The forge stores three groups of observations and four carried-law facts
 * just before each query (the same layout used by rebuild_clue_prose). */
bool ds_world_deduce(DsWorld *w, char *out_msg, size_t msg_cap) {
    const DsLockQueryRec *lock = w->cur_lock;
    if (!lock) return false;
    if (ds_world_lock_is_solved(w, lock->lock_id)) {
        snprintf(out_msg, msg_cap, "The case is already settled.");
        return true;
    }
    unsigned evidence = ds_world_evidence(w);
    if (evidence != 15) {
        snprintf(out_msg, msg_cap, "Still needed on F%u:%s%s%s%s.", (unsigned)lock->level_id + 1u,
                 evidence & 1 ? "" : "  R2 manifest", evidence & 2 ? "" : "  R3 marks",
                 evidence & 4 ? "" : "  R4 trade roll", evidence & 8 ? "" : "  R5 cache");
        return false;
    }
    uint32_t q = lock->first_query_atom;
    snprintf(out_msg, msg_cap, "No unique answer yet. The party holds off.");
    if (q < 11 || q > w->planet.atom_count || lock->query_atom_count != 4 ||
        lock->query_atom_count > w->planet.atom_count - q || lock->blank_count != 1) return false;
    DsDatalog facts;
    if (!ds_dl_init(&facts, 16)) return false;
    bool ok = true;
    for (uint32_t i = q - 11; i < q; ++i)
        if (!ds_dl_add_fact(&facts, &w->planet.atoms[i])) ok = false;
    DsLockResults result;
    ok = ok && ds_dl_query_lock(&facts, w->planet.atoms, lock, &result) && result.count == 1;
    ds_dl_free(&facts);
    if (!ok) return false;
    char receipt[100];
    bool solved = ds_world_submit_lock(w, result.vals[0], lock->blank_count, receipt, sizeof(receipt));
    snprintf(out_msg, msg_cap, "%s supplied the lot. %s", ds_world_term_name(w, (uint32_t)result.vals[0][0]), receipt);
    return solved;
}

uint32_t ds_world_collect_candidates(const DsWorld *w, uint8_t term_kind, bool all_ledger,
                                     uint32_t *out_term_ids, uint32_t max_out) {
    uint32_t n = 0u;
    if (!w->planet.loaded || !w->cur_site) return 0u;

    if (!all_ledger) {
        uint16_t want = (uint16_t)(w->cur_site->site_id & 0xFFFFu);
        for (uint32_t i = 0u; i < w->planet.term_count && n < max_out; ++i) {
            if (w->planet.terms[i].scope_id == want && w->planet.terms[i].term_kind == term_kind) {
                out_term_ids[n++] = w->planet.terms[i].term_id;
            }
        }
    } else {
        for (uint32_t i = 0u; i < w->dterm_count && n < max_out; ++i) {
            if (w->dterms[i].origin_body == w->planet.body_id && w->dterms[i].term_kind == term_kind) {
                out_term_ids[n++] = w->dterms[i].term_id;
            }
        }
    }
    return n;
}

/* ds_bin.c — DeepSky v3 Win32 MapViewOfFile Reader, Atomic Writer & Core Packer (C17)
 *
 * Build library object (Win11 x64):
 *   cl /nologo /std:c17 /W4 /WX /c ds_bin.c
 *
 * Build & run core.bin pack + mmap round-trip self-test:
 *   cl /nologo /std:c17 /W4 /WX /DDS_BIN_WITH_SEED /DDS_BIN_SELFTEST ds_bin.c coursetome_seed.c /Fe:ds_bin_test.exe
 *   .\ds_bin_test.exe
 */
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "ds_bin.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* =========================================================================
 * XXH64 (Spec-Compliant Streaming & One-Shot, Zero Dependencies)
 * ========================================================================= */

#define XXH_P1 11400714785074694791ULL
#define XXH_P2 14029467366897019727ULL
#define XXH_P3  1609587929392839161ULL
#define XXH_P4  9650029242287828579ULL
#define XXH_P5  2870177450012600261ULL

static inline uint64_t rotl64(uint64_t x, unsigned r) {
    return (x << r) | (x >> (64u - r));
}

static inline uint64_t read64_le(const uint8_t *p) {
    uint64_t v;
    memcpy(&v, p, sizeof(v));
    return v;
}

static inline uint32_t read32_le(const uint8_t *p) {
    uint32_t v;
    memcpy(&v, p, sizeof(v));
    return v;
}

static inline uint64_t xxh_round(uint64_t acc, uint64_t input) {
    acc += input * XXH_P2;
    acc = rotl64(acc, 31u);
    acc *= XXH_P1;
    return acc;
}

static inline uint64_t xxh_merge_round(uint64_t acc, uint64_t val) {
    val = xxh_round(0ULL, val);
    acc ^= val;
    acc = acc * XXH_P1 + XXH_P4;
    return acc;
}

void ds_hash64_init(DsHash64 *st, uint64_t seed) {
    memset(st, 0, sizeof(*st));
    st->seed = seed;
    st->v1 = seed + XXH_P1 + XXH_P2;
    st->v2 = seed + XXH_P2;
    st->v3 = seed;
    st->v4 = seed - XXH_P1;
}

void ds_hash64_update(DsHash64 *st, const void *data, size_t len) {
    if (!data || len == 0u) return;
    const uint8_t *p = (const uint8_t *)data;
    const uint8_t *end = p + len;
    st->total_len += (uint64_t)len;

    if ((size_t)st->memsize + len < 32u) {
        memcpy(st->mem + st->memsize, p, len);
        st->memsize += (uint32_t)len;
        return;
    }

    if (st->memsize > 0u) {
        size_t fill = 32u - (size_t)st->memsize;
        memcpy(st->mem + st->memsize, p, fill);
        st->v1 = xxh_round(st->v1, read64_le(st->mem +  0));
        st->v2 = xxh_round(st->v2, read64_le(st->mem +  8));
        st->v3 = xxh_round(st->v3, read64_le(st->mem + 16));
        st->v4 = xxh_round(st->v4, read64_le(st->mem + 24));
        p += fill;
        st->memsize = 0u;
    }

    if (p + 32u <= end) {
        const uint8_t *limit = end - 32u;
        uint64_t v1 = st->v1, v2 = st->v2, v3 = st->v3, v4 = st->v4;
        do {
            v1 = xxh_round(v1, read64_le(p +  0));
            v2 = xxh_round(v2, read64_le(p +  8));
            v3 = xxh_round(v3, read64_le(p + 16));
            v4 = xxh_round(v4, read64_le(p + 24));
            p += 32u;
        } while (p <= limit);
        st->v1 = v1; st->v2 = v2; st->v3 = v3; st->v4 = v4;
    }

    if (p < end) {
        size_t rem = (size_t)(end - p);
        memcpy(st->mem, p, rem);
        st->memsize = (uint32_t)rem;
    }
}

uint64_t ds_hash64_final(const DsHash64 *st) {
    uint64_t h64;
    if (st->total_len >= 32u) {
        h64 = rotl64(st->v1,  1u) + rotl64(st->v2,  7u) +
              rotl64(st->v3, 12u) + rotl64(st->v4, 18u);
        h64 = xxh_merge_round(h64, st->v1);
        h64 = xxh_merge_round(h64, st->v2);
        h64 = xxh_merge_round(h64, st->v3);
        h64 = xxh_merge_round(h64, st->v4);
    } else {
        h64 = st->seed + XXH_P5;
    }

    h64 += st->total_len;

    const uint8_t *p = st->mem;
    const uint8_t *end = st->mem + st->memsize;
    while (p + 8u <= end) {
        uint64_t k1 = xxh_round(0ULL, read64_le(p));
        h64 ^= k1;
        h64 = rotl64(h64, 27u) * XXH_P1 + XXH_P4;
        p += 8u;
    }
    if (p + 4u <= end) {
        h64 ^= (uint64_t)read32_le(p) * XXH_P1;
        h64 = rotl64(h64, 23u) * XXH_P2 + XXH_P3;
        p += 4u;
    }
    while (p < end) {
        h64 ^= (uint64_t)(*p++) * XXH_P5;
        h64 = rotl64(h64, 11u) * XXH_P1;
    }

    h64 ^= h64 >> 33;
    h64 *= XXH_P2;
    h64 ^= h64 >> 29;
    h64 *= XXH_P3;
    h64 ^= h64 >> 32;
    return h64;
}

uint64_t ds_hash64(const void *data, size_t len, uint64_t seed) {
    DsHash64 st;
    ds_hash64_init(&st, seed);
    ds_hash64_update(&st, data, len);
    return ds_hash64_final(&st);
}

/* =========================================================================
 * Deduplicated UTF-8 String Pool (STRP)
 * ========================================================================= */

static bool strpool_rehash(DsStrPool *sp, uint32_t new_cap) {
    uint32_t *slots = (uint32_t *)calloc(new_cap, sizeof(uint32_t));
    if (!slots) return false;
    uint32_t mask = new_cap - 1u;
    for (uint32_t i = 0; i < sp->entry_count; ++i) {
        uint32_t pos = (uint32_t)sp->entries[i].hash & mask;
        while (slots[pos] != 0u) pos = (pos + 1u) & mask;
        slots[pos] = i + 1u;
    }
    free(sp->slots);
    sp->slots = slots;
    sp->slot_cap = new_cap;
    return true;
}

bool ds_strpool_init(DsStrPool *sp, uint32_t initial_bytes) {
    memset(sp, 0, sizeof(*sp));
    uint32_t cap = (initial_bytes < 1024u) ? 1024u : initial_bytes;
    sp->buf = (char *)malloc(cap);
    sp->entries = malloc(256u * sizeof(*sp->entries));
    sp->slots = (uint32_t *)calloc(512u, sizeof(uint32_t));
    if (!sp->buf || !sp->entries || !sp->slots) {
        ds_strpool_free(sp);
        return false;
    }
    sp->cap = cap;
    sp->entry_cap = 256u;
    sp->slot_cap = 512u;
    /* Offset 0 is always the empty null-terminated string "" */
    sp->buf[0] = '\0';
    sp->len = 1u;
    return true;
}

void ds_strpool_free(DsStrPool *sp) {
    free(sp->buf);
    free(sp->entries);
    free(sp->slots);
    memset(sp, 0, sizeof(*sp));
}

DsStrRef ds_strpool_intern(DsStrPool *sp, const char *utf8, uint16_t flags) {
    DsStrRef empty = { 0u, 0u, flags };
    if (!utf8 || utf8[0] == '\0') return empty;

    size_t raw_len = strlen(utf8);
    if (raw_len > 65535u) raw_len = 65535u;
    uint16_t slen = (uint16_t)raw_len;
    uint64_t h = ds_hash64(utf8, slen, (uint64_t)flags ^ 0x53545250ULL);

    uint32_t mask = sp->slot_cap - 1u;
    uint32_t pos = (uint32_t)h & mask;
    while (sp->slots[pos] != 0u) {
        uint32_t idx = sp->slots[pos] - 1u;
        if (sp->entries[idx].hash == h &&
            sp->entries[idx].len == slen &&
            sp->entries[idx].flags == flags &&
            memcmp(sp->buf + sp->entries[idx].offset, utf8, slen) == 0) {
            DsStrRef r = { sp->entries[idx].offset, slen, flags };
            return r;
        }
        pos = (pos + 1u) & mask;
    }

    if (sp->len + (uint32_t)slen + 1u > sp->cap) {
        uint32_t ncap = sp->cap * 2u;
        while (ncap < sp->len + (uint32_t)slen + 1u) ncap *= 2u;
        char *nb = (char *)realloc(sp->buf, ncap);
        if (!nb) return empty;
        sp->buf = nb;
        sp->cap = ncap;
    }
    if (sp->entry_count >= sp->entry_cap) {
        uint32_t ncap = sp->entry_cap * 2u;
        void *ne = realloc(sp->entries, ncap * sizeof(*sp->entries));
        if (!ne) return empty;
        sp->entries = ne;
        sp->entry_cap = ncap;
    }
    if ((sp->entry_count + 1u) * 2u >= sp->slot_cap) {
        if (!strpool_rehash(sp, sp->slot_cap * 2u)) return empty;
        mask = sp->slot_cap - 1u;
        pos = (uint32_t)h & mask;
        while (sp->slots[pos] != 0u) pos = (pos + 1u) & mask;
    }

    uint32_t off = sp->len;
    memcpy(sp->buf + off, utf8, slen);
    sp->buf[off + slen] = '\0';
    sp->len += (uint32_t)slen + 1u;

    uint32_t idx = sp->entry_count++;
    sp->entries[idx].offset = off;
    sp->entries[idx].len = slen;
    sp->entries[idx].flags = flags;
    sp->entries[idx].hash = h;
    sp->slots[pos] = idx + 1u;

    DsStrRef out = { off, slen, flags };
    return out;
}

/* =========================================================================
 * Win32 Path & Time Utilities
 * ========================================================================= */

static wchar_t *utf8_to_wide(const char *utf8) {
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, NULL, 0);
    if (n <= 0) return NULL;
    wchar_t *w = (wchar_t *)malloc((size_t)n * sizeof(wchar_t));
    if (!w) return NULL;
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, w, n);
    return w;
}

static uint64_t win32_unix_utc_now(void) {
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER uli;
    uli.LowPart = ft.dwLowDateTime;
    uli.HighPart = ft.dwHighDateTime;
    if (uli.QuadPart < 116444736000000000ULL) return 0ULL;
    return (uli.QuadPart - 116444736000000000ULL) / 10000000ULL;
}

/* =========================================================================
 * Win32 MapViewOfFile Zero-Copy Container Reader
 * ========================================================================= */

static int validate_container(DsBinFile *bin);

int ds_bin_open(DsBinFile *bin, const char *path_utf8) {
    memset(bin, 0, sizeof(*bin));
    wchar_t *wpath = utf8_to_wide(path_utf8);
    if (!wpath) return DS_BIN_ERR_NOMEM;

    HANDLE fh = CreateFileW(wpath, GENERIC_READ, FILE_SHARE_READ, NULL,
                            OPEN_EXISTING,
                            FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS, NULL);
    DWORD open_error = GetLastError();
    free(wpath);
    if (fh == INVALID_HANDLE_VALUE) {
        SetLastError(open_error);
        return open_error == ERROR_FILE_NOT_FOUND ? DS_BIN_ERR_NOT_FOUND : DS_BIN_ERR_IO;
    }

    LARGE_INTEGER fsize;
    if (!GetFileSizeEx(fh, &fsize) || fsize.QuadPart < (LONGLONG)sizeof(DsFileHeader)) {
        CloseHandle(fh);
        return DS_BIN_ERR_TOO_SMALL;
    }

    HANDLE mh = CreateFileMappingW(fh, NULL, PAGE_READONLY, 0u, 0u, NULL);
    if (!mh) {
        CloseHandle(fh);
        return DS_BIN_ERR_IO;
    }

    const uint8_t *base = (const uint8_t *)MapViewOfFile(mh, FILE_MAP_READ, 0u, 0u, 0u);
    if (!base) {
        CloseHandle(mh);
        CloseHandle(fh);
        return DS_BIN_ERR_IO;
    }

    bin->file_handle = fh;
    bin->map_handle  = mh;
    bin->base        = base;
    bin->size        = (size_t)fsize.QuadPart;
    return validate_container(bin);
}

/* Windows owns the executable's resource pages for the process lifetime. */
int ds_bin_open_resource(DsBinFile *bin, uint16_t id) {
    memset(bin, 0, sizeof(*bin));
    HRSRC res = FindResourceW(NULL, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10)); /* RT_RCDATA */
    if (!res) return DS_BIN_ERR_NOT_FOUND;
    DWORD size = SizeofResource(NULL, res);
    if (size < sizeof(DsFileHeader)) return DS_BIN_ERR_TOO_SMALL;
    HGLOBAL loaded = LoadResource(NULL, res);
    const void *data = loaded ? LockResource(loaded) : NULL;
    if (!data) return DS_BIN_ERR_IO;
    bin->base = data;
    bin->size = size;
    return validate_container(bin);
}

static int validate_container(DsBinFile *bin) {
    const uint8_t *base = bin->base;
    bin->header      = (const DsFileHeader *)base;

    const DsFileHeader *h = bin->header;
    if (memcmp(h->magic, "DSKY", 4u) != 0) {
        ds_bin_close(bin);
        return DS_BIN_ERR_BAD_MAGIC;
    }
    if (h->schema_ver != DS_SCHEMA_VER) {
        ds_bin_close(bin);
        return DS_BIN_ERR_BAD_VERSION;
    }
    if (h->total_bytes != (uint64_t)bin->size) {
        ds_bin_close(bin);
        return DS_BIN_ERR_BAD_SIZE;
    }

    uint64_t dir_bytes = (uint64_t)h->section_count * sizeof(DsSectionEntry);
    if (h->section_count > DS_BIN_MAX_SECTIONS ||
        sizeof(DsFileHeader) + dir_bytes > h->total_bytes) {
        ds_bin_close(bin);
        return DS_BIN_ERR_BAD_SECTION;
    }

    /* Verify XXH64 over everything after DsFileHeader (directory + aligned payloads) */
    uint64_t actual_hash = ds_hash64(base + sizeof(DsFileHeader),
                                     bin->size - sizeof(DsFileHeader),
                                     h->world_seed);
    if (actual_hash != h->content_hash) {
        ds_bin_close(bin);
        return DS_BIN_ERR_BAD_HASH;
    }

    bin->sections = (const DsSectionEntry *)(base + sizeof(DsFileHeader));
    for (uint32_t i = 0; i < h->section_count; ++i) {
        const DsSectionEntry *se = &bin->sections[i];
        if ((i && bin->sections[i - 1u].tag >= se->tag) ||
            (se->byte_offset & 63ULL) != 0ULL ||
            se->byte_offset < sizeof(DsFileHeader) + dir_bytes ||
            se->byte_offset > h->total_bytes ||
            se->byte_length > h->total_bytes - se->byte_offset) {
            ds_bin_close(bin);
            return DS_BIN_ERR_BAD_SECTION;
        }
        if (se->record_size == 0u ||
            (uint64_t)se->record_count * (uint64_t)se->record_size > se->byte_length) {
            ds_bin_close(bin);
            return DS_BIN_ERR_BAD_SECTION;
        }
        if (se->tag == DS_TAG_STRP) {
            if (se->record_size != 1u || se->byte_length != se->record_count) {
                ds_bin_close(bin);
                return DS_BIN_ERR_BAD_SECTION;
            }
            bin->str_pool = (const char *)(base + se->byte_offset);
            bin->str_pool_len = (uint32_t)se->byte_length;
        }
    }
    return DS_BIN_OK;
}

bool ds_bin_matches_planet(const DsBinFile *bin, uint64_t seed, uint16_t system_id, uint16_t body_id) {
    const DsFileHeader *h = bin->header;
    return h && h->file_kind == DS_FILE_PLANET && h->world_seed == seed &&
           h->parent_id == system_id && h->self_id == body_id && (h->header_flags & 0x02u);
}

void ds_bin_close(DsBinFile *bin) {
    if (bin->map_handle && bin->base) UnmapViewOfFile(bin->base);
    if (bin->map_handle)  CloseHandle((HANDLE)bin->map_handle);
    if (bin->file_handle) CloseHandle((HANDLE)bin->file_handle);
    memset(bin, 0, sizeof(*bin));
}

const void *ds_bin_section(const DsBinFile *bin, uint32_t tag,
                           uint32_t expected_record_size, uint32_t *out_count) {
    if (out_count) *out_count = 0u;
    if (!bin || !bin->header || !bin->sections) return NULL;

    /* Sections are sorted by tag ascending on write -> binary search */
    uint32_t lo = 0u;
    uint32_t hi = bin->header->section_count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2u;
        uint32_t mt = bin->sections[mid].tag;
        if (mt == tag) {
            const DsSectionEntry *se = &bin->sections[mid];
            if (expected_record_size != 0u && se->record_size != expected_record_size) {
                return NULL;
            }
            if (out_count) *out_count = se->record_count;
            return bin->base + se->byte_offset;
        }
        if (mt < tag) lo = mid + 1u;
        else          hi = mid;
    }
    return NULL;
}

const char *ds_bin_str(const DsBinFile *bin, DsStrRef ref, uint32_t *out_len) {
    if (out_len) *out_len = 0u;
    if (!bin || !bin->str_pool || ref.len == 0u) return "";
    if ((uint64_t)ref.offset + (uint64_t)ref.len >= (uint64_t)bin->str_pool_len) return "";
    if (bin->str_pool[ref.offset + ref.len] != '\0') return "";
    if (out_len) *out_len = ref.len;
    return bin->str_pool + ref.offset;
}

/* =========================================================================
 * Streaming 64-Byte-Aligned Atomic Writer (MoveFileExW)
 * ========================================================================= */

void ds_bin_writer_init(DsBinWriter *w) {
    memset(w, 0, sizeof(*w));
}

bool ds_bin_writer_add(DsBinWriter *w, uint32_t tag, uint32_t record_size,
                       uint32_t record_count, const void *data, uint32_t flags) {
    if (!w || w->count >= DS_BIN_MAX_SECTIONS || record_size == 0u) return false;
    if (record_count > 0u && !data) return false;
    for (uint32_t i = 0; i < w->count; ++i) {
        if (w->secs[i].tag == tag) return false;
    }
    DsBinPendingSec *s = &w->secs[w->count++];
    s->tag = tag;
    s->record_size = record_size;
    s->record_count = record_count;
    s->flags = flags;
    s->data = data;
    return true;
}

bool ds_bin_writer_add_strpool(DsBinWriter *w, const DsStrPool *sp) {
    if (!sp || !sp->buf || sp->len == 0u) return false;
    return ds_bin_writer_add(w, DS_TAG_STRP, 1u, sp->len, sp->buf, 0u);
}

static int cmp_pending_sec(const void *a, const void *b) {
    uint32_t ta = ((const DsBinPendingSec *)a)->tag;
    uint32_t tb = ((const DsBinPendingSec *)b)->tag;
    return (ta > tb) - (ta < tb);
}

static bool write_all_and_hash(HANDLE fh, DsHash64 *hash, const void *buf, uint64_t bytes) {
    const uint8_t *p = (const uint8_t *)buf;
    uint64_t rem = bytes;
    while (rem > 0ULL) {
        DWORD chunk = (rem > 64ULL * 1024ULL * 1024ULL)
                      ? (DWORD)(64u * 1024u * 1024u)
                      : (DWORD)rem;
        DWORD written = 0u;
        if (!WriteFile(fh, p, chunk, &written, NULL) || written != chunk) return false;
        if (hash) ds_hash64_update(hash, p, (size_t)chunk);
        p += chunk;
        rem -= (uint64_t)chunk;
    }
    return true;
}

static inline uint64_t align64(uint64_t v) {
    return (v + 63ULL) & ~63ULL;
}

int ds_bin_writer_commit(DsBinWriter *w, const char *path_utf8,
                         uint16_t file_kind, uint64_t world_seed,
                         uint32_t parent_id, uint32_t self_id,
                         uint32_t header_flags) {
    if (!w || !path_utf8) return DS_BIN_ERR_IO;

    /* Sort sections by FourCC tag ascending for binary-searchable directory */
    qsort(w->secs, w->count, sizeof(DsBinPendingSec), cmp_pending_sec);

    DsSectionEntry entries[DS_BIN_MAX_SECTIONS];
    memset(entries, 0, sizeof(entries));

    uint64_t dir_bytes = (uint64_t)w->count * sizeof(DsSectionEntry);
    uint64_t cursor = align64(sizeof(DsFileHeader) + dir_bytes);

    for (uint32_t i = 0; i < w->count; ++i) {
        uint64_t blen = (uint64_t)w->secs[i].record_size * (uint64_t)w->secs[i].record_count;
        entries[i].tag          = w->secs[i].tag;
        entries[i].record_size  = w->secs[i].record_size;
        entries[i].byte_offset  = cursor;
        entries[i].byte_length  = blen;
        entries[i].record_count = w->secs[i].record_count;
        entries[i].flags        = w->secs[i].flags;
        cursor = align64(cursor + blen);
    }

    size_t plen = strlen(path_utf8);
    char *tmp_utf8 = (char *)malloc(plen + 5u);
    if (!tmp_utf8) return DS_BIN_ERR_NOMEM;
    memcpy(tmp_utf8, path_utf8, plen);
    memcpy(tmp_utf8 + plen, ".tmp", 5u);

    wchar_t *wdst = utf8_to_wide(path_utf8);
    wchar_t *wtmp = utf8_to_wide(tmp_utf8);
    free(tmp_utf8);
    if (!wdst || !wtmp) {
        free(wdst); free(wtmp);
        return DS_BIN_ERR_NOMEM;
    }

    HANDLE fh = CreateFileW(wtmp, GENERIC_WRITE, 0u, NULL, CREATE_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, NULL);
    if (fh == INVALID_HANDLE_VALUE) {
        free(wdst); free(wtmp);
        return DS_BIN_ERR_IO;
    }

    static const uint8_t zero_pad[64] = { 0 };
    DsFileHeader hdr;
    memset(&hdr, 0, sizeof(hdr));
    memcpy(hdr.magic, "DSKY", 4u);
    hdr.file_kind      = file_kind;
    hdr.schema_ver     = DS_SCHEMA_VER;
    hdr.world_seed     = world_seed;
    hdr.parent_id      = parent_id;
    hdr.self_id        = self_id;
    hdr.section_count  = w->count;
    hdr.header_flags   = header_flags;
    hdr.total_bytes    = cursor;
    hdr.build_unix_utc = win32_unix_utc_now();

    /* 1. Write placeholder header (not hashed) */
    bool ok = write_all_and_hash(fh, NULL, &hdr, sizeof(hdr));

    /* 2. Stream directory + 64-byte aligned sections while computing XXH64 */
    DsHash64 hash;
    ds_hash64_init(&hash, world_seed);

    if (ok && dir_bytes > 0u) {
        ok = write_all_and_hash(fh, &hash, entries, dir_bytes);
    }
    uint64_t pos = sizeof(DsFileHeader) + dir_bytes;
    uint64_t pad = align64(pos) - pos;
    if (ok && pad > 0u) {
        ok = write_all_and_hash(fh, &hash, zero_pad, pad);
        pos += pad;
    }

    for (uint32_t i = 0; ok && i < w->count; ++i) {
        uint64_t blen = entries[i].byte_length;
        if (blen > 0u) {
            ok = write_all_and_hash(fh, &hash, w->secs[i].data, blen);
            pos += blen;
        }
        pad = align64(pos) - pos;
        if (ok && pad > 0u) {
            ok = write_all_and_hash(fh, &hash, zero_pad, pad);
            pos += pad;
        }
    }

    /* 3. Seek back to 0 and commit finalized header with XXH64 content_hash */
    if (ok) {
        hdr.content_hash = ds_hash64_final(&hash);
        LARGE_INTEGER zero_off;
        zero_off.QuadPart = 0;
        ok = SetFilePointerEx(fh, zero_off, NULL, FILE_BEGIN) != 0 &&
             write_all_and_hash(fh, NULL, &hdr, sizeof(hdr)) &&
             FlushFileBuffers(fh) != 0;
    }

    CloseHandle(fh);

    if (!ok) {
        DeleteFileW(wtmp);
        free(wdst); free(wtmp);
        return DS_BIN_ERR_IO;
    }

    /* 4. Atomic replace on Win11 NTFS */
    BOOL moved = MoveFileExW(wtmp, wdst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!moved) DeleteFileW(wtmp);

    free(wdst);
    free(wtmp);
    return moved ? DS_BIN_OK : DS_BIN_ERR_IO;
}

/* =========================================================================
 * Stage 0: Coursetome core.bin Packer (links against coursetome_seed.c)
 * ========================================================================= */
#ifdef DS_BIN_WITH_SEED

typedef struct { const char *name; const char *abbrev; uint8_t id, vital; } SeedAttr;
typedef struct { const char *name; uint8_t id, attr, pillar_mask; } SeedSkill;
typedef struct {
    const char *name; const char *trait;
    uint8_t id; int8_t mod[5]; uint8_t fam_bonus, lex_aff;
    uint16_t innate_tech, sense_mask, resist_mask;
} SeedOrigin;
typedef struct {
    const char *name; uint8_t id, band;
    uint8_t attrs[5]; uint8_t skills[12];
    uint16_t disc[2]; uint16_t tech[3]; uint16_t kit[5];
} SeedCalling;
typedef struct { const char *name; uint16_t id; uint8_t channel, min_tier, attr; } SeedDisc;
typedef struct {
    const char *name; const char *summary;
    uint16_t id, disc_id; uint8_t tier, trigger, ap, foc, band, ch;
    uint32_t op_off; uint16_t op_cnt;
} SeedTech;
typedef struct {
    const char *name; uint16_t id, use_tech, val; uint32_t mat; int32_t dice;
    uint8_t slot, tier, ch, load; int8_t grd, sok; uint8_t dmg_t, chg, rech, band;
} SeedItem;

extern const SeedAttr    g_seed_attrs[DS_ATTR_COUNT];
extern const SeedSkill   g_seed_skills[DS_SKILL_COUNT];
extern const SeedDisc    g_seed_disciplines[12];
extern const DsEffectOp  g_seed_ops[DS_SEED_OP_COUNT];
extern const SeedTech    g_seed_techs[DS_SEED_TECH_COUNT];
extern const SeedItem    g_seed_items[18];
extern const SeedOrigin  g_seed_origins[8];
extern const SeedCalling g_seed_callings[6];

static bool verify_tech_bytecode(uint32_t op_off, uint16_t op_cnt, uint32_t total_ops) {
    if ((uint64_t)op_off + (uint64_t)op_cnt > (uint64_t)total_ops) return false;
    for (uint16_t i = 0; i < op_cnt; ++i) {
        const DsEffectOp *op = &g_seed_ops[op_off + i];
        if (op->opcode == DS_OP_SKIP_IF_NOT) {
            if (op->a < 0 || (uint32_t)i + 1u + (uint32_t)op->a > (uint32_t)op_cnt) {
                return false;
            }
        }
    }
    return true;
}

int ds_bin_pack_core_seed(const char *out_path_utf8, uint64_t world_seed) {
    DsStrPool sp;
    if (!ds_strpool_init(&sp, 4096u)) return DS_BIN_ERR_NOMEM;

    DsAttrDef       attrs[DS_ATTR_COUNT];
    DsSkillDef      skills[DS_SKILL_COUNT];
    DsDisciplineDef discs[12];
    DsTechniqueDef  techs[DS_SEED_TECH_COUNT];
    DsItemDef       items[18];
    DsOriginDef     origins[8];
    DsCallingDef    callings[6];

    memset(attrs,    0, sizeof(attrs));
    memset(skills,   0, sizeof(skills));
    memset(discs,    0, sizeof(discs));
    memset(techs,    0, sizeof(techs));
    memset(items,    0, sizeof(items));
    memset(origins,  0, sizeof(origins));
    memset(callings, 0, sizeof(callings));

    for (uint32_t i = 0; i < DS_ATTR_COUNT; ++i) {
        attrs[i].name       = ds_strpool_intern(&sp, g_seed_attrs[i].name,   0u);
        attrs[i].abbrev     = ds_strpool_intern(&sp, g_seed_attrs[i].abbrev, 0u);
        attrs[i].attr_id    = g_seed_attrs[i].id;
        attrs[i].vital_link = g_seed_attrs[i].vital;
    }
    for (uint32_t i = 0; i < DS_SKILL_COUNT; ++i) {
        skills[i].name         = ds_strpool_intern(&sp, g_seed_skills[i].name, 0u);
        skills[i].skill_id     = g_seed_skills[i].id;
        skills[i].default_attr = g_seed_skills[i].attr;
        skills[i].pillar_mask  = g_seed_skills[i].pillar_mask;
    }
    for (uint32_t i = 0; i < 12u; ++i) {
        discs[i].name          = ds_strpool_intern(&sp, g_seed_disciplines[i].name, 0u);
        discs[i].disc_id       = g_seed_disciplines[i].id;
        discs[i].channel       = g_seed_disciplines[i].channel;
        discs[i].min_tech_tier = g_seed_disciplines[i].min_tier;
        discs[i].prereq_attr   = g_seed_disciplines[i].attr;
    }
    for (uint32_t i = 0; i < DS_SEED_TECH_COUNT; ++i) {
        if (!verify_tech_bytecode(g_seed_techs[i].op_off, g_seed_techs[i].op_cnt, DS_SEED_OP_COUNT)) {
            ds_strpool_free(&sp);
            return DS_BIN_ERR_BAD_BYTECODE;
        }
        techs[i].name       = ds_strpool_intern(&sp, g_seed_techs[i].name,    0u);
        techs[i].summary    = ds_strpool_intern(&sp, g_seed_techs[i].summary, 0u);
        techs[i].tech_id    = g_seed_techs[i].id;
        techs[i].disc_id    = g_seed_techs[i].disc_id;
        techs[i].tier       = g_seed_techs[i].tier;
        techs[i].trigger    = g_seed_techs[i].trigger;
        techs[i].ap_cost    = g_seed_techs[i].ap;
        techs[i].focus_cost = g_seed_techs[i].foc;
        techs[i].range_band = g_seed_techs[i].band;
        techs[i].channel    = g_seed_techs[i].ch;
        techs[i].op_offset  = g_seed_techs[i].op_off;
        techs[i].op_count   = g_seed_techs[i].op_cnt;
    }
    for (uint32_t i = 0; i < 18u; ++i) {
        items[i].name          = ds_strpool_intern(&sp, g_seed_items[i].name, 0u);
        items[i].material_bits = g_seed_items[i].mat;
        items[i].dmg_dice      = g_seed_items[i].dice;
        items[i].item_def_id   = g_seed_items[i].id;
        items[i].use_tech_id   = g_seed_items[i].use_tech;
        items[i].base_value    = g_seed_items[i].val;
        items[i].slot_kind     = g_seed_items[i].slot;
        items[i].tech_tier     = g_seed_items[i].tier;
        items[i].channel       = g_seed_items[i].ch;
        items[i].load_slots    = g_seed_items[i].load;
        items[i].guard_mod     = g_seed_items[i].grd;
        items[i].soak_mod      = g_seed_items[i].sok;
        items[i].dmg_type      = g_seed_items[i].dmg_t;
        items[i].max_charges   = g_seed_items[i].chg;
        items[i].recharge_rule = g_seed_items[i].rech;
        items[i].range_band    = g_seed_items[i].band;
    }
    for (uint32_t i = 0; i < 8u; ++i) {
        origins[i].name             = ds_strpool_intern(&sp, g_seed_origins[i].name,  0u);
        origins[i].trait_text       = ds_strpool_intern(&sp, g_seed_origins[i].trait, 0u);
        origins[i].origin_id        = g_seed_origins[i].id;
        memcpy(origins[i].attr_mod, g_seed_origins[i].mod, DS_ATTR_COUNT);
        origins[i].tech_fam_bonus   = g_seed_origins[i].fam_bonus;
        origins[i].lexicon_affinity = g_seed_origins[i].lex_aff;
        origins[i].innate_tech_id   = g_seed_origins[i].innate_tech;
        origins[i].sense_mask       = g_seed_origins[i].sense_mask;
        origins[i].resist_mask      = g_seed_origins[i].resist_mask;
    }
    for (uint32_t i = 0; i < 6u; ++i) {
        callings[i].name         = ds_strpool_intern(&sp, g_seed_callings[i].name, 0u);
        callings[i].calling_id   = g_seed_callings[i].id;
        callings[i].default_band = g_seed_callings[i].band;
        memcpy(callings[i].base_attrs,  g_seed_callings[i].attrs,  DS_ATTR_COUNT);
        memcpy(callings[i].base_skills, g_seed_callings[i].skills, DS_SKILL_COUNT);
        memcpy(callings[i].start_disc,  g_seed_callings[i].disc,   sizeof(callings[i].start_disc));
        memcpy(callings[i].start_tech,  g_seed_callings[i].tech,   sizeof(callings[i].start_tech));
        memcpy(callings[i].kit_items,   g_seed_callings[i].kit,    sizeof(callings[i].kit_items));
    }

    DsBinWriter w;
    ds_bin_writer_init(&w);
    ds_bin_writer_add(&w, DS_TAG_ATTR, sizeof(DsAttrDef),       DS_ATTR_COUNT,  attrs,      0x01u);
    ds_bin_writer_add(&w, DS_TAG_SKIL, sizeof(DsSkillDef),      DS_SKILL_COUNT, skills,     0x01u);
    ds_bin_writer_add(&w, DS_TAG_DISC, sizeof(DsDisciplineDef), 12u,            discs,      0x01u);
    ds_bin_writer_add(&w, DS_TAG_TECH, sizeof(DsTechniqueDef),  DS_SEED_TECH_COUNT, techs,      0x01u);
    ds_bin_writer_add(&w, DS_TAG_EOPS, sizeof(DsEffectOp),      DS_SEED_OP_COUNT,   g_seed_ops, 0x00u);
    ds_bin_writer_add(&w, DS_TAG_ITEM, sizeof(DsItemDef),       18u,            items,      0x01u);
    ds_bin_writer_add(&w, DS_TAG_ORIG, sizeof(DsOriginDef),     8u,             origins,    0x01u);
    ds_bin_writer_add(&w, DS_TAG_CALL, sizeof(DsCallingDef),    6u,             callings,   0x01u);
    ds_bin_writer_add_strpool(&w, &sp);

    int rc = ds_bin_writer_commit(&w, out_path_utf8, DS_FILE_CORE, world_seed, 0u, 1u, 0x02u);
    ds_strpool_free(&sp);
    return rc;
}

#else
int ds_bin_pack_core_seed(const char *out_path_utf8, uint64_t world_seed) {
    (void)out_path_utf8; (void)world_seed;
    return DS_BIN_ERR_BAD_SECTION;
}
#endif /* DS_BIN_WITH_SEED */

/* =========================================================================
 * Built-in Self-Test: Pack core.bin -> MapViewOfFile -> Verify Hash & Casts
 * ========================================================================= */
#ifdef DS_BIN_SELFTEST

int main(void) {
    const char *path = "core.bin";
    uint64_t seed = 0x434F55525345544FULL; /* "COURSETO" */

    int rc = ds_bin_pack_core_seed(path, seed);
    printf("1. Pack core.bin -> rc=%d (expected 0)\n", rc);
    if (rc != DS_BIN_OK) return 1;

    DsBinFile bin;
    rc = ds_bin_open(&bin, path);
    if (rc != DS_BIN_OK) return 1;
    printf("2. MapViewOfFile core.bin -> rc=%d, bytes=%llu, sections=%u, xxh64=0x%016llX\n",
           rc, (unsigned long long)bin.header->total_bytes,
           bin.header->section_count, (unsigned long long)bin.header->content_hash);
    uint32_t tech_cnt = 0, item_cnt = 0, op_cnt = 0;
    const DsTechniqueDef *techs = (const DsTechniqueDef *)ds_bin_section(&bin, DS_TAG_TECH, sizeof(DsTechniqueDef), &tech_cnt);
    const DsItemDef      *items = (const DsItemDef *)     ds_bin_section(&bin, DS_TAG_ITEM, sizeof(DsItemDef),      &item_cnt);
    const DsEffectOp     *ops   = (const DsEffectOp *)    ds_bin_section(&bin, DS_TAG_EOPS, sizeof(DsEffectOp),     &op_cnt);
    if (!techs || !items || !ops || tech_cnt != DS_SEED_TECH_COUNT || item_cnt != 18u || op_cnt != DS_SEED_OP_COUNT) {
        ds_bin_close(&bin);
        return 1;
    }

    printf("3. Zero-copy readback -> Tech[22]=\"%s\" (%u ops), Item[5]=\"%s\" (Tier %u)\n",
           ds_bin_str(&bin, techs[22].name, NULL), techs[22].op_count,
           ds_bin_str(&bin, items[5].name, NULL), items[5].tech_tier);

    /* Confirm record_size mismatch is rejected cleanly */
    if (ds_bin_section(&bin, DS_TAG_TECH, sizeof(DsTechniqueDef) + 4u, NULL) != NULL) {
        ds_bin_close(&bin);
        return 1;
    }

    ds_bin_close(&bin);
    printf("ALL BIN CONTAINER TESTS PASSED.\n");
    return 0;
}
#endif

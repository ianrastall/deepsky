/* ds_bin.h — DeepSky v3 Binary Container I/O (C17, Win11 x64)
 *
 * Reads and writes 64-byte-aligned DSKY containers (core.bin, system-*.bin,
 * planet-*.bin, journey.delta) via Win32 MapViewOfFile with optional XXH64 verification.
 */
#ifndef DS_BIN_H
#define DS_BIN_H

#include "deepsky_v3.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DS_BIN_MAX_SECTIONS 64u

/* Error codes returned by reader/writer operations */
enum DsBinErr {
    DS_BIN_OK              = 0,
    DS_BIN_ERR_IO          = 1,
    DS_BIN_ERR_TOO_SMALL   = 2,
    DS_BIN_ERR_BAD_MAGIC   = 3,
    DS_BIN_ERR_BAD_VERSION = 4,
    DS_BIN_ERR_BAD_SIZE    = 5,
    DS_BIN_ERR_BAD_HASH    = 6,
    DS_BIN_ERR_BAD_SECTION = 7,
    DS_BIN_ERR_NOMEM       = 8,
    DS_BIN_ERR_BAD_BYTECODE= 9,
    DS_BIN_ERR_NOT_FOUND   = 10
};

/* Incremental 64-bit XXH64 state (shared by streaming writer and mmap verifier) */
typedef struct {
    uint64_t total_len;
    uint64_t v1, v2, v3, v4;
    uint64_t seed;
    uint8_t  mem[32];
    uint32_t memsize;
} DsHash64;

void     ds_hash64_init(DsHash64 *st, uint64_t seed);
void     ds_hash64_update(DsHash64 *st, const void *data, size_t len);
uint64_t ds_hash64_final(const DsHash64 *st);
uint64_t ds_hash64(const void *data, size_t len, uint64_t seed);

/* Deduplicated null-terminated UTF-8 string pool builder (STRP section) */
typedef struct {
    char     *buf;
    uint32_t  len;
    uint32_t  cap;
    uint32_t *slots;     /* 1-based index into entries; 0 = empty */
    uint32_t  slot_cap;
    struct {
        uint32_t offset;
        uint16_t len;
        uint16_t flags;
        uint64_t hash;
    } *entries;
    uint32_t  entry_count;
    uint32_t  entry_cap;
} DsStrPool;

bool     ds_strpool_init(DsStrPool *sp, uint32_t initial_bytes);
void     ds_strpool_free(DsStrPool *sp);
DsStrRef ds_strpool_intern(DsStrPool *sp, const char *utf8, uint16_t flags);

/* Memory-mapped read-only container handle (opaque Win32 handles avoid <windows.h> leak) */
typedef struct {
    void                 *file_handle;
    void                 *map_handle;
    const uint8_t        *base;
    size_t                size;
    const DsFileHeader   *header;
    const DsSectionEntry *sections;
    const char           *str_pool;
    uint32_t              str_pool_len;
} DsBinFile;

int         ds_bin_open(DsBinFile *bin, const char *path_utf8);
int         ds_bin_open_fast(DsBinFile *bin, const char *path_utf8);
void        ds_bin_close(DsBinFile *bin);
bool        ds_bin_matches_planet(const DsBinFile *bin, uint64_t seed, uint16_t system_id, uint16_t body_id);
const void *ds_bin_section(const DsBinFile *bin, uint32_t tag,
                           uint32_t expected_record_size, uint32_t *out_count);
const char *ds_bin_str(const DsBinFile *bin, DsStrRef ref, uint32_t *out_len);

/* Streaming 64-byte-aligned DSKY container writer */
typedef struct {
    uint32_t    tag;
    uint32_t    record_size;
    uint32_t    record_count;
    uint32_t    flags;
    const void *data;
} DsBinPendingSec;

typedef struct {
    DsBinPendingSec secs[DS_BIN_MAX_SECTIONS];
    uint32_t        count;
} DsBinWriter;

void ds_bin_writer_init(DsBinWriter *w);
bool ds_bin_writer_add(DsBinWriter *w, uint32_t tag, uint32_t record_size,
                       uint32_t record_count, const void *data, uint32_t flags);
bool ds_bin_writer_add_strpool(DsBinWriter *w, const DsStrPool *sp);
int  ds_bin_writer_commit(DsBinWriter *w, const char *path_utf8,
                          uint16_t file_kind, uint64_t world_seed,
                          uint32_t parent_id, uint32_t self_id,
                          uint32_t header_flags);

/* Optional Coursetome core.bin packer (link with coursetome_seed.c) */
int ds_bin_pack_core_seed(const char *out_path_utf8, uint64_t world_seed);

#ifdef __cplusplus
}
#endif
#endif /* DS_BIN_H */

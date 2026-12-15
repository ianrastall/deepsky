/* ds_forge.c — DeepSky v3 Offline World Compiler & System Verifier (C17, Win11 x64)
 *
 * Build deepsky-forge.exe (MSVC Win11 x64):
 *   cl /nologo /std:c17 /W4 /WX /O2 /DDS_BIN_WITH_SEED ^
 *      ds_forge.c ds_routes.c ds_bin.c ds_datalog.c coursetome_seed.c ^
 *      /Fe:deepsky-forge.exe
 *
 * Subcommands:
 *   deepsky-forge.exe build-core    --out <core.bin> [--seed <hex>]
 *   deepsky-forge.exe plan-system   --seed <hex> --system <id> --out <dir>
 *   deepsky-forge.exe build-planet  --contract <file> --out <planet.bin> [--scale quick|standard|dense]
 *   deepsky-forge.exe verify-system --dir <dir> --system <id>
 *   deepsky-forge.exe inspect       <any.bin>
 */
#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "deepsky_v3.h"
#include "ds_bin.h"
#include "ds_datalog.h"
#include "ds_routes.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

/* =========================================================================
 * Deterministic Hashing & Almanac Name Composition
 * ========================================================================= */

static inline uint64_t mix64(uint64_t x) {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

static inline uint64_t derive_seed(uint64_t parent, uint32_t tag, uint32_t idx) {
    return mix64(parent ^ ((uint64_t)tag << 32) ^ (uint64_t)idx);
}

static inline uint32_t pick_u32(uint64_t *rng, uint32_t bound) {
    *rng = mix64(*rng);
    return (bound > 0u) ? (uint32_t)(*rng % (uint64_t)bound) : 0u;
}

static const char *g_pre[16] = {
    "Salt", "Grey", "Iron", "Lantern", "Ash", "Tide", "Chain", "Bell",
    "Cinder", "Chalk", "Brine", "Copper", "Slate", "Pitch", "Vane", "Ochre"
};
static const char *g_suf_land[12] = {
    "March", "Reach", "Wold", "Vale", "Fen", "Downs",
    "Crag", "Steppe", "Firth", "Moor", "Ward", "Fold"
};
static const char *g_suf_sea[8] = {
    "Strait", "Shoals", "Sound", "Deep", "Bight", "Current", "Drift", "Swell"
};
static const char *g_suf_inner[8] = {
    "Conduit", "Ring", "Seam", "Vault", "Fault", "Sump", "Gallery", "Bore"
};
static const char *g_suf_site[12] = {
    "Keep", "Harbour", "Yard", "Foundry", "Station", "Atoll",
    "Exchange", "Lock", "Beacon", "Quay", "Well", "Hulk"
};
static const char *g_polity_nouns[7] = {
    "Barony", "Charter", "Conclave", "See", "Directorate", "Syndicate", "Commune"
};
static const char *g_person_names[16] = {
    "Ada", "Brann", "Odile", "Pell", "Wenna", "Corin", "Maren", "Hal",
    "Sera", "Tavin", "Bram", "Lina", "Garr", "Nessa", "Oren", "Kestrel"
};
static const char *g_goods_names[8] = {
    "sea-coal", "charcoal", "salt-tallow", "mutton tallow",
    "pine pitch", "raw brine", "iron pigs", "copper wire"
};
static const char *g_mark_names[8] = {
    "pale grey slag", "a clean weld", "white soot", "black soot",
    "verdigris scale", "salt crust", "red wax", "oil sheen"
};

static DsStrRef intern_place_name(DsStrPool *sp, uint64_t seed, uint8_t kind, uint32_t num) {
    char buf[64];
    uint64_t r = seed;
    const char *p = g_pre[pick_u32(&r, 16u)];
    const char *s = (kind == 1u) ? g_suf_sea[pick_u32(&r, 8u)] :
                    (kind == 2u) ? g_suf_inner[pick_u32(&r, 8u)] :
                    (kind == 3u) ? g_suf_site[pick_u32(&r, 12u)] :
                                   g_suf_land[pick_u32(&r, 12u)];
    if (num > 0u) snprintf(buf, sizeof(buf), "%s-%s-%u", p, s, num);
    else          snprintf(buf, sizeof(buf), "%s-%s", p, s);
    return ds_strpool_intern(sp, buf, 0x01u);
}

/* =========================================================================
 * Generic Growable Buffer Helper
 * ========================================================================= */

#define DS_VEC_DEF(Name, T) \
    typedef struct { T *data; uint32_t count; uint32_t cap; } Name; \
    static void Name##_push(Name *v, const T *item) { \
        if (v->count >= v->cap) { \
            uint32_t nc = v->cap ? v->cap * 2u : 256u; \
            T *nd = (T *)realloc(v->data, (size_t)nc * sizeof(T)); \
            if (!nd) { fprintf(stderr, "build-planet: out of memory growing " #Name "\n"); exit(EXIT_FAILURE); } \
            v->data = nd; v->cap = nc; \
        } \
        v->data[v->count++] = *item; \
    } \
    static void Name##_free(Name *v) { free(v->data); v->data = NULL; v->count = v->cap = 0u; }

DS_VEC_DEF(VecDomain,  DsDomainRec)
DS_VEC_DEF(VecZone,    DsZoneRec)
DS_VEC_DEF(VecRegion,  DsRegionRec)
DS_VEC_DEF(VecSite,    DsSiteRec)
DS_VEC_DEF(VecLevel,   DsLevelRec)
DS_VEC_DEF(VecSpace,   DsSpaceRec)
DS_VEC_DEF(VecLink,    DsLinkRec)
DS_VEC_DEF(VecSociety, DsSocietyRec)
DS_VEC_DEF(VecFaction, DsFactionRec)
DS_VEC_DEF(VecMech,    DsMechanismRec)
DS_VEC_DEF(VecConduit, DsConduitEdgeRec)
DS_VEC_DEF(VecTerm,    DsTermRec)
DS_VEC_DEF(VecLaw,     DsLawRec)
DS_VEC_DEF(VecAtom,    DsAtomRec)
DS_VEC_DEF(VecRule,    DsRuleRec)
DS_VEC_DEF(VecLock,    DsLockQueryRec)

/* =========================================================================
 * Win32 Directory Helper & Arg Parsing
 * ========================================================================= */

static void ensure_dir_utf8(const char *path_utf8) {
    wchar_t wbuf[512];
    int n = MultiByteToWideChar(CP_UTF8, 0, path_utf8, -1, wbuf, 512);
    if (n > 1) CreateDirectoryW(wbuf, NULL);
}

static const char *get_flag(int argc, char **argv, const char *flag, const char *def) {
    for (int i = 2; i + 1 < argc; ++i) {
        if (strcmp(argv[i], flag) == 0) return argv[i + 1];
    }
    return def;
}

static uint64_t numeric_flag(int argc, char **argv, const char *flag, const char *def, uint64_t max) {
    const char *s = get_flag(argc, argv, flag, def);
    char *end;
    errno = 0;
    int base = (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) ? 16 : 10;
    uint64_t value = _strtoui64(s, &end, base);
    if (s[0] < '0' || s[0] > '9' || *end || errno == ERANGE || value > max) {
        fprintf(stderr, "Invalid %s value: %s\n", flag, s);
        exit(EXIT_FAILURE);
    }
    return value;
}

/* =========================================================================
 * Stage 1: Plan Solar System & Emit Per-Body Contracts
 * ========================================================================= */

static int cmd_plan_system(uint64_t world_seed, uint16_t system_id, const char *out_dir) {
    ensure_dir_utf8(out_dir);
    char cdir[512];
    snprintf(cdir, sizeof(cdir), "%s\\contracts", out_dir);
    ensure_dir_utf8(cdir);

    DsStrPool sp;
    if (!ds_strpool_init(&sp, 4096u)) return 1;

    static const struct {
        const char *name; const char *slug;
        uint8_t kind; uint8_t tech; uint16_t au; uint16_t flags;
    } defs[5] = {
        { "Homeworld",   "body-000-homeworld.bin",   0, 5, 100, 0x07u }, /* Continents + Oceans + InnerEarth */
        { "Silt-Moon",   "body-001-silt-moon.bin",   1, 6, 102, 0x01u }, /* Tidally locked moon */
        { "Cinder-Belt", "body-002-cinder-belt.bin", 2, 6, 240, 0x00u }, /* Asteroid wrecks */
        { "Hulk-Vesper", "body-003-hulk-vesper.bin", 3, 7, 310, 0x00u }, /* Deep-void station */
        { "Otherworld",  "body-004-otherworld.bin",  0, 7, 480, 0x03u }  /* Outer terrestrial planet */
    };

    DsBodyManifest bodies[5];
    memset(bodies, 0, sizeof(bodies));
    for (uint16_t i = 0; i < 5u; ++i) {
        bodies[i].body_seed        = derive_seed(world_seed, DS_TAG_BODY, (uint32_t)system_id * 100u + i);
        bodies[i].name             = ds_strpool_intern(&sp, defs[i].name, 0x01u);
        bodies[i].bin_filename     = ds_strpool_intern(&sp, defs[i].slug, 0x00u);
        bodies[i].primary_hub_site = 0u;
        bodies[i].expected_hash32  = 0u; /* Locked in Stage 3 */
        bodies[i].body_id          = i;
        bodies[i].orbit_au_x100    = defs[i].au;
        bodies[i].flags            = defs[i].flags;
        bodies[i].body_kind        = defs[i].kind;
        bodies[i].tech_ceiling     = defs[i].tech;
    }

    DsOrbitalEdge edges[5] = {
        { 0u, 0u, 1u, 12u, 2u, 0u, 0u, 0u }, /* Homeworld <-> Silt-Moon */
        { 1u, 1u, 2u, 28u, 5u, 0u, 1u, 0u }, /* Silt-Moon <-> Cinder-Belt */
        { 2u, 2u, 3u, 18u, 3u, 0u, 2u, 0u }, /* Cinder-Belt <-> Hulk-Vesper */
        { 3u, 3u, 4u, 45u, 9u, 1u, 3u, 0x02u }, /* Hulk-Vesper -> Otherworld (Jump Gate) */
        { 4u, 0u, 2u, 36u, 7u, 0u, 1u, 0u }  /* Direct Homeworld <-> Cinder-Belt */
    };

    /* Write system plan container */
    char plan_path[512];
    snprintf(plan_path, sizeof(plan_path), "%s\\system-%03u.plan.bin", out_dir, (unsigned)system_id);
    DsBinWriter w;
    ds_bin_writer_init(&w);
    ds_bin_writer_add(&w, DS_TAG_BODY, sizeof(DsBodyManifest), 5u, bodies, 0x01u);
    ds_bin_writer_add(&w, DS_TAG_ORBT, sizeof(DsOrbitalEdge),  5u, edges,  0x01u);
    ds_bin_writer_add_strpool(&w, &sp);

    int rc = ds_bin_writer_commit(&w, plan_path, DS_FILE_SYSTEM, world_seed, 0u, (uint32_t)system_id, 0u);
    if (rc != DS_BIN_OK) {
        fprintf(stderr, "plan-system: failed writing %s (rc=%d)\n", plan_path, rc);
        ds_strpool_free(&sp);
        return 1;
    }

    /* Emit isolated per-body contract files for parallel Stage 2 fan-out */
    for (uint16_t i = 0; i < 5u; ++i) {
        DsStrPool csp;
        if (!ds_strpool_init(&csp, 256u)) { ds_strpool_free(&sp); return 1; }
        DsBodyManifest single = bodies[i];
        single.name         = ds_strpool_intern(&csp, defs[i].name, 0x01u);
        single.bin_filename = ds_strpool_intern(&csp, defs[i].slug, 0x00u);

        char cpath[640];
        char base_slug[64];
        snprintf(base_slug, sizeof(base_slug), "%s", defs[i].slug);
        char *dot = strrchr(base_slug, '.');
        if (dot) *dot = '\0';
        snprintf(cpath, sizeof(cpath), "%s\\%s.contract.bin", cdir, base_slug);

        DsBinWriter cw;
        ds_bin_writer_init(&cw);
        ds_bin_writer_add(&cw, DS_TAG_BODY, sizeof(DsBodyManifest), 1u, &single, 0x01u);
        ds_bin_writer_add(&cw, DS_TAG_ORBT, sizeof(DsOrbitalEdge),  5u, edges,   0x01u);
        ds_bin_writer_add_strpool(&cw, &csp);
        rc = ds_bin_writer_commit(&cw, cpath, DS_FILE_SYSTEM, world_seed, (uint32_t)system_id, (uint32_t)i, 0u);
        ds_strpool_free(&csp);
        if (rc != DS_BIN_OK) {
            fprintf(stderr, "plan-system: failed writing contract %s\n", cpath);
            ds_strpool_free(&sp);
            return 1;
        }
    }

    ds_strpool_free(&sp);
    printf("[Stage 1] Planned system %u (5 bodies, 5 orbital legs) -> %s\n", (unsigned)system_id, plan_path);
    return 0;
}

/* =========================================================================
 * Stage 2: 4-Pass Planet Compiler (Geography -> Datalog -> Mechanisms -> Proofs)
 * ========================================================================= */

typedef struct {
    uint32_t zones_per_domain;
    uint32_t regions_per_zone;
    uint32_t sites_per_region;
    uint32_t materialized_mod;  /* Every Nth site materializes explicit levels/rooms */
    uint32_t levels_per_mat;
    uint32_t spaces_per_level;  /* 1 hub + (spaces_per_level - 1) rooms */
    uint32_t mystery_cap;       /* Verified Datalog mystery sites to compile & audit */
} DsScaleCfg;

static DsScaleCfg scale_preset(const char *name, uint8_t body_kind) {
    DsScaleCfg c;
    if (name && strcmp(name, "dense") == 0) {
        c = (DsScaleCfg){ 8u, 10u, 520u, 8u, 2u, 16u, 512u };
    } else if (name && strcmp(name, "standard") == 0) {
        c = (DsScaleCfg){ 6u, 8u, 140u, 6u, 2u, 13u, 256u };
    } else { /* quick */
        c = (DsScaleCfg){ 4u, 4u, 16u, 4u, 2u, 10u, 64u };
    }
    /* Non-terrestrial bodies (moons, belts, stations) are naturally leaner */
    if (body_kind != 0u) {
        c.sites_per_region = (c.sites_per_region > 16u) ? (c.sites_per_region / 4u) : 8u;
        c.mystery_cap      = (c.mystery_cap > 32u) ? (c.mystery_cap / 4u) : 16u;
    }
    return c;
}

static DsAtomRec forge_atom2(uint16_t pred, uint8_t t0, int32_t a0, uint8_t t1, int32_t a1) {
    DsAtomRec a;
    memset(&a, 0, sizeof(a));
    a.pred_id = pred; a.arity = 2u;
    a.arg_types = DS_ARG_PACK(t0, t1, 0u);
    a.arg[0] = a0; a.arg[1] = a1;
    a.item_kind = DS_ITEM_ATOM; a.epistemic_tag = 2u;
    return a;
}

/* Generates & formally verifies one 3-clue + carried-law Datalog mystery site via ds_dl_verify_floor() */
static bool emit_verified_mystery_site(
    uint64_t site_seed, uint32_t site_id, uint16_t level_id, uint16_t lock_space,
    uint32_t mystery_idx, uint32_t carried_law_id,
    DsStrPool *sp, VecTerm *terms, VecAtom *atoms, VecRule *rules, VecLock *locks)
{
    enum { P_HOLDS = 10u, P_SHOWS = 11u, P_LEAVES = 12u, P_BUYS = 13u };
    enum { V_ITEM = 0, V_MARK = 1, V_GOOD = 2, V_WHO = 3 };

    uint64_t r = site_seed ^ 0x4D595354ULL;
    uint32_t base_term = terms->count + 1u;

    /* 4 persons + 4 goods + 4 marks + 2 items + 1 target container = 15 scoped terms */
    DsTermRec local_terms[15];
    memset(local_terms, 0, sizeof(local_terms));
    uint32_t p_off = pick_u32(&r, 12u);
    uint32_t g_off = pick_u32(&r, 4u);

    for (uint32_t i = 0; i < 4u; ++i) {
        local_terms[i].term_id   = base_term + i;
        local_terms[i].scope_id  = (uint16_t)(site_id & 0xFFFFu);
        local_terms[i].term_kind = DS_TERM_PERSON;
        local_terms[i].name      = ds_strpool_intern(sp, g_person_names[(p_off + i) % 16u], 0x01u);
    }
    for (uint32_t i = 0; i < 4u; ++i) {
        local_terms[4u + i].term_id   = base_term + 4u + i;
        local_terms[4u + i].scope_id  = (uint16_t)(site_id & 0xFFFFu);
        local_terms[4u + i].term_kind = DS_TERM_GOOD;
        local_terms[4u + i].name      = ds_strpool_intern(sp, g_goods_names[(g_off + i) % 8u], 0u);
    }
    for (uint32_t i = 0; i < 4u; ++i) {
        local_terms[8u + i].term_id   = base_term + 8u + i;
        local_terms[8u + i].scope_id  = (uint16_t)(site_id & 0xFFFFu);
        local_terms[8u + i].term_kind = DS_TERM_MARK;
        local_terms[8u + i].name      = ds_strpool_intern(sp, g_mark_names[(g_off + i) % 8u], 0u);
    }
    for (uint32_t i = 0; i < 3u; ++i) {
        char tbuf[32];
        snprintf(tbuf, sizeof(tbuf), (i < 2u) ? "lot-%u-%u" : "crate-%u", site_id, i + 1u);
        local_terms[12u + i].term_id   = base_term + 12u + i;
        local_terms[12u + i].scope_id  = (uint16_t)(site_id & 0xFFFFu);
        local_terms[12u + i].term_kind = DS_TERM_THING;
        local_terms[12u + i].name      = ds_strpool_intern(sp, tbuf, 0u);
    }

    uint32_t ans_i   = pick_u32(&r, 4u);
    uint32_t dist_i  = (ans_i + 1u) % 4u;
    int32_t  t_who   = (int32_t)local_terms[ans_i].term_id;
    int32_t  t_good  = (int32_t)local_terms[4u + ans_i].term_id;
    int32_t  t_mark  = (int32_t)local_terms[8u + ans_i].term_id;
    int32_t  t_itemA = (int32_t)local_terms[12u].term_id;
    int32_t  t_itemB = (int32_t)local_terms[13u].term_id;
    int32_t  t_crate = (int32_t)local_terms[14u].term_id;

    /* Scratch Datalog problem verified locally before appending to planet tables */
    DsAtomRec la[16];
    uint32_t na = 0u;
    /* Clue 1 [0..0]: holds(crate, itemA) */
    la[na++] = forge_atom2(P_HOLDS, DS_ARG_TERM, t_crate, DS_ARG_TERM, t_itemA);
    /* Clue 2 [1..2]: shows(itemA, mark_ans) + distractor shows(itemB, mark_dist) */
    la[na++] = forge_atom2(P_SHOWS, DS_ARG_TERM, t_itemA, DS_ARG_TERM, t_mark);
    la[na++] = forge_atom2(P_SHOWS, DS_ARG_TERM, t_itemB, DS_ARG_TERM, (int32_t)local_terms[8u + dist_i].term_id);
    /* Clue 3 [3..6]: buys(person_i, good_i) 1-to-1 */
    for (uint32_t i = 0; i < 4u; ++i) {
        la[na++] = forge_atom2(P_BUYS, DS_ARG_TERM, (int32_t)local_terms[i].term_id,
                                       DS_ARG_TERM, (int32_t)local_terms[4u + i].term_id);
    }
    /* Carried Law atoms [7..10]: leaves(good_i, mark_i) */
    uint32_t law_atom0 = na;
    for (uint32_t i = 0; i < 4u; ++i) {
        la[na++] = forge_atom2(P_LEAVES, DS_ARG_TERM, (int32_t)local_terms[4u + i].term_id,
                                         DS_ARG_TERM, (int32_t)local_terms[8u + i].term_id);
    }
    /* Query atoms [11..14]: holds(crate, ?i), shows(?i, ?m), leaves(?g, ?m), buys(?who, ?g) */
    uint32_t q_atom0 = na;
    la[na++] = forge_atom2(P_HOLDS,  DS_ARG_TERM, t_crate, DS_ARG_VAR, V_ITEM);
    la[na++] = forge_atom2(P_SHOWS,  DS_ARG_VAR,  V_ITEM,  DS_ARG_VAR, V_MARK);
    la[na++] = forge_atom2(P_LEAVES, DS_ARG_VAR,  V_GOOD,  DS_ARG_VAR, V_MARK);
    la[na++] = forge_atom2(P_BUYS,   DS_ARG_VAR,  V_WHO,   DS_ARG_VAR, V_GOOD);
    (void)t_good;

    DsRuleRec lr[4];
    for (uint32_t i = 0; i < 4u; ++i) {
        lr[i] = (DsRuleRec){ i, site_id, law_atom0 + i, 0u, 0u, 0u, 0u, carried_law_id };
    }
    DsCheckRoom rooms[4] = {
        { 1u, 0, 1u, 0u, 1u, 0u, 0u }, /* Clue 1 */
        { 2u, 0, 1u, 1u, 2u, 0u, 0u }, /* Clue 2 */
        { 3u, 0, 1u, 3u, 4u, 0u, 0u }, /* Clue 3 */
        { 4u, 0, 0u, 0u, 0u, 0u, 0u }  /* Cache teaching carried law off clue path */
    };
    uint32_t taught[1] = { 3u };
    DsCheckLaw laws[1] = { { carried_law_id, 1u, 0u, 4u, 0u, 1u } };

    DsLockQueryRec lk;
    memset(&lk, 0, sizeof(lk));
    lk.ask_template     = ds_strpool_intern(sp, "{who} supplied the marked lot.", 0x02u);
    lk.lock_id          = mystery_idx;
    lk.site_id          = site_id;
    lk.first_query_atom = q_atom0;
    lk.reward_value     = 450u + (site_id % 10u) * 120u;
    lk.level_id         = level_id;
    lk.space_id         = lock_space;
    lk.query_atom_count = 4u;
    lk.blank_count      = 1u;
    lk.blanks[0]        = (DsLockBlank){ DS_TERM_PERSON, V_WHO, 0u, t_who };
    int8_t ld[1] = { 0 };

    DsFloorCheckInput check = {
        la, na, lr, 4u, rooms, 4u, laws, 1u, taught, &lk, 1u, ld, local_terms, 15u
    };
    DsVerifyReport rep = ds_dl_verify_floor(&check);
    if (rep.code != DS_VFY_OK) {
        fprintf(stderr, "Pass 4 ERROR: Mystery site %u failed Datalog audit (code=%d)\n", site_id, rep.code);
        return false;
    }

    /* Commit verified records into global planet vectors with remapped offsets */
    uint32_t global_atom_base = atoms->count;
    for (uint32_t i = 0; i < 15u; ++i) VecTerm_push(terms, &local_terms[i]);
    for (uint32_t i = 0; i < na;  ++i) VecAtom_push(atoms, &la[i]);
    for (uint32_t i = 0; i < 4u;  ++i) {
        DsRuleRec gr = lr[i];
        gr.rule_id = rules->count;
        gr.head_atom_idx += global_atom_base;
        VecRule_push(rules, &gr);
    }
    lk.first_query_atom = global_atom_base + q_atom0;
    VecLock_push(locks, &lk);
    return true;
}

/* Pass 4 BFS: proves every space in a materialized level is reachable from its Hub (space 0) */
static bool verify_level_reachability(const DsLevelRec *lv, const VecLink *links, uint32_t first_link, uint32_t link_cnt) {
    if (lv->space_count <= 1u) return true;
    uint32_t n = lv->space_count;
    uint8_t  *vis = (uint8_t *)calloc(n, 1u);
    uint16_t *q   = (uint16_t *)malloc(n * sizeof(uint16_t));
    if (!vis || !q) { free(vis); free(q); return false; }

    uint32_t head = 0u, tail = 0u;
    vis[0] = 1u;
    q[tail++] = 0u;

    while (head < tail) {
        uint16_t u = q[head++];
        for (uint32_t i = 0u; i < link_cnt; ++i) {
            const DsLinkRec *lk = &links->data[first_link + i];
            if (lk->from_site != lv->site_id || lk->to_site != lv->site_id ||
                lk->from_level != lv->level_id || lk->to_level != lv->level_id) continue;
            if (lk->from_space == u && lk->to_space < n && !vis[lk->to_space]) {
                vis[lk->to_space] = 1u;
                q[tail++] = lk->to_space;
            } else if (lk->back_way != 0xFFu && lk->to_space == u && lk->from_space < n && !vis[lk->from_space]) {
                vis[lk->from_space] = 1u;
                q[tail++] = lk->from_space;
            }
        }
    }
    bool ok = (tail == n);
    free(vis);
    free(q);
    return ok;
}

static int cmd_build_planet(const char *contract_path, const char *out_path, const char *scale_name) {
    ULONGLONG t0 = GetTickCount64();

    DsBinFile cbin;
    int rc = ds_bin_open(&cbin, contract_path);
    if (rc != DS_BIN_OK) {
        fprintf(stderr, "build-planet: cannot open contract %s (rc=%d)\n", contract_path, rc);
        return 1;
    }

    uint32_t bcnt = 0u, ocnt = 0u;
    const DsBodyManifest *bm = (const DsBodyManifest *)ds_bin_section(&cbin, DS_TAG_BODY, sizeof(DsBodyManifest), &bcnt);
    const DsOrbitalEdge  *oe = (const DsOrbitalEdge  *)ds_bin_section(&cbin, DS_TAG_ORBT, sizeof(DsOrbitalEdge),  &ocnt);
    if (cbin.header->file_kind != DS_FILE_SYSTEM || !bm || bcnt != 1u || !oe ||
        cbin.header->self_id != bm[0].body_id || cbin.header->parent_id > UINT16_MAX) {
        fprintf(stderr, "build-planet: invalid contract %s\n", contract_path);
        ds_bin_close(&cbin);
        return 1;
    }

    DsBodyManifest body = bm[0];
    char body_name[64];
    snprintf(body_name, sizeof(body_name), "%s", ds_bin_str(&cbin, body.name, NULL));
    uint64_t world_seed = cbin.header->world_seed;
    uint32_t system_id  = cbin.header->parent_id;
    DsScaleCfg cfg = scale_preset(scale_name, body.body_kind);

    DsStrPool  sp;
    VecDomain  domains  = {0};
    VecZone    zones    = {0};
    VecRegion  regions  = {0};
    VecSite    sites    = {0};
    VecLevel   levels   = {0};
    VecSpace   spaces   = {0};
    VecLink    links    = {0};
    VecSociety socs     = {0};
    VecFaction facs     = {0};
    VecMech    mechs    = {0};
    VecConduit conduits = {0};
    VecTerm    terms    = {0};
    VecLaw     laws     = {0};
    VecAtom    atoms    = {0};
    VecRule    rules    = {0};
    VecLock    locks    = {0};
    if (!ds_strpool_init(&sp, 65536u)) { ds_bin_close(&cbin); return 1; }

    /* ---- PASS 1: Macro Strata (Domains), Societies, Factions, Zones, Regions, Sites ---- */
    struct { const char *name; uint8_t dkind, mode; int8_t z; uint8_t tech; } strata[6] = {
        { "Westmark",     0, 2,  0, 2 }, /* Continent / Expedition */
        { "Eastmarch",    0, 2,  0, 3 }, /* Continent / Expedition */
        { "Overland-Sea", 1, 1,  0, 3 }, /* Ocean / Voyage */
        { "Underkeep",    0, 0, -1, 2 }, /* Dungeon stratum / Delve */
        { "Inner-Ocean",  2, 1, -2, 3 }, /* Subterranean sea / Voyage */
        { "Inner-Earth",  3, 3, -3, 5 }  /* Sci-Fi stratum / Facility */
    };
    uint32_t dom_count = (body.body_kind == 0u) ? 6u : 2u;

    /* Base societies & factions */
    for (uint16_t s = 0u; s < 24u; ++s) {
        uint64_t r = derive_seed(body.body_seed, DS_TAG_SOCI, s);
        DsSocietyRec sr;
        memset(&sr, 0, sizeof(sr));
        char sbuf[64];
        uint8_t pk = (uint8_t)(s % 7u);
        snprintf(sbuf, sizeof(sbuf), "%s %s", g_pre[pick_u32(&r, 16u)], g_polity_nouns[pk]);
        sr.name           = ds_strpool_intern(&sp, sbuf, 0x01u);
        sr.society_id     = s;
        sr.polity_kind    = pk;
        sr.tech_tier      = (uint8_t)((s < 16u) ? (2u + (s % 3u)) : body.tech_ceiling);
        sr.currency_id    = (uint8_t)(s % 6u);
        sr.primary_lexicon= (uint8_t)(s % 4u);
        sr.val_order      = (int8_t)((int32_t)pick_u32(&r, 7u) - 3);
        sr.val_secrecy    = (int8_t)((int32_t)pick_u32(&r, 7u) - 3);
        sr.val_tradition  = (int8_t)((int32_t)pick_u32(&r, 7u) - 3);
        sr.val_mercantile = (int8_t)((int32_t)pick_u32(&r, 7u) - 3);
        sr.export_good    = (uint16_t)(s % 8u);
        sr.import_good    = (uint16_t)((s + 3u) % 8u);
        sr.population     = 2000u + pick_u32(&r, 90000u);
        VecSociety_push(&socs, &sr);

        DsFactionRec fr;
        memset(&fr, 0, sizeof(fr));
        snprintf(sbuf, sizeof(sbuf), "Guild of %s", g_pre[(s + 5u) % 16u]);
        fr.name             = ds_strpool_intern(&sp, sbuf, 0x01u);
        fr.faction_id       = s;
        fr.home_society_id  = s;
        fr.ally_faction_id  = (uint16_t)((s + 1u) % 24u);
        fr.rival_faction_id = (uint16_t)((s + 12u) % 24u);
        fr.resource_score   = (uint16_t)(100u + pick_u32(&r, 400u));
        fr.role_kind        = (uint8_t)(s % 6u);
        VecFaction_push(&facs, &fr);
    }

    /* Seed universal + polity-scoped Laws in the planet's Law-Book */
    static const struct { const char *name, *prose; uint8_t dom, scope; } base_laws[4] = {
        { "Pig weight",      "A cast iron pig weighs three stone.",                     DS_LAW_MEASURE,   DS_SCOPE_UNIVERSAL },
        { "Weld slag",       "Sea-coal leaves pale grey slag; charcoal a clean weld.",  DS_LAW_CRAFT,     DS_SCOPE_UNIVERSAL },
        { "Brine and pitch", "Brine strips pine pitch from iron within a shift.",       DS_LAW_MATERIAL,  DS_SCOPE_UNIVERSAL },
        { "Weighed vote",    "In the Hanging Town a vote is weighed, not counted.",     DS_LAW_CUSTOM,    DS_SCOPE_POLITY    }
    };
    for (uint32_t l = 0u; l < 4u; ++l) {
        DsLawRec lw;
        memset(&lw, 0, sizeof(lw));
        lw.name       = ds_strpool_intern(&sp, base_laws[l].name,  0x01u);
        lw.prose      = ds_strpool_intern(&sp, base_laws[l].prose, 0x00u);
        lw.law_id     = 5600u + l;
        lw.scope_id   = (base_laws[l].scope == DS_SCOPE_POLITY) ? 3u : 0u;
        lw.domain     = base_laws[l].dom;
        lw.scope_kind = base_laws[l].scope;
        VecLaw_push(&laws, &lw);
    }

    /* Build Spatial Hierarchy + Pass 2/3 Materialization + Pass 4 Proofs */
    uint32_t verified_mysteries = 0u;
    uint32_t verified_levels    = 0u;

    for (uint32_t d = 0u; d < dom_count; ++d) {
        DsDomainRec dom;
        memset(&dom, 0, sizeof(dom));
        dom.seed           = derive_seed(body.body_seed, DS_TAG_DOMN, d);
        dom.domain_id      = (uint16_t)d;
        dom.domain_kind    = (body.body_kind == 0u) ? strata[d].dkind : (uint8_t)(d == 0u ? 3u : 4u);
        dom.traversal_mode = (body.body_kind == 0u) ? strata[d].mode  : (uint8_t)(d == 0u ? 3u : 4u);
        dom.stratum_z      = (body.body_kind == 0u) ? strata[d].z     : (int8_t)(d == 0u ? 0 : 1);
        dom.name           = ds_strpool_intern(&sp, (body.body_kind == 0u) ? strata[d].name
                                                    : ((d == 0u) ? "Surface-Shell" : "High-Orbit"), 0x01u);
        dom.first_zone     = zones.count;
        dom.zone_count     = cfg.zones_per_domain;
        uint8_t dom_tech   = (body.body_kind == 0u) ? strata[d].tech : body.tech_ceiling;

        for (uint32_t z = 0u; z < cfg.zones_per_domain; ++z) {
            uint32_t zid = zones.count;
            DsZoneRec zn;
            memset(&zn, 0, sizeof(zn));
            zn.seed         = derive_seed(dom.seed, DS_TAG_ZONE, z);
            zn.zone_id      = zid;
            zn.domain_id    = (uint16_t)d;
            zn.society_id   = (uint16_t)(zid % socs.count);
            zn.name         = intern_place_name(&sp, zn.seed, (dom.domain_kind == 1u || dom.domain_kind == 2u) ? 1u : (dom.stratum_z < -1 ? 2u : 0u), 0u);
            zn.first_region = regions.count;
            zn.region_count = cfg.regions_per_zone;
            VecZone_push(&zones, &zn);

            for (uint32_t rg = 0u; rg < cfg.regions_per_zone; ++rg) {
                uint32_t rid = regions.count;
                DsRegionRec rr;
                memset(&rr, 0, sizeof(rr));
                rr.seed               = derive_seed(zn.seed, DS_TAG_REGN, rg);
                rr.region_id          = rid;
                rr.zone_id            = zid;
                rr.biome_id           = (uint16_t)((d * 4u + rg) & 0xFFu);
                rr.dominant_faction   = (uint16_t)(rid % facs.count);
                rr.tech_tier          = dom_tech;
                rr.danger_tier        = (uint8_t)(1u + ((d * 2u + rg) % 10u));
                rr.traversal_override = 0xFFu;
                rr.name               = intern_place_name(&sp, rr.seed, (dom.stratum_z < 0) ? 2u : 0u, rg + 1u);
                VecRegion_push(&regions, &rr);

                uint32_t first_region_site = sites.count;
                for (uint32_t s = 0u; s < cfg.sites_per_region; ++s) {
                    uint32_t sid = sites.count;
                    uint64_t srng = derive_seed(rr.seed, DS_TAG_SITE, s);
                    bool materialize = (s % cfg.materialized_mod == 0u);

                    DsSiteRec st;
                    memset(&st, 0, sizeof(st));
                    st.seed           = srng;
                    st.site_id        = sid;
                    st.region_id      = rid;
                    st.society_id     = zn.society_id;
                    st.faction_id     = rr.dominant_faction;
                    st.economy_id     = (uint16_t)(sid % 8u);
                    st.map_x          = (int16_t)((int32_t)(s % 24u) - 12);
                    st.map_y          = (int16_t)((int32_t)(s / 24u) - 10);
                    st.site_kind      = (uint8_t)(s % 12u);
                    st.tech_tier      = dom_tech;
                    st.traversal_mode = dom.traversal_mode;
                    st.era_id         = (uint8_t)(d % 4u);
                    st.danger_tier    = rr.danger_tier;
                    st.lexicon_id     = (dom.stratum_z <= -2) ? (uint8_t)(d % 3u) : 0xFFu;

                    /* Only intern explicit strings on materialized sites; minor sites derive names from seed */
                    if (materialize) {
                        st.name = intern_place_name(&sp, srng, 3u, sid);
                        st.first_level = levels.count;
                        st.level_count = (uint16_t)cfg.levels_per_mat;

                        for (uint16_t lv = 0u; lv < cfg.levels_per_mat; ++lv) {
                            DsLevelRec lrec;
                            memset(&lrec, 0, sizeof(lrec));
                            lrec.seed        = derive_seed(srng, DS_TAG_LEVL, lv);
                            lrec.site_id     = sid;
                            lrec.level_id    = lv;
                            lrec.depth_index = (int16_t)(dom.stratum_z * 10 - (int)lv);
                            lrec.first_space = spaces.count;
                            lrec.space_count = (uint16_t)cfg.spaces_per_level;
                            uint32_t lv_first_link = links.count;

                            for (uint16_t sp_i = 0u; sp_i < cfg.spaces_per_level; ++sp_i) {
                                DsSpaceRec spc;
                                memset(&spc, 0, sizeof(spc));
                                spc.seed         = derive_seed(lrec.seed, DS_TAG_SPCE, sp_i);
                                spc.site_id      = sid;
                                spc.level_id     = lv;
                                spc.space_id     = sp_i;
                                spc.grid_x       = (int8_t)((sp_i % 5u) - 2);
                                spc.grid_y       = (int8_t)(sp_i / 5u);
                                spc.width        = (sp_i == 0u) ? 5u : 3u;
                                spc.depth        = (sp_i == 0u) ? 5u : 3u;
                                spc.space_kind   = (sp_i == 0u) ? DS_SPACE_HUB : (uint8_t)(1u + (sp_i % 6u));
                                spc.district_idx = (sp_i == 0u) ? 0xFFu : (uint8_t)((sp_i - 1u) % 6u);
                                spc.tech_tier    = dom_tech;
                                spc.ch[DS_SPCH_WATER]     = (dom.domain_kind == 2u || dom.stratum_z == -3) ? 55u : 0u;
                                spc.ch[DS_SPCH_LIGHT]     = (dom.stratum_z < 0) ? 35u : 85u;
                                spc.ch[DS_SPCH_AIR]       = (body.body_kind == 0u) ? 100u : 20u;
                                spc.ch[DS_SPCH_POWER]     = (dom_tech >= 5u) ? 60u : 0u;
                                spc.ch[DS_SPCH_HEAT]      = 50u;
                                spc.ch[DS_SPCH_INTEGRITY] = 100u;
                                VecSpace_push(&spaces, &spc);

                                /* Connect every non-hub room in a guaranteed reachable spanning chain + cross-links */
                                if (sp_i > 0u) {
                                    DsLinkRec lk;
                                    memset(&lk, 0, sizeof(lk));
                                    lk.link_id    = links.count;
                                    lk.from_site  = sid;
                                    lk.to_site    = sid;
                                    lk.from_level = lv;
                                    lk.to_level   = lv;
                                    lk.from_space = (uint16_t)(sp_i - 1u);
                                    lk.to_space   = sp_i;
                                    lk.to_body_id = DS_NONE_U16;
                                    lk.way        = (uint8_t)(sp_i % 4u);
                                    lk.back_way   = (uint8_t)((lk.way + 2u) % 4u);
                                    lk.link_kind  = 0u; /* Passage */
                                    lk.squares    = 2u;
                                    VecLink_push(&links, &lk);
                                }
                            }

                            /* Vertical stair between Level 0 and Level 1 */
                            if (lv > 0u) {
                                DsLinkRec st_lk;
                                memset(&st_lk, 0, sizeof(st_lk));
                                st_lk.link_id    = links.count;
                                st_lk.from_site  = sid;
                                st_lk.to_site    = sid;
                                st_lk.from_level = (uint16_t)(lv - 1u);
                                st_lk.to_level   = lv;
                                st_lk.from_space = 0u;
                                st_lk.to_space   = 0u;
                                st_lk.to_body_id = DS_NONE_U16;
                                st_lk.way        = 5u; /* Down */
                                st_lk.back_way   = 4u; /* Up */
                                st_lk.link_kind  = 1u; /* Stair */
                                st_lk.squares    = 3u;
                                VecLink_push(&links, &st_lk);
                            }

                            /* Coupled physical mechanism on Level 0 (Valve / Breaker / Sluice) */
                            if (lv == 0u && cfg.spaces_per_level >= 4u) {
                                uint32_t mid = mechs.count;
                                DsMechanismRec mr;
                                memset(&mr, 0, sizeof(mr));
                                mr.mech_id       = mid;
                                mr.site_id       = sid;
                                mr.level_id      = 0u;
                                mr.space_id      = 1u;
                                mr.first_conduit = conduits.count;
                                mr.conduit_count = 1u;
                                mr.material_bits = (uint16_t)((dom_tech >= 5u) ? DS_MAT_POWERED : DS_MAT_RUSTED);
                                mr.mech_kind     = (uint8_t)((dom_tech >= 5u) ? 1u : 0u); /* Breaker or Valve */
                                mr.state_count   = 2u;
                                mr.difficulty    = (uint8_t)(10u + rr.danger_tier);
                                VecMech_push(&mechs, &mr);

                                DsConduitEdgeRec ce;
                                memset(&ce, 0, sizeof(ce));
                                ce.mech_id       = mid;
                                ce.target_level  = 0u;
                                ce.target_space  = 2u;
                                ce.trigger_state = 1u;
                                ce.channel_id    = (dom_tech >= 5u) ? DS_SPCH_POWER : DS_SPCH_WATER;
                                ce.delta         = (dom_tech >= 5u) ? 40 : -40;
                                ce.flags         = 0x01u;
                                VecConduit_push(&conduits, &ce);
                            }

                            /* Pass 4: Prove reachability of every materialized level immediately */
                            if (!verify_level_reachability(&lrec, &links, lv_first_link, links.count - lv_first_link)) {
                                fprintf(stderr, "Pass 4 ERROR: Unreachable room in site %u level %u\n", sid, lv);
                                ds_bin_close(&cbin);
                                return 1;
                            }
                            ++verified_levels;
                            VecLevel_push(&levels, &lrec);
                        }

                        /* Emit and formally verify a Datalog mystery on selected sites */
                        if (verified_mysteries < cfg.mystery_cap) {
                            if (!emit_verified_mystery_site(
                                    srng, sid, 0u, (uint16_t)(cfg.spaces_per_level - 1u),
                                    verified_mysteries, 5601u,
                                    &sp, &terms, &atoms, &rules, &locks)) {
                                ds_bin_close(&cbin);
                                return 1;
                            }
                            st.flags |= 0x04u; /* HasMystery */
                            ++verified_mysteries;
                        }
                    }

                    /* Regional site-to-site road/sea/conduit link (acyclic spine: prev -> curr) */
                    if (s > 0u) {
                        DsLinkRec rlk;
                        memset(&rlk, 0, sizeof(rlk));
                        rlk.link_id    = links.count;
                        rlk.from_site  = sid - 1u;
                        rlk.to_site    = sid;
                        rlk.to_body_id = DS_NONE_U16;
                        rlk.way        = 1u; /* East */
                        rlk.back_way   = 3u; /* West */
                        rlk.link_kind  = (dom.traversal_mode == 1u) ? 4u : 0u;
                        rlk.squares    = 4u;
                        VecLink_push(&links, &rlk);
                    }
                    VecSite_push(&sites, &st);
                }

                /* Connect region entry to previous region for global planet connectivity */
                if (first_region_site > 0u) {
                    DsLinkRec glk;
                    memset(&glk, 0, sizeof(glk));
                    glk.link_id    = links.count;
                    glk.from_site  = first_region_site - 1u;
                    glk.to_site    = first_region_site;
                    glk.to_body_id = DS_NONE_U16;
                    glk.way        = 6u; /* Stratum / Region Crossing */
                    glk.back_way   = 6u;
                    glk.link_kind  = 3u;
                    glk.squares    = 6u;
                    VecLink_push(&links, &glk);
                }
            }
        }
        VecDomain_push(&domains, &dom);
    }

    /* Launch from the primary hub named by the contract. */
    for (uint32_t i = 0u; i < ocnt; ++i) {
        uint16_t dest = DS_NONE_U16;
        if (oe[i].from_body == body.body_id) dest = oe[i].to_body;
        else if (oe[i].to_body == body.body_id && (oe[i].flags & 0x01u) == 0u) dest = oe[i].from_body;
        if (dest != DS_NONE_U16) {
            DsLinkRec olk;
            memset(&olk, 0, sizeof(olk));
            olk.link_id    = links.count;
            olk.from_site  = body.primary_hub_site;
            olk.to_site    = 0u;
            olk.to_body_id = dest;
            olk.way        = 6u; /* Crossing */
            olk.back_way   = 6u;
            olk.link_kind  = 6u; /* Launch */
            olk.squares    = (uint8_t)((oe[i].travel_ticks < 255u) ? oe[i].travel_ticks : 255u);
            VecLink_push(&links, &olk);
        }
    }

    /* ---- PASS 4 Commit: Pack all verified tables into aligned planet.bin ---- */
    DsBinWriter w;
    ds_bin_writer_init(&w);
    ds_bin_writer_add(&w, DS_TAG_DOMN, sizeof(DsDomainRec),      domains.count,  domains.data,  0x01u);
    ds_bin_writer_add(&w, DS_TAG_ZONE, sizeof(DsZoneRec),        zones.count,    zones.data,    0x01u);
    ds_bin_writer_add(&w, DS_TAG_REGN, sizeof(DsRegionRec),      regions.count,  regions.data,  0x01u);
    ds_bin_writer_add(&w, DS_TAG_SITE, sizeof(DsSiteRec),        sites.count,    sites.data,    0x01u);
    ds_bin_writer_add(&w, DS_TAG_LEVL, sizeof(DsLevelRec),       levels.count,   levels.data,   0x01u);
    ds_bin_writer_add(&w, DS_TAG_SPCE, sizeof(DsSpaceRec),       spaces.count,   spaces.data,   0x01u);
    ds_bin_writer_add(&w, DS_TAG_LINK, sizeof(DsLinkRec),        links.count,    links.data,    0x01u);
    ds_bin_writer_add(&w, DS_TAG_SOCI, sizeof(DsSocietyRec),     socs.count,     socs.data,     0x01u);
    ds_bin_writer_add(&w, DS_TAG_FACT, sizeof(DsFactionRec),     facs.count,     facs.data,     0x01u);
    ds_bin_writer_add(&w, DS_TAG_MECH, sizeof(DsMechanismRec),   mechs.count,    mechs.data,    0x01u);
    ds_bin_writer_add(&w, DS_TAG_COND, sizeof(DsConduitEdgeRec), conduits.count, conduits.data, 0x01u);
    ds_bin_writer_add(&w, DS_TAG_TERM, sizeof(DsTermRec),        terms.count,    terms.data,    0x01u);
    ds_bin_writer_add(&w, DS_TAG_LAWS, sizeof(DsLawRec),         laws.count,     laws.data,     0x01u);
    ds_bin_writer_add(&w, DS_TAG_ATOM, sizeof(DsAtomRec),        atoms.count,    atoms.data,    0x00u);
    ds_bin_writer_add(&w, DS_TAG_RULE, sizeof(DsRuleRec),        rules.count,    rules.data,    0x01u);
    ds_bin_writer_add(&w, DS_TAG_LOCK, sizeof(DsLockQueryRec),   locks.count,    locks.data,    0x01u);
    ds_bin_writer_add_strpool(&w, &sp);

    rc = ds_bin_writer_commit(&w, out_path, DS_FILE_PLANET, world_seed, system_id, (uint32_t)body.body_id, 0x02u);

    ULONGLONG ms = GetTickCount64() - t0;
    if (rc == DS_BIN_OK) {
        printf("[Stage 2] Built %-12s -> %u sites, %u levels, %u spaces, %u links, %u mechs, %u proven mysteries (%llu ms)\n",
               body_name, sites.count, verified_levels, spaces.count, links.count, mechs.count, verified_mysteries,
               (unsigned long long)ms);
    } else {
        fprintf(stderr, "build-planet: commit failed for %s (rc=%d)\n", out_path, rc);
    }

    VecDomain_free(&domains); VecZone_free(&zones); VecRegion_free(&regions);
    VecSite_free(&sites);     VecLevel_free(&levels); VecSpace_free(&spaces);
    VecLink_free(&links);     VecSociety_free(&socs); VecFaction_free(&facs);
    VecMech_free(&mechs);     VecConduit_free(&conduits);
    VecTerm_free(&terms);     VecLaw_free(&laws); VecAtom_free(&atoms);
    VecRule_free(&rules);     VecLock_free(&locks);
    ds_strpool_free(&sp);
    ds_bin_close(&cbin);
    return (rc == DS_BIN_OK) ? 0 : 1;
}

/* =========================================================================
 * Stage 3: Verify Every Planet Pack & Lock Final system-<id>.bin
 * ========================================================================= */

static int cmd_verify_system(const char *dir, uint16_t system_id) {
    char plan_path[512], final_path[512];
    snprintf(plan_path,  sizeof(plan_path),  "%s\\system-%03u.plan.bin", dir, (unsigned)system_id);
    snprintf(final_path, sizeof(final_path), "%s\\system-%03u.bin",      dir, (unsigned)system_id);

    DsBinFile pbin;
    int rc = ds_bin_open(&pbin, plan_path);
    if (rc != DS_BIN_OK) {
        fprintf(stderr, "verify-system: cannot open %s (rc=%d)\n", plan_path, rc);
        return 1;
    }

    uint32_t bcnt = 0u, ocnt = 0u;
    const DsBodyManifest *bm = (const DsBodyManifest *)ds_bin_section(&pbin, DS_TAG_BODY, sizeof(DsBodyManifest), &bcnt);
    const DsOrbitalEdge  *oe = (const DsOrbitalEdge  *)ds_bin_section(&pbin, DS_TAG_ORBT, sizeof(DsOrbitalEdge),  &ocnt);
    if (pbin.header->file_kind != DS_FILE_SYSTEM || pbin.header->self_id != system_id ||
        !bm || !oe || !bcnt || bcnt > UINT16_MAX) {
        fprintf(stderr, "verify-system: invalid plan %s\n", plan_path);
        ds_bin_close(&pbin);
        return 1;
    }

    DsBodyManifest *locked = (DsBodyManifest *)malloc(bcnt * sizeof(DsBodyManifest));
    if (!locked) { ds_bin_close(&pbin); return 1; }
    memcpy(locked, bm, bcnt * sizeof(DsBodyManifest));

    uint64_t total_planet_bytes = 0ULL;
    for (uint32_t i = 0u; i < bcnt; ++i) {
        const char *fname = ds_bin_str(&pbin, locked[i].bin_filename, NULL);
        char bpath[512];
        snprintf(bpath, sizeof(bpath), "%s\\%s", dir, fname);

        DsBinFile bfile;
        rc = ds_bin_open(&bfile, bpath);
        if (rc != DS_BIN_OK) {
            fprintf(stderr, "verify-system: planet %s failed open/XXH64 check (rc=%d)\n", bpath, rc);
            free(locked);
            ds_bin_close(&pbin);
            return 1;
        }
        if (locked[i].body_id != i ||
            !ds_bin_matches_planet(&bfile, pbin.header->world_seed, system_id, locked[i].body_id)) {
            fprintf(stderr, "verify-system: %s is not a verified planet for system %u, body %u and this seed\n",
                    bpath, system_id, i);
            ds_bin_close(&bfile);
            free(locked);
            ds_bin_close(&pbin);
            return 1;
        }
        if (i == 0) {
            DsPortRoutes routes;
            bool valid = ds_home_routes(&bfile, bm, bcnt, oe, ocnt, NULL, 0, &routes);
            free(routes.ticks);
            if (!valid || !routes.launch || !routes.hubs || routes.reachable != routes.locations) {
                fprintf(stderr, "verify-system: Homeworld needs a usable launch and a route from every location (%u/%u)\n",
                        routes.reachable, routes.locations);
                ds_bin_close(&bfile);
                free(locked);
                ds_bin_close(&pbin);
                return 1;
            }
            printf("Homeworld: %u starting hubs, %u locations with routes to the spaceport.\n",
                   routes.hubs, routes.reachable);
        }
        locked[i].expected_hash32 = (uint32_t)(bfile.header->content_hash & 0xFFFFFFFFULL);
        total_planet_bytes += bfile.header->total_bytes;
        ds_bin_close(&bfile);
    }

    /* Check orbital graph connectivity from Body 0 (Homeworld) */
    uint8_t *vis = (uint8_t *)calloc(bcnt, 1u);
    if (!vis) { free(locked); ds_bin_close(&pbin); return 1; }
    vis[0] = 1u;
    bool progress = true;
    while (progress) {
        progress = false;
        for (uint32_t e = 0u; e < ocnt; ++e) {
            if (oe[e].from_body < bcnt && oe[e].to_body < bcnt && vis[oe[e].from_body] && !vis[oe[e].to_body]) {
                vis[oe[e].to_body] = 1u; progress = true;
            }
            if ((oe[e].flags & 0x01u) == 0u && oe[e].to_body < bcnt && oe[e].from_body < bcnt &&
                vis[oe[e].to_body] && !vis[oe[e].from_body]) {
                vis[oe[e].from_body] = 1u; progress = true;
            }
        }
    }
    for (uint32_t i = 0u; i < bcnt; ++i) {
        if (!vis[i]) {
            fprintf(stderr, "verify-system: body %u unreachable in orbital graph\n", i);
            free(vis); free(locked); ds_bin_close(&pbin);
            return 1;
        }
    }
    free(vis);

    /* Commit final hash-locked system-<id>.bin reusing plan's STRP pool directly */
    DsBinWriter w;
    ds_bin_writer_init(&w);
    ds_bin_writer_add(&w, DS_TAG_BODY, sizeof(DsBodyManifest), bcnt, locked, 0x01u);
    ds_bin_writer_add(&w, DS_TAG_ORBT, sizeof(DsOrbitalEdge),  ocnt, oe,     0x01u);
    ds_bin_writer_add(&w, DS_TAG_STRP, 1u, pbin.str_pool_len, pbin.str_pool, 0x00u);

    rc = ds_bin_writer_commit(&w, final_path, DS_FILE_SYSTEM, pbin.header->world_seed,
                              pbin.header->parent_id, (uint32_t)system_id, 0x02u);

    free(locked);
    ds_bin_close(&pbin);
    if (rc != DS_BIN_OK) return 1;

    printf("[Stage 3] Verified %u planets (%.2f MB total) -> locked %s\n",
           bcnt, (double)total_planet_bytes / (1024.0 * 1024.0), final_path);
    return 0;
}

/* =========================================================================
 * Diagnostic Inspector (Dumps Any DSKY .bin Container)
 * ========================================================================= */

static int cmd_inspect(const char *path) {
    DsBinFile bin;
    int rc = ds_bin_open(&bin, path);
    if (rc != DS_BIN_OK) {
        fprintf(stderr, "inspect: failed opening %s (rc=%d)\n", path, rc);
        return 1;
    }
    const DsFileHeader *h = bin.header;
    printf("File: %s\n", path);
    printf("  Kind=%u  Schema=0x%04X  Seed=0x%016llX  Bytes=%llu (%.2f MB)\n",
           h->file_kind, h->schema_ver, (unsigned long long)h->world_seed,
           (unsigned long long)h->total_bytes, (double)h->total_bytes / (1024.0 * 1024.0));
    printf("  XXH64=0x%016llX  Flags=0x%X  Sections=%u\n",
           (unsigned long long)h->content_hash, h->header_flags, h->section_count);
    for (uint32_t i = 0u; i < h->section_count; ++i) {
        const DsSectionEntry *s = &bin.sections[i];
        char tag[5] = {
            (char)(s->tag & 0xFFu), (char)((s->tag >> 8) & 0xFFu),
            (char)((s->tag >> 16) & 0xFFu), (char)((s->tag >> 24) & 0xFFu), '\0'
        };
        printf("    [%s]  count=%-9u  rec=%-3uB  bytes=%-10llu  off=0x%llX\n",
               tag, s->record_count, s->record_size,
               (unsigned long long)s->byte_length, (unsigned long long)s->byte_offset);
    }
    ds_bin_close(&bin);
    return 0;
}

/* =========================================================================
 * CLI Entry Point
 * ========================================================================= */

int main(int argc, char **argv) {
    if (argc < 2) {
        printf("Usage:\n"
               "  deepsky-forge build-core    --out <core.bin> [--seed <hex>]\n"
               "  deepsky-forge plan-system   --seed <hex> --system <id> --out <dir>\n"
               "  deepsky-forge build-planet  --contract <file> --out <planet.bin> [--scale quick|standard|dense]\n"
               "  deepsky-forge verify-system --dir <dir> --system <id>\n"
               "  deepsky-forge inspect       <file.bin>\n");
        return 1;
    }

    const char *cmd = argv[1];
    if (argc > 2 && strncmp(argv[argc - 1], "--", 2) == 0) {
        fprintf(stderr, "Missing value for %s\n", argv[argc - 1]);
        return 1;
    }
    if (strcmp(cmd, "build-core") == 0) {
        const char *out = get_flag(argc, argv, "--out", "core.bin");
        uint64_t seed = numeric_flag(argc, argv, "--seed", "0x434F55525345544F", UINT64_MAX);
        int rc = ds_bin_pack_core_seed(out, seed);
        printf("[Stage 0] Pack %s -> rc=%d\n", out, rc);
        return (rc == DS_BIN_OK) ? 0 : 1;
    }
    if (strcmp(cmd, "plan-system") == 0) {
        uint64_t seed = numeric_flag(argc, argv, "--seed", "0x484F4D45574F524C", UINT64_MAX);
        uint16_t sid = (uint16_t)numeric_flag(argc, argv, "--system", "1", UINT16_MAX);
        char dir[32];
        snprintf(dir, sizeof(dir), "build\\sys-%03u", sid);
        const char *out = get_flag(argc, argv, "--out", dir);
        return cmd_plan_system(seed, sid, out);
    }
    if (strcmp(cmd, "build-planet") == 0) {
        const char *contract = get_flag(argc, argv, "--contract", "");
        const char *out      = get_flag(argc, argv, "--out", "planet.bin");
        const char *scale    = get_flag(argc, argv, "--scale", "quick");
        if (strcmp(scale, "quick") && strcmp(scale, "standard") && strcmp(scale, "dense")) {
            fprintf(stderr, "Invalid scale: %s\n", scale);
            return 1;
        }
        return cmd_build_planet(contract, out, scale);
    }
    if (strcmp(cmd, "verify-system") == 0) {
        uint16_t sid = (uint16_t)numeric_flag(argc, argv, "--system", "1", UINT16_MAX);
        char default_dir[32];
        snprintf(default_dir, sizeof(default_dir), "build\\sys-%03u", sid);
        const char *dir = get_flag(argc, argv, "--dir", default_dir);
        return cmd_verify_system(dir, sid);
    }
    if (strcmp(cmd, "inspect") == 0 && argc >= 3) {
        return cmd_inspect(argv[2]);
    }

    fprintf(stderr, "Unknown command: %s\n", cmd);
    return 1;
}

/* ds_world.c — Live System/Planet Memory-Mapping, Traversal & journey.delta (C17, Win11 x64) */
#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "ds_world.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* =========================================================================
 * Deterministic Procedural Naming (for StrRef.len == 0 Records)
 * ========================================================================= */

static inline uint64_t wmix64(uint64_t x) {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

static const char *g_space_prefix[12] = {
    "Iron", "Salt", "Timber", "Bronze", "Tallow", "Chalk",
    "Brine", "Copper", "Slate", "Pitch", "Chain", "Lantern"
};
static const char *g_space_kind_noun[8] = {
    "Landing", "Archive", "Vault", "Lockhouse", "Valve Room", "Exchange", "Quay", "Watchpost"
};

void ds_world_site_label(const DsWorld *w, uint32_t site_id, char *buf, size_t cap) {
    if (!w->planet.loaded || site_id >= w->planet.site_count) {
        snprintf(buf, cap, "Site-%u", site_id);
        return;
    }
    const DsSiteRec *st = &w->planet.sites[site_id];
    if (st->name.len > 0u) {
        snprintf(buf, cap, "%s", ds_bin_str(&w->planet.bin, st->name, NULL));
        return;
    }
    uint64_t r = wmix64(st->seed);
    static const char *minor_nouns[6] = { "Camp", "Cairn", "Shoal", "Outpost", "Seam", "Anchor" };
    snprintf(buf, cap, "%s-%s-%u",
             g_space_prefix[r % 12u], minor_nouns[(r >> 8) % 6u], site_id);
}

void ds_world_space_label(const DsWorld *w, const DsSpaceRec *sp, char *buf, size_t cap) {
    if (!sp) { snprintf(buf, cap, "Open Ground"); return; }
    if (w->planet.loaded && sp->name.len > 0u) {
        snprintf(buf, cap, "%s", ds_bin_str(&w->planet.bin, sp->name, NULL));
        return;
    }
    if (sp->space_id == 0u) {
        snprintf(buf, cap, "Hub %s", g_space_kind_noun[0]);
        return;
    }
    uint64_t r = wmix64(sp->seed);
    snprintf(buf, cap, "%s %s",
             g_space_prefix[r % 12u],
             g_space_kind_noun[sp->space_kind % 8u]);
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

static void set_var(DsWorld *w, uint32_t var_id, int32_t val) {
    for (uint32_t i = 0u; i < w->vm.var_count; ++i) {
        if (w->vm.vars[i].var_id == var_id) { w->vm.vars[i].value = val; return; }
    }
    if (w->vm.var_count < DS_VM_MAX_VARS) {
        w->vm.vars[w->vm.var_count].var_id = var_id;
        w->vm.vars[w->vm.var_count].value  = val;
        w->vm.var_count++;
    }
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
        if (w->vm.links[i].link_id == lk->link_id) return w->vm.links[i].state;
    }
    return lk->init_state;
}

/* =========================================================================
 * Container Mounting (core.bin, system-<id>.bin, planet-<id>.bin)
 * ========================================================================= */

static bool mount_core(DsCoreView *cv, const char *path) {
    if (ds_bin_open(&cv->bin, path) != DS_BIN_OK) {
        if (ds_bin_pack_core_seed(path, 0x434F55525345544FULL) != DS_BIN_OK) return false;
        if (ds_bin_open(&cv->bin, path) != DS_BIN_OK) return false;
    }
    cv->attrs    = (const DsAttrDef *)      ds_bin_section(&cv->bin, DS_TAG_ATTR, sizeof(DsAttrDef),       &cv->attr_count);
    cv->skills   = (const DsSkillDef *)     ds_bin_section(&cv->bin, DS_TAG_SKIL, sizeof(DsSkillDef),      &cv->skill_count);
    cv->discs    = (const DsDisciplineDef *)ds_bin_section(&cv->bin, DS_TAG_DISC, sizeof(DsDisciplineDef), &cv->disc_count);
    cv->techs    = (const DsTechniqueDef *) ds_bin_section(&cv->bin, DS_TAG_TECH, sizeof(DsTechniqueDef),  &cv->tech_count);
    cv->ops      = (const DsEffectOp *)     ds_bin_section(&cv->bin, DS_TAG_EOPS, sizeof(DsEffectOp),      &cv->op_count);
    cv->items    = (const DsItemDef *)      ds_bin_section(&cv->bin, DS_TAG_ITEM, sizeof(DsItemDef),       &cv->item_count);
    cv->origins  = (const DsOriginDef *)    ds_bin_section(&cv->bin, DS_TAG_ORIG, sizeof(DsOriginDef),     &cv->origin_count);
    cv->callings = (const DsCallingDef *)   ds_bin_section(&cv->bin, DS_TAG_CALL, sizeof(DsCallingDef),    &cv->calling_count);
    return cv->attrs && cv->skills && cv->techs && cv->ops && cv->items && cv->callings;
}

static bool mount_system(DsSystemView *sv, const char *path) {
    if (ds_bin_open(&sv->bin, path) != DS_BIN_OK) return false;
    sv->bodies = (const DsBodyManifest *)ds_bin_section(&sv->bin, DS_TAG_BODY, sizeof(DsBodyManifest), &sv->body_count);
    sv->orbits = (const DsOrbitalEdge  *)ds_bin_section(&sv->bin, DS_TAG_ORBT, sizeof(DsOrbitalEdge),  &sv->orbit_count);
    return sv->bodies && sv->body_count > 0u;
}

static bool mount_planet(DsWorld *w, uint16_t body_id) {
    if (w->planet.loaded && w->planet.body_id == body_id) return true;
    if (body_id >= w->sys.body_count) return false;

    const DsBodyManifest *bm = &w->sys.bodies[body_id];
    const char *fname = ds_bin_str(&w->sys.bin, bm->bin_filename, NULL);
    if (!fname || !fname[0]) return false;

    char full_path[512];
    snprintf(full_path, sizeof(full_path), "%s\\%s", w->sys_dir, fname);

    DsBinFile next_bin;
    if (ds_bin_open(&next_bin, full_path) != DS_BIN_OK) return false;

    /* Verify locked hash from system.bin */
    uint32_t lo32 = (uint32_t)(next_bin.header->content_hash & 0xFFFFFFFFULL);
    if (bm->expected_hash32 != 0u && lo32 != bm->expected_hash32) {
        ds_bin_close(&next_bin);
        return false;
    }

    if (w->planet.loaded) ds_bin_close(&w->planet.bin);
    memset(&w->planet, 0, sizeof(w->planet));
    w->planet.bin     = next_bin;
    w->planet.loaded  = true;
    w->planet.body_id = body_id;
    snprintf(w->planet.filename, sizeof(w->planet.filename), "%s", fname);

    DsPlanetView *p = &w->planet;
    p->domains   = (const DsDomainRec      *)ds_bin_section(&p->bin, DS_TAG_DOMN, sizeof(DsDomainRec),      &p->domain_count);
    p->zones     = (const DsZoneRec        *)ds_bin_section(&p->bin, DS_TAG_ZONE, sizeof(DsZoneRec),        &p->zone_count);
    p->regions   = (const DsRegionRec      *)ds_bin_section(&p->bin, DS_TAG_REGN, sizeof(DsRegionRec),      &p->region_count);
    p->sites     = (const DsSiteRec        *)ds_bin_section(&p->bin, DS_TAG_SITE, sizeof(DsSiteRec),        &p->site_count);
    p->levels    = (const DsLevelRec       *)ds_bin_section(&p->bin, DS_TAG_LEVL, sizeof(DsLevelRec),       &p->level_count);
    p->spaces    = (const DsSpaceRec       *)ds_bin_section(&p->bin, DS_TAG_SPCE, sizeof(DsSpaceRec),       &p->space_count);
    p->links     = (const DsLinkRec        *)ds_bin_section(&p->bin, DS_TAG_LINK, sizeof(DsLinkRec),        &p->link_count);
    p->societies = (const DsSocietyRec     *)ds_bin_section(&p->bin, DS_TAG_SOCI, sizeof(DsSocietyRec),     &p->society_count);
    p->factions  = (const DsFactionRec     *)ds_bin_section(&p->bin, DS_TAG_FACT, sizeof(DsFactionRec),     &p->faction_count);
    p->mechs     = (const DsMechanismRec   *)ds_bin_section(&p->bin, DS_TAG_MECH, sizeof(DsMechanismRec),   &p->mech_count);
    p->conduits  = (const DsConduitEdgeRec *)ds_bin_section(&p->bin, DS_TAG_COND, sizeof(DsConduitEdgeRec), &p->conduit_count);
    p->terms     = (const DsTermRec        *)ds_bin_section(&p->bin, DS_TAG_TERM, sizeof(DsTermRec),        &p->term_count);
    p->laws      = (const DsLawRec         *)ds_bin_section(&p->bin, DS_TAG_LAWS, sizeof(DsLawRec),         &p->law_count);
    p->atoms     = (const DsAtomRec        *)ds_bin_section(&p->bin, DS_TAG_ATOM, sizeof(DsAtomRec),        &p->atom_count);
    p->rules     = (const DsRuleRec        *)ds_bin_section(&p->bin, DS_TAG_RULE, sizeof(DsRuleRec),        &p->rule_count);
    p->locks     = (const DsLockQueryRec   *)ds_bin_section(&p->bin, DS_TAG_LOCK, sizeof(DsLockQueryRec),   &p->lock_count);

    /* Bind VM tables to the newly mounted planet */
    w->vm.factions      = p->factions;
    w->vm.faction_count = p->faction_count;
    w->vm.mechs         = p->mechs;
    w->vm.mech_count    = p->mech_count;
    w->vm.conduits      = p->conduits;
    w->vm.conduit_count = p->conduit_count;
    w->vm.atoms         = p->atoms;
    w->vm.atom_count    = p->atom_count;
    return p->sites && p->site_count > 0u;
}

/* =========================================================================
 * Default 5-Hero Party Creation
 * ========================================================================= */

static void spawn_fresh_party(DsWorld *w) {
    static const char *names[5]   = { "Vera", "Kael", "Orin", "Sable", "Tomas" };
    static const uint8_t calls[5] = { 2, 0, 1, 5, 3 };
    static const uint8_t origs[5] = { 5, 3, 1, 2, 6 };

    DsVmState *vm = &w->vm;
    ds_vm_init(vm, w->sys.bin.header->world_seed);
    vm->datalog        = &w->datalog;
    vm->item_defs      = w->core.items;
    vm->item_def_count = w->core.item_count;
    vm->currency[0]    = 412;
    vm->currency[1]    = 18;
    vm->world_ticks    = 1u;
    vm->vessel.hull = 90;   vm->vessel.hull_max = 100;
    vm->vessel.fuel = 80;   vm->vessel.fuel_max = 100;
    vm->vessel.supply = 16; vm->vessel.supply_max = 20;
    for (int s = 0; s < 6; ++s) vm->vessel.sys[s] = 95u;

    vm->actor_count = 7u;
    for (uint8_t i = 0u; i < 5u; ++i) {
        DsActor *a = &vm->actors[i];
        const DsCallingDef *cd = &w->core.callings[calls[i] % w->core.calling_count];
        const DsOriginDef  *od = &w->core.origins[origs[i] % w->core.origin_count];
        a->is_active = 1u; a->is_foe = 0u;
        snprintf(a->base.name, sizeof(a->base.name), "%s", names[i]);
        a->base.calling_id    = cd->calling_id;
        a->base.origin_id     = od->origin_id;
        a->base.level         = 3u;
        a->base.band          = cd->default_band;
        a->base.tech_fam_tier = (uint8_t)(2u + od->tech_fam_bonus);
        for (int k = 0; k < DS_ATTR_COUNT; ++k) {
            a->base.attrs[k] = (uint8_t)(cd->base_attrs[k] + od->attr_mod[k]);
        }
        memcpy(a->base.skills, cd->base_skills, DS_SKILL_COUNT);
        a->base.hp_max    = (int16_t)(12 + 2 * a->base.attrs[DS_ATTR_VIG] + 8);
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
        for (int k = 0; k < 5; ++k) a->base.equip_item[k] = cd->kit_items[k];
        a->base.equip_item[5] = DS_NONE_U16;
    }

    /* Two encounter sentries reset on site entry */
    for (uint8_t f = 5u; f < 7u; ++f) {
        DsActor *e = &vm->actors[f];
        e->is_active = 1u; e->is_foe = 1u;
        snprintf(e->base.name, sizeof(e->base.name), "Ward Sentry %u", (unsigned)(f - 4u));
        e->base.hp = 22; e->base.hp_max = 22;
        e->base.guard = 12; e->base.soak = 1;
        e->base.band = DS_BAND_MID;
        e->material_bits = DS_MAT_CONDUCTIVE;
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

static void refresh_exits(DsWorld *w) {
    w->exit_count = 0u;
    if (!w->planet.loaded || !w->cur_site || !w->cur_space) return;

    uint32_t sid = w->cur_site->site_id;
    uint16_t lid = w->cur_space->level_id;
    uint16_t spc = w->cur_space->space_id;

    for (uint32_t i = 0u; i < w->planet.link_count && w->exit_count < DS_WORLD_MAX_EXITS; ++i) {
        const DsLinkRec *lk = &w->planet.links[i];
        bool fwd = (lk->from_site == sid && lk->from_level == lid && lk->from_space == spc);
        bool rev = (!fwd && lk->back_way != 0xFFu && lk->to_body_id == DS_NONE_U16 &&
                    lk->to_site == sid && lk->to_level == lid && lk->to_space == spc);
        if (!fwd && !rev) continue;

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
        ev->state      = ds_world_link_state(w, lk);

        if (ev->to_body_id != DS_NONE_U16 && ev->to_body_id < w->sys.body_count) {
            const char *bname = ds_bin_str(&w->sys.bin, w->sys.bodies[ev->to_body_id].name, NULL);
            snprintf(ev->dest_label,  sizeof(ev->dest_label),  "Launch -> %s", bname);
            snprintf(ev->coord_label, sizeof(ev->coord_label), "SOLIS:%s:HUB", bname);
        } else if (ev->to_site != sid) {
            char sn[48];
            ds_world_site_label(w, ev->to_site, sn, sizeof(sn));
            snprintf(ev->dest_label,  sizeof(ev->dest_label),  "%s", sn);
            snprintf(ev->coord_label, sizeof(ev->coord_label), "Site %u:L%u", ev->to_site, (unsigned)ev->to_level);
        } else if (ev->to_level != lid) {
            snprintf(ev->dest_label,  sizeof(ev->dest_label),  "Level %u Hub", (unsigned)ev->to_level);
            snprintf(ev->coord_label, sizeof(ev->coord_label), "%s:L%u:S0", w->lex_seg[5], (unsigned)ev->to_level);
        } else {
            const DsSpaceRec *tsp = NULL;
            if (w->cur_level && ev->to_space < w->cur_level->space_count) {
                tsp = &w->planet.spaces[w->cur_level->first_space + ev->to_space];
            }
            ds_world_space_label(w, tsp, ev->dest_label, sizeof(ev->dest_label));
            snprintf(ev->coord_label, sizeof(ev->coord_label), "L%u:S%u", (unsigned)ev->to_level, (unsigned)ev->to_space);
        }
    }
}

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
    for (uint32_t i = 0u; i < p->mech_count; ++i) {
        if (p->mechs[i].site_id == site_id && p->mechs[i].level_id == level_id &&
            p->mechs[i].space_id == space_id) {
            w->cur_mech = &p->mechs[i];
            break;
        }
    }
    w->cur_lock = NULL;
    if (w->cur_site->flags & 0x04u) {
        for (uint32_t i = 0u; i < p->lock_count; ++i) {
            if (p->locks[i].site_id == site_id) {
                w->cur_lock = &p->locks[i];
                break;
            }
        }
    }

    /* Build 9-tier lexical coordinate segments */
    snprintf(w->lex_seg[0], sizeof(w->lex_seg[0]), "SOLIS");
    snprintf(w->lex_seg[1], sizeof(w->lex_seg[1]), "%s",
             ds_bin_str(&w->sys.bin, w->sys.bodies[body_id].name, NULL));
    snprintf(w->lex_seg[2], sizeof(w->lex_seg[2]), "%s",
             w->cur_domain ? ds_bin_str(&p->bin, w->cur_domain->name, NULL) : "DOMAIN");
    snprintf(w->lex_seg[3], sizeof(w->lex_seg[3]), "%s",
             w->cur_zone ? ds_bin_str(&p->bin, w->cur_zone->name, NULL) : "ZONE");
    snprintf(w->lex_seg[4], sizeof(w->lex_seg[4]), "%s",
             w->cur_region ? ds_bin_str(&p->bin, w->cur_region->name, NULL) : "REGION");
    ds_world_site_label(w, site_id, w->lex_seg[5], sizeof(w->lex_seg[5]));
    snprintf(w->lex_seg[6], sizeof(w->lex_seg[6]), "L%u", (unsigned)level_id);
    ds_world_space_label(w, w->cur_space, w->space_name, sizeof(w->space_name));

    snprintf(w->full_coord, sizeof(w->full_coord), "%s:%s:%s:%s:%s:%s:%s:%s",
             w->lex_seg[0], w->lex_seg[1], w->lex_seg[2], w->lex_seg[3],
             w->lex_seg[4], w->lex_seg[5], w->lex_seg[6], w->space_name);

    refresh_exits(w);
    rebuild_clue_prose(w);
    return true;
}

/* =========================================================================
 * Open, Save & Load journey.delta
 * ========================================================================= */

static bool try_load_delta(DsWorld *w, const char *delta_path,
                           uint8_t *out_hero, int8_t *out_x, int8_t *out_y, uint8_t *out_facing) {
    DsBinFile dbin;
    if (ds_bin_open(&dbin, delta_path) != DS_BIN_OK) return false;
    if (dbin.header->file_kind != DS_FILE_DELTA) { ds_bin_close(&dbin); return false; }

    uint32_t mcnt = 0u, hcnt = 0u;
    const DsSaveMeta  *meta   = (const DsSaveMeta  *)ds_bin_section(&dbin, DS_TAG_META, sizeof(DsSaveMeta),  &mcnt);
    const DsHeroState *heroes = (const DsHeroState *)ds_bin_section(&dbin, DS_TAG_PRTY, sizeof(DsHeroState), &hcnt);
    if (!meta || mcnt < 1u || !heroes || hcnt < DS_PARTY_SIZE) {
        ds_bin_close(&dbin);
        return false;
    }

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
        w->vm.actors[i].is_active = 1u;
        w->vm.actors[i].is_foe    = 0u;
    }

    uint32_t cnt = 0u;
    const DsDeltaSpace *dsp = (const DsDeltaSpace *)ds_bin_section(&dbin, DS_TAG_DSPC, sizeof(DsDeltaSpace), &cnt);
    if (dsp) {
        w->dspace_count = (cnt < DS_WORLD_MAX_DSPACES) ? cnt : DS_WORLD_MAX_DSPACES;
        memcpy(w->dspaces, dsp, w->dspace_count * sizeof(DsDeltaSpace));
    }
    const DsDeltaLaw *dlw = (const DsDeltaLaw *)ds_bin_section(&dbin, DS_TAG_DLAW, sizeof(DsDeltaLaw), &cnt);
    if (dlw) {
        w->vm.law_count = (cnt < DS_VM_MAX_LAWS) ? cnt : DS_VM_MAX_LAWS;
        memcpy(w->vm.laws, dlw, w->vm.law_count * sizeof(DsDeltaLaw));
    }
    const DsDeltaTerm *dtm = (const DsDeltaTerm *)ds_bin_section(&dbin, DS_TAG_DTRM, sizeof(DsDeltaTerm), &cnt);
    if (dtm) {
        w->dterm_count = (cnt < DS_WORLD_MAX_DTERMS) ? cnt : DS_WORLD_MAX_DTERMS;
        memcpy(w->dterms, dtm, w->dterm_count * sizeof(DsDeltaTerm));
    }
    const DsVarEntry *dvr = (const DsVarEntry *)ds_bin_section(&dbin, DS_TAG_DVAR, sizeof(DsVarEntry), &cnt);
    if (dvr) {
        w->vm.var_count = (cnt < DS_VM_MAX_VARS) ? cnt : DS_VM_MAX_VARS;
        memcpy(w->vm.vars, dvr, w->vm.var_count * sizeof(DsVarEntry));
    }
    const DsMechStateEntry *dmc = (const DsMechStateEntry *)ds_bin_section(&dbin, DS_TAG_DMCH, sizeof(DsMechStateEntry), &cnt);
    if (dmc) {
        w->vm.mech_state_count = (cnt < DS_VM_MAX_MECHS) ? cnt : DS_VM_MAX_MECHS;
        memcpy(w->vm.mech_states, dmc, w->vm.mech_state_count * sizeof(DsMechStateEntry));
    }
    const DsLinkStateEntry *dlk = (const DsLinkStateEntry *)ds_bin_section(&dbin, DS_TAG_DLNK, sizeof(DsLinkStateEntry), &cnt);
    if (dlk) {
        w->vm.link_count = (cnt < DS_VM_MAX_LINKS) ? cnt : DS_VM_MAX_LINKS;
        memcpy(w->vm.links, dlk, w->vm.link_count * sizeof(DsLinkStateEntry));
    }

    w->has_delta_file = true;
    w->last_save_hash = dbin.header->content_hash;
    ds_bin_close(&dbin);
    return true;
}

int ds_world_save_delta(DsWorld *w, uint8_t focused_hero, int8_t pos_x, int8_t pos_y, uint8_t facing) {
    char dpath[512];
    snprintf(dpath, sizeof(dpath), "%s\\journey.delta", w->sys_dir);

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
    ds_bin_writer_add(&wr, DS_TAG_META, sizeof(DsSaveMeta),       1u,                     &meta,               0u);
    ds_bin_writer_add(&wr, DS_TAG_PRTY, sizeof(DsHeroState),      DS_PARTY_SIZE,          heroes,              0u);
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

bool ds_world_open(DsWorld *w, const char *sys_dir, uint16_t system_id,
                   uint8_t *out_focused_hero, int8_t *out_pos_x, int8_t *out_pos_y, uint8_t *out_facing) {
    memset(w, 0, sizeof(*w));
    snprintf(w->sys_dir, sizeof(w->sys_dir), "%s", sys_dir);
    w->system_id = system_id;

    if (!ds_dl_init(&w->datalog, 256u)) return false;

    char core_path[512], sys_path[512], delta_path[512];
    snprintf(core_path,  sizeof(core_path),  "%s\\core.bin",         sys_dir);
    snprintf(sys_path,   sizeof(sys_path),   "%s\\system-%03u.bin",  sys_dir, (unsigned)system_id);
    snprintf(delta_path, sizeof(delta_path), "%s\\journey.delta",    sys_dir);

    if (!mount_core(&w->core, core_path)) return false;
    if (!mount_system(&w->sys, sys_path)) return false;

    spawn_fresh_party(w);

    uint16_t b = 0u, lv = 0u, sp = 0u;
    uint32_t st = 0u;
    if (try_load_delta(w, delta_path, out_focused_hero, out_pos_x, out_y_unused: out_pos_y, out_facing)) {
        b  = w->vm.party_coord.body_id;
        st = w->vm.party_coord.site_id;
        lv = w->vm.party_coord.level_id;
        sp = w->vm.party_coord.space_id;
    }
    return ds_world_enter(w, b, st, lv, sp);
}

void ds_world_close(DsWorld *w) {
    if (w->planet.loaded) ds_bin_close(&w->planet.bin);
    ds_bin_close(&w->sys.bin);
    ds_bin_close(&w->core.bin);
    ds_dl_free(&w->datalog);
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
    uint16_t dst_body = (ev.to_body_id != DS_NONE_U16) ? ev.to_body_id : w->planet.body_id;
    if (dst_body != w->planet.body_id) {
        if (w->vm.vessel.fuel < (int16_t)ev.squares) {
            snprintf(out_msg, msg_cap, "Insufficient vessel fuel for orbital launch.");
            return false;
        }
        w->vm.vessel.fuel = (int16_t)(w->vm.vessel.fuel - (int16_t)ev.squares);
    }
    if (!ds_world_enter(w, dst_body, ev.to_site, ev.to_level, ev.to_space)) {
        snprintf(out_msg, msg_cap, "Could not mount destination container.");
        return false;
    }
    w->vm.world_ticks += (ev.squares > 0u) ? (uint64_t)ev.squares : 1u;
    snprintf(out_msg, msg_cap, "Arrived at %s (%s).", w->space_name, w->lex_seg[5]);
    return true;
}

bool ds_world_random_drop(DsWorld *w, char *out_msg, size_t msg_cap) {
    if (!w->planet.loaded || w->planet.site_count == 0u) return false;
    uint32_t start = (uint32_t)(ds_vm_rng_next(&w->vm) % (uint64_t)w->planet.site_count);
    for (uint32_t step = 0u; step < w->planet.site_count; ++step) {
        uint32_t sid = (start + step) % w->planet.site_count;
        const DsSiteRec *st = &w->planet.sites[sid];
        if (st->level_count > 0u && st->danger_tier <= 4u) {
            ds_world_enter(w, w->planet.body_id, sid, 0u, 0u);
            snprintf(out_msg, msg_cap, "Random Drop -> %s in %s (%s, Tier %u).",
                     w->lex_seg[5], w->lex_seg[2], w->lex_seg[3], st->tech_tier);
            return true;
        }
    }
    return false;
}

bool ds_world_operate_mech(DsWorld *w, uint8_t hero_idx, char *out_msg, size_t msg_cap) {
    if (!w->cur_mech) {
        snprintf(out_msg, msg_cap, "No physical mechanism in this space.");
        return false;
    }
    DsExecCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.actor_idx = hero_idx;
    DsEffectOp op = { DS_OP_TRIGGER_MECH, DS_TGT_SPACE, 0, 0, (int32_t)w->cur_mech->mech_id, 0, 0 };
    ds_vm_exec(&w->vm, &ctx, &op, 1u);

    /* Persist updated channels for current room and any conduit-coupled rooms */
    DsDeltaSpace *ds = find_or_add_dspace(w, w->planet.body_id, w->cur_site->site_id,
                                          w->cur_space->level_id, w->cur_space->space_id, w->cur_space->ch);
    if (ds) memcpy(ds->ch, w->vm.space_ch, DS_SPACE_CHANNELS);

    for (uint32_t i = 0u; i < w->cur_mech->conduit_count; ++i) {
        const DsConduitEdgeRec *ce = &w->planet.conduits[w->cur_mech->first_conduit + i];
        if (ce->channel_id < DS_SPACE_CHANNELS && w->cur_level && ce->target_space < w->cur_level->space_count) {
            const DsSpaceRec *tsp = &w->planet.spaces[w->cur_level->first_space + ce->target_space];
            DsDeltaSpace *tds = find_or_add_dspace(w, w->planet.body_id, w->cur_site->site_id,
                                                   ce->target_level, ce->target_space, tsp->ch);
            if (tds) {
                int v = (int)tds->ch[ce->channel_id] + (int)ce->delta;
                if (v < 0) v = 0; if (v > 100) v = 100;
                tds->ch[ce->channel_id] = (uint8_t)v;
            }
        }
    }
    refresh_exits(w);
    snprintf(out_msg, msg_cap, "Mechanism #%u cycled -> WTR %u%%, PWR %u%% (saved to delta).",
             w->cur_mech->mech_id, w->vm.space_ch[DS_SPCH_WATER], w->vm.space_ch[DS_SPCH_POWER]);
    return true;
}

bool ds_world_inspect_space(DsWorld *w, uint8_t hero_idx, char *out_msg, size_t msg_cap) {
    (void)hero_idx;
    if (!w->cur_site || !w->cur_space) return false;
    uint32_t added_before = w->dterm_count;

    /* Enroll all site terms into the player's Ledger when inspecting a clue room */
    if (w->cur_lock) {
        uint16_t want_scope = (uint16_t)(w->cur_site->site_id & 0xFFFFu);
        for (uint32_t i = 0u; i < w->planet.term_count; ++i) {
            if (w->planet.terms[i].scope_id == want_scope) {
                enroll_term(w, &w->planet.terms[i]);
            }
        }
        /* If in Cache room 4, also teach the carried law (5601) */
        if (w->cur_space->space_id == 4u) {
            DsExecCtx ctx; memset(&ctx, 0, sizeof(ctx));
            DsEffectOp learn = { DS_OP_LEARN_LAW, DS_TGT_SELF, 0, 2, 5601, 0, 0 };
            ds_vm_exec(&w->vm, &ctx, &learn, 1u);
        }
        rebuild_clue_prose(w);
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
    return get_var(w, 0x80000000u | lock_id) != 0;
}

uint32_t ds_world_lock_attempts(const DsWorld *w, uint32_t lock_id) {
    return (uint32_t)get_var(w, 0x40000000u | lock_id);
}

bool ds_world_submit_lock(DsWorld *w, const int32_t *vals, uint8_t val_count,
                          char *out_msg, size_t msg_cap) {
    if (!w->cur_lock || val_count < w->cur_lock->blank_count) return false;
    uint32_t lid = w->cur_lock->lock_id;
    if (ds_world_lock_is_solved(w, lid)) {
        snprintf(out_msg, msg_cap, "This lock is already settled.");
        return true;
    }

    bool match = true;
    for (uint8_t b = 0u; b < w->cur_lock->blank_count; ++b) {
        if (vals[b] != w->cur_lock->blanks[b].expected_val) { match = false; break; }
    }

    uint32_t att = ds_world_lock_attempts(w, lid);
    if (match) {
        set_var(w, 0x80000000u | lid, 1);
        int32_t pct = 100 - (int32_t)att * 15;
        if (pct < 50) pct = 50;
        int32_t pay = ((int32_t)w->cur_lock->reward_value * pct) / 100;
        w->vm.currency[0] += pay;
        rebuild_clue_prose(w);
        snprintf(out_msg, msg_cap, "Settled true! +%d coin (%d%% payout).", pay, pct);
        return true;
    }

    set_var(w, 0x40000000u | lid, (int32_t)(att + 1u));
    snprintf(out_msg, msg_cap, "The record does not tally. (Attempt %u; -15%% payout)", att + 1u);
    return false;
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

/* ds_vm.c — Coursetome 32-Opcode VM Implementation (C17, Win11 x64)
 *
 * Build library object:
 *   cl /nologo /std:c17 /W4 /WX /c ds_vm.c
 *
 * Build & run integrated self-test (with seed bytecode + Datalog):
 *   cl /nologo /std:c17 /W4 /WX /DDS_VM_SELFTEST ds_vm.c ds_datalog.c coursetome_seed.c /Fe:ds_vm_test.exe
 *   .\ds_vm_test.exe
 */
#include "ds_vm.h"
#include <string.h>
#include <stdio.h>

/* =========================================================================
 * Helpers: Deterministic PRNG (SplitMix64), Clamping, Logging, Delta Lookup
 * ========================================================================= */

static int32_t clamp_i32(int32_t v, int32_t lo, int32_t hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

void ds_vm_init(DsVmState *vm, uint64_t rng_seed) {
    memset(vm, 0, sizeof(*vm));
    vm->rng_state = rng_seed ? rng_seed : 0x9E3779B97F4A7C15ULL;
    vm->space_ch[DS_SPCH_LIGHT]     = 70u;
    vm->space_ch[DS_SPCH_AIR]       = 100u;
    vm->space_ch[DS_SPCH_HEAT]      = 50u;
    vm->space_ch[DS_SPCH_INTEGRITY] = 100u;
}

uint64_t ds_vm_rng_next(DsVmState *vm) {
    uint64_t z = (vm->rng_state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

static int32_t roll_die(DsVmState *vm, uint8_t sides) {
    if (sides <= 1u) return (int32_t)sides;
    return (int32_t)(ds_vm_rng_next(vm) % (uint64_t)sides) + 1;
}

int32_t ds_vm_roll_packed_dice(DsVmState *vm, int32_t packed_dice) {
    uint8_t n = DS_DICE_COUNT(packed_dice);
    uint8_t s = DS_DICE_SIDES(packed_dice);
    int32_t sum = (int32_t)DS_DICE_MOD(packed_dice);
    for (uint8_t i = 0; i < n; ++i) sum += roll_die(vm, s);
    return sum;
}

static void push_log(DsVmState *vm, uint8_t ch, uint8_t op,
                     uint16_t tmpl, int32_t a0, int32_t a1) {
    if (vm->log_count >= DS_VM_MAX_LOG) return;
    DsLogEvent *e = &vm->logs[vm->log_count++];
    e->channel = ch;
    e->op_source = op;
    e->template_id = tmpl;
    e->arg0 = a0;
    e->arg1 = a1;
}

static uint32_t item_materials(const DsVmState *vm, uint16_t item_def_id) {
    if (!vm->item_defs || item_def_id == DS_NONE_U16) return 0u;
    for (uint32_t i = 0; i < vm->item_def_count; ++i) {
        if (vm->item_defs[i].item_def_id == item_def_id) {
            return vm->item_defs[i].material_bits;
        }
    }
    return 0u;
}

uint32_t ds_vm_actor_materials(const DsVmState *vm, uint8_t actor_idx) {
    if (actor_idx >= vm->actor_count) return 0u;
    const DsActor *a = &vm->actors[actor_idx];
    uint32_t bits = a->material_bits;
    for (uint32_t s = 0; s < 6u; ++s) {
        bits |= item_materials(vm, a->base.equip_item[s]);
    }
    /* Party pack items accessible to party members */
    if (!a->is_foe) {
        for (uint32_t i = 0; i < vm->inv_count; ++i) {
            if (vm->inv[i].count > 0u &&
                (vm->inv[i].owner_idx == actor_idx || vm->inv[i].owner_idx == 0xFEu)) {
                bits |= item_materials(vm, vm->inv[i].item_def_id);
            }
        }
    }
    /* Physical space coupling: >=25% Water makes everyone in the space Wet */
    if (vm->space_ch[DS_SPCH_WATER] >= 25u && (bits & DS_MAT_AIRTIGHT) == 0u) {
        bits |= DS_MAT_WET;
    }
    return bits;
}

uint32_t ds_vm_next_level_xp(unsigned level) {
    if (level >= UINT8_MAX) return 0;
    if (level < 3) return 25 * (level + 1);
    unsigned steps = level - 2;
    return steps * (200 + (steps - 1) * 25) / 2;
}

unsigned ds_vm_award_xp(DsHeroState *hero, uint32_t xp) {
    unsigned previous = hero->level;
    hero->xp += xp > UINT32_MAX - hero->xp ? UINT32_MAX - hero->xp : xp;
    uint32_t next;
    while ((next = ds_vm_next_level_xp(hero->level)) != 0 && hero->xp >= next) {
        ++hero->level;
        hero->hp_max += hero->hp_max <= INT16_MAX - 4 ? 4 : INT16_MAX - hero->hp_max;
        hero->focus_max += hero->focus_max <= INT16_MAX - 2 ? 2 : INT16_MAX - hero->focus_max;
    }
    return hero->level - previous;
}

unsigned ds_vm_skill_level(unsigned skill) {
    switch (skill) {
    case DS_SK_STEALTH: case DS_SK_PILOT: case DS_SK_MECHANISMS:
    case DS_SK_PHYSICK: case DS_SK_BROKER: case DS_SK_COMMAND:
        return 1;
    default:
        return 0;
    }
}

unsigned ds_vm_skill_rank(const DsHeroState *hero, unsigned skill) {
    return skill < DS_SKILL_COUNT && hero->level >= ds_vm_skill_level(skill) ? hero->skills[skill] : 0;
}

bool ds_vm_available(const DsVmState *vm, uint8_t index) {
    if (index >= vm->actor_count || index >= DS_PARTY_SIZE) return false;
    const DsActor *a = &vm->actors[index];
    return a->is_active && !a->is_foe && a->base.hp > 0 && !(a->base.cond_mask & DS_COND_DOWNED);
}

uint8_t ds_vm_pick_specialist(const DsVmState *vm, uint8_t attr_id,
                              uint8_t skill_id, int8_t *out_assist_edge) {
    uint8_t best_idx = UINT8_MAX;
    int32_t best_score = -999;
    uint8_t qualified = 0u;
    uint8_t limit = (vm->actor_count < DS_PARTY_SIZE) ? vm->actor_count : DS_PARTY_SIZE;

    for (uint8_t i = 0; i < limit; ++i) {
        const DsActor *a = &vm->actors[i];
        if (!ds_vm_available(vm, i)) continue;
        int32_t attr = (attr_id < DS_ATTR_COUNT) ? (int32_t)a->base.attrs[attr_id] : 0;
        int32_t skil = (int32_t)ds_vm_skill_rank(&a->base, skill_id);
        int32_t sc = attr + skil - (int32_t)a->base.strain;
        if (skil >= 2) ++qualified;
        if (best_idx == UINT8_MAX || sc > best_score || (sc == best_score && skill_id < DS_SKILL_COUNT &&
                               skil > (int32_t)ds_vm_skill_rank(&vm->actors[best_idx].base, skill_id))) {
            best_score = sc;
            best_idx = i;
        }
    }
    if (out_assist_edge) *out_assist_edge = (qualified >= 2u) ? 1 : 0;
    return best_idx;
}

static DsStandingEntry *get_or_add_standing(DsVmState *vm, uint16_t faction_id) {
    for (uint32_t i = 0; i < vm->standing_count; ++i) {
        if (vm->standings[i].faction_id == faction_id) return &vm->standings[i];
    }
    if (vm->standing_count >= DS_VM_MAX_FACTIONS) return NULL;
    DsStandingEntry *s = &vm->standings[vm->standing_count++];
    memset(s, 0, sizeof(*s));
    s->faction_id = faction_id;
    return s;
}

static DsVarEntry *get_or_add_var(DsVmState *vm, uint32_t var_id) {
    for (uint32_t i = 0; i < vm->var_count; ++i) {
        if (vm->vars[i].var_id == var_id) return &vm->vars[i];
    }
    if (vm->var_count >= DS_VM_MAX_VARS) return NULL;
    DsVarEntry *v = &vm->vars[vm->var_count++];
    v->var_id = var_id;
    v->value = 0;
    return v;
}

static void set_link_state(DsVmState *vm, uint32_t link_id, uint8_t state) {
    for (uint32_t i = 0; i < vm->link_count; ++i) {
        if (vm->links[i].body_id == vm->party_coord.body_id && vm->links[i].link_id == link_id) {
            vm->links[i].state = state;
            ++vm->link_revision;
            return;
        }
    }
    if (vm->link_count < DS_VM_MAX_LINKS) {
        DsLinkStateEntry *e = &vm->links[vm->link_count++];
        e->body_id = vm->party_coord.body_id;
        e->link_id = link_id;
        e->state = state;
        ++vm->link_revision;
    }
}

static DsMechStateEntry *get_or_add_mech_state(DsVmState *vm, const DsMechanismRec *m) {
    for (uint32_t i = 0; i < vm->mech_state_count; ++i) {
        if (vm->mech_states[i].body_id == vm->party_coord.body_id &&
            vm->mech_states[i].mech_id == m->mech_id) return &vm->mech_states[i];
    }
    if (vm->mech_state_count >= DS_VM_MAX_MECHS) return NULL;
    DsMechStateEntry *ms = &vm->mech_states[vm->mech_state_count++];
    ms->body_id = vm->party_coord.body_id;
    ms->mech_id = m->mech_id;
    ms->state = m->init_state;
    ms->jammed = 0u;
    return ms;
}

/* =========================================================================
 * Target Resolution
 * ========================================================================= */

static uint32_t collect_targets(const DsVmState *vm, const DsExecCtx *ctx,
                                uint8_t selector, uint8_t out_idx[DS_VM_MAX_ACTORS]) {
    uint32_t n = 0u;
    if (ctx->actor_idx >= vm->actor_count) return 0u;
    const DsActor *actor = &vm->actors[ctx->actor_idx];
    uint8_t ref_band = (ctx->target_idx < vm->actor_count)
                       ? vm->actors[ctx->target_idx].base.band
                       : actor->base.band;

    switch (selector) {
        case DS_TGT_SELF:
            out_idx[n++] = ctx->actor_idx;
            break;
        case DS_TGT_CHOSEN:
            if (ctx->target_idx < vm->actor_count) out_idx[n++] = ctx->target_idx;
            break;
        case DS_TGT_TRIGGERING:
            if (ctx->triggering_idx < vm->actor_count) out_idx[n++] = ctx->triggering_idx;
            break;
        case DS_TGT_BAND_ALLIES:
            for (uint8_t i = 0; i < vm->actor_count; ++i) {
                if (vm->actors[i].is_active && vm->actors[i].is_foe == actor->is_foe &&
                    vm->actors[i].base.band == actor->base.band) {
                    out_idx[n++] = i;
                }
            }
            break;
        case DS_TGT_BAND_FOES:
            for (uint8_t i = 0; i < vm->actor_count; ++i) {
                if (vm->actors[i].is_active && vm->actors[i].is_foe != actor->is_foe &&
                    vm->actors[i].base.band == ref_band) {
                    out_idx[n++] = i;
                }
            }
            break;
        case DS_TGT_ALL_ALLIES:
            for (uint8_t i = 0; i < vm->actor_count; ++i) {
                if (vm->actors[i].is_active && vm->actors[i].is_foe == actor->is_foe) {
                    out_idx[n++] = i;
                }
            }
            break;
        case DS_TGT_ALL_FOES:
            for (uint8_t i = 0; i < vm->actor_count; ++i) {
                if (vm->actors[i].is_active && vm->actors[i].is_foe != actor->is_foe) {
                    out_idx[n++] = i;
                }
            }
            break;
        default:
            break;
    }
    return n;
}

/* =========================================================================
 * Core Mechanics Subroutines
 * ========================================================================= */

static int32_t apply_damage(DsVmState *vm, DsActor *tgt, int32_t raw_dmg,
                            uint8_t dmg_type, int32_t pierce_flags) {
    if (raw_dmg < 0) raw_dmg = 0;
    int32_t dmg = raw_dmg;

    if ((pierce_flags & 0x02) == 0 && dmg_type < 16u &&
        (tgt->resist_mask & (1u << dmg_type))) {
        dmg /= 2;
    }
    if ((pierce_flags & 0x01) == 0) {
        dmg -= (int32_t)tgt->base.soak;
        if (dmg < 0) dmg = 0;
    }
    if (tgt->temp_ward > 0 && dmg > 0) {
        int32_t absorbed = (dmg < (int32_t)tgt->temp_ward) ? dmg : (int32_t)tgt->temp_ward;
        tgt->temp_ward = (int16_t)(tgt->temp_ward - absorbed);
        dmg -= absorbed;
    }
    tgt->base.hp = (int16_t)clamp_i32((int32_t)tgt->base.hp - dmg, 0, (int32_t)tgt->base.hp_max);
    if (tgt->base.hp == 0) {
        tgt->base.cond_mask |= DS_COND_DOWNED;
    }
    push_log(vm, 1u, DS_OP_DEAL_DAMAGE, (uint16_t)dmg_type, dmg, (int32_t)tgt->base.hp);
    return dmg;
}

static void apply_space_delta(DsVmState *vm, uint8_t ch_id, int32_t delta) {
    if (ch_id >= DS_SPACE_CHANNELS) return;
    int32_t next = clamp_i32((int32_t)vm->space_ch[ch_id] + delta, 0, 100);
    vm->space_ch[ch_id] = (uint8_t)next;
    /* Coupled rule: wet/flooded rooms automatically impose Drag on unshielded Tech */
    if (ch_id == DS_SPCH_WATER) {
        if (next >= 50 && vm->channel_rule[DS_CH_TECH] == 0u) {
            vm->channel_rule[DS_CH_TECH] = 1u; /* Drag */
        } else if (next < 25 && vm->channel_rule[DS_CH_TECH] == 1u &&
                   vm->channel_rule_turns[DS_CH_TECH] == 0u) {
            vm->channel_rule[DS_CH_TECH] = 0u; /* Restored */
        }
    }
    push_log(vm, 0u, DS_OP_MOD_SPACE_STATE, (uint16_t)ch_id, delta, next);
}

static void exec_roll_test(DsVmState *vm, DsExecCtx *ctx, const DsEffectOp *op) {
    DsActor *actor = &vm->actors[ctx->actor_idx];
    uint8_t attr_id  = op->sub_op;
    uint8_t skill_id = (uint8_t)op->a;
    if (!actor->is_foe && actor->base.level < ds_vm_skill_level(skill_id)) {
        ctx->outcome = DS_OUT_FAIL;
        ctx->margin = -10;
        ctx->last_value = 0;
        return;
    }

    /* Check channel suppression */
    int8_t net_edge = (int8_t)(ctx->roll_edge + actor->queued_edge);
    if (ctx->active_channel < 3u) {
        uint8_t rule = vm->channel_rule[ctx->active_channel];
        if (rule == 2u) { /* Suppressed */
            ctx->outcome = DS_OUT_FAIL;
            ctx->margin = -10;
            ctx->roll_edge = 0;
            actor->queued_edge = 0;
            actor->queued_flat = 0;
            return;
        }
        if (rule == 1u) net_edge -= 1;
        if (rule == 3u) net_edge += 1;
    }

    int32_t dc = op->b;
    if (dc == 0) {
        if (op->target == DS_TGT_CHOSEN && ctx->target_idx < vm->actor_count) {
            dc = (int32_t)vm->actors[ctx->target_idx].base.guard;
        } else {
            dc = 14;
        }
    }

    int32_t d1 = roll_die(vm, 10u);
    int32_t d2 = roll_die(vm, 10u);
    int32_t kept_a = d1, kept_b = d2;

    if (net_edge != 0) {
        int32_t d3 = roll_die(vm, 10u);
        int32_t arr[3] = { d1, d2, d3 };
        if (arr[0] > arr[1]) { int32_t t = arr[0]; arr[0] = arr[1]; arr[1] = t; }
        if (arr[1] > arr[2]) { int32_t t = arr[1]; arr[1] = arr[2]; arr[2] = t; }
        if (arr[0] > arr[1]) { int32_t t = arr[0]; arr[0] = arr[1]; arr[1] = t; }
        if (net_edge > 0) { kept_a = arr[1]; kept_b = arr[2]; }
        else              { kept_a = arr[0]; kept_b = arr[1]; }
    }

    int32_t attr_v  = (attr_id  < DS_ATTR_COUNT)  ? (int32_t)actor->base.attrs[attr_id]   : 0;
    int32_t skill_v = (skill_id < DS_SKILL_COUNT) ? (int32_t)actor->base.skills[skill_id] : 0;
    int32_t total   = kept_a + kept_b + attr_v + skill_v - (int32_t)actor->base.strain + (int32_t)actor->queued_flat;
    bool doubles    = (kept_a == kept_b);

    ctx->margin = (int16_t)(total - dc);
    ctx->last_value = total;
    if (total >= dc) {
        ctx->outcome = doubles ? DS_OUT_BREAKTHROUGH : DS_OUT_SUCCESS;
    } else {
        ctx->outcome = doubles ? DS_OUT_MISHAP : DS_OUT_FAIL;
    }

    ctx->roll_edge = 0;
    actor->queued_edge = 0;
    actor->queued_flat = 0;
    push_log(vm, 1u, DS_OP_ROLL_TEST, (uint16_t)ctx->outcome, total, dc);
}

/* =========================================================================
 * Main 32-Opcode Dispatch Loop
 * ========================================================================= */

bool ds_vm_exec(DsVmState *vm, DsExecCtx *ctx,
                const DsEffectOp *ops, uint32_t op_count) {
    if (!vm || !ctx || !ops || ctx->actor_idx >= vm->actor_count) return false;

    uint8_t tgts[DS_VM_MAX_ACTORS];

    for (uint32_t pc = 0u; pc < op_count; ++pc) {
        const DsEffectOp *op = &ops[pc];

        switch (op->opcode) {
            /* ---- Group A: Checks & Flow ---- */
            case DS_OP_ROLL_TEST:
                exec_roll_test(vm, ctx, op);
                break;

            case DS_OP_GATE_ACTOR: {
                uint32_t nt = collect_targets(vm, ctx, op->target, tgts);
                bool pass = false;
                if (nt > 0u) {
                    const DsActor *t = &vm->actors[tgts[0]];
                    switch (op->sub_op) {
                        case 0u: { /* Pool >= b */
                            int32_t v = (op->a == DS_POOL_HEALTH) ? t->base.hp :
                                        (op->a == DS_POOL_FOCUS)  ? t->base.focus :
                                        (op->a == DS_POOL_STRAIN) ? t->base.strain : t->temp_ward;
                            pass = (v >= op->b);
                            break;
                        }
                        case 1u: /* HasCondition */
                            pass = (t->base.cond_mask & (uint32_t)op->a) != 0u;
                            break;
                        case 2u: /* HasMaterialBit */
                            pass = (ds_vm_actor_materials(vm, tgts[0]) & (uint32_t)op->a) != 0u;
                            break;
                        case 3u: /* TechFamTier >= a */
                            pass = (int32_t)t->base.tech_fam_tier >= op->a;
                            break;
                        case 4u: /* InBand == a */
                            pass = (int32_t)t->base.band == op->a;
                            break;
                        default:
                            break;
                    }
                }
                ctx->outcome = pass ? DS_OUT_SUCCESS : DS_OUT_FAIL;
                break;
            }

            case DS_OP_GATE_WORLD: {
                bool pass = false;
                switch (op->sub_op) {
                    case 0u: /* SpaceChannel[a] >= b */
                        if (op->a >= 0 && op->a < (int32_t)DS_SPACE_CHANNELS) {
                            pass = (int32_t)vm->space_ch[op->a] >= op->b;
                        }
                        break;
                    case 1u: /* HasLaw a */
                        for (uint32_t i = 0; i < vm->law_count; ++i) {
                            if (vm->laws[i].law_id == (uint32_t)op->a && vm->laws[i].status >= (uint8_t)op->b) {
                                pass = true; break;
                            }
                        }
                        break;
                    case 2u: /* HasContradiction in Datalog */
                        if (vm->datalog) {
                            DsContradiction c;
                            pass = ds_dl_find_contradictions(vm->datalog, &c, 1u) > 0u;
                        }
                        break;
                    case 3u: { /* Standing[a] >= b */
                        DsStandingEntry *s = get_or_add_standing(vm, (uint16_t)op->a);
                        pass = (s && (int32_t)s->standing >= op->b);
                        break;
                    }
                    case 4u: { /* DeltaVar[a] >= b */
                        DsVarEntry *v = get_or_add_var(vm, (uint32_t)op->a);
                        pass = (v && v->value >= op->b);
                        break;
                    }
                    default:
                        break;
                }
                ctx->outcome = pass ? DS_OUT_SUCCESS : DS_OUT_FAIL;
                break;
            }

            case DS_OP_SKIP_IF_NOT:
                if ((ctx->outcome & op->sub_op) == 0u && op->a > 0) {
                    pc += (uint32_t)op->a;
                }
                break;

            case DS_OP_MOD_ROLL: {
                uint32_t nt = collect_targets(vm, ctx, op->target, tgts);
                for (uint32_t i = 0; i < nt; ++i) {
                    DsActor *t = &vm->actors[tgts[i]];
                    t->queued_edge = (int8_t)clamp_i32((int32_t)t->queued_edge + op->a, -3, 3);
                    t->queued_flat = (int8_t)clamp_i32((int32_t)t->queued_flat + op->b, -10, 10);
                }
                break;
            }

            /* ---- Group B: Combat & Vitals ---- */
            case DS_OP_DEAL_DAMAGE: {
                uint32_t nt = collect_targets(vm, ctx, op->target, tgts);
                int32_t total_net = 0;
                const DsActor *src = &vm->actors[ctx->actor_idx];
                int32_t scale = (op->c >= 0 && op->c < (int32_t)DS_ATTR_COUNT)
                                ? (int32_t)src->base.attrs[op->c] / 2
                                : 0;
                for (uint32_t i = 0; i < nt; ++i) {
                    int32_t raw = ds_vm_roll_packed_dice(vm, op->a) + scale;
                    if (ctx->outcome == DS_OUT_BREAKTHROUGH) raw += 4;
                    total_net += apply_damage(vm, &vm->actors[tgts[i]], raw, op->sub_op, op->b);
                }
                ctx->last_value = total_net;
                break;
            }

            case DS_OP_HEAL_VITAL: {
                uint32_t nt = collect_targets(vm, ctx, op->target, tgts);
                int32_t amt = (op->flags & 0x02u)
                              ? (ctx->last_value * op->b) / 100
                              : ds_vm_roll_packed_dice(vm, op->a);
                for (uint32_t i = 0; i < nt; ++i) {
                    DsActor *t = &vm->actors[tgts[i]];
                    if (op->sub_op == DS_POOL_HEALTH) {
                        t->base.hp = (int16_t)clamp_i32((int32_t)t->base.hp + amt, 0, (int32_t)t->base.hp_max);
                    } else if (op->sub_op == DS_POOL_FOCUS) {
                        t->base.focus = (int16_t)clamp_i32((int32_t)t->base.focus + amt, 0, (int32_t)t->base.focus_max);
                    }
                }
                ctx->last_value = amt;
                break;
            }

            case DS_OP_MOD_POOL: {
                uint32_t nt = collect_targets(vm, ctx, op->target, tgts);
                for (uint32_t i = 0; i < nt; ++i) {
                    DsActor *t = &vm->actors[tgts[i]];
                    switch (op->sub_op) {
                        case DS_POOL_HEALTH:
                            t->base.hp = (int16_t)clamp_i32((int32_t)t->base.hp + op->a, 0, (int32_t)t->base.hp_max);
                            break;
                        case DS_POOL_FOCUS:
                            t->base.focus = (int16_t)clamp_i32((int32_t)t->base.focus + op->a, 0, (int32_t)t->base.focus_max);
                            break;
                        case DS_POOL_STRAIN:
                            t->base.strain = (uint8_t)clamp_i32((int32_t)t->base.strain + op->a, 0, 6);
                            break;
                        case DS_POOL_AP:
                            t->base.ap = (uint8_t)clamp_i32((int32_t)t->base.ap + op->a, 0, 4);
                            break;
                        case DS_POOL_REFLEX:
                            t->base.reflex = (uint8_t)clamp_i32((int32_t)t->base.reflex + op->a, 0, 2);
                            break;
                        case DS_POOL_TEMP_WARD:
                            t->temp_ward = (int16_t)clamp_i32((int32_t)t->temp_ward + op->a, 0, 100);
                            break;
                        default:
                            break;
                    }
                }
                if (op->target == DS_TGT_VESSEL) {
                    if (op->sub_op == DS_POOL_HULL)   vm->vessel.hull   = (int16_t)clamp_i32(vm->vessel.hull   + op->a, 0, vm->vessel.hull_max);
                    if (op->sub_op == DS_POOL_FUEL)   vm->vessel.fuel   = (int16_t)clamp_i32(vm->vessel.fuel   + op->a, 0, vm->vessel.fuel_max);
                    if (op->sub_op == DS_POOL_SUPPLY) vm->vessel.supply = (int16_t)clamp_i32(vm->vessel.supply + op->a, 0, vm->vessel.supply_max);
                }
                break;
            }

            case DS_OP_APPLY_COND: {
                uint32_t nt = collect_targets(vm, ctx, op->target, tgts);
                if (op->sub_op < 12u) {
                    uint32_t bit = 1u << op->sub_op;
                    for (uint32_t i = 0; i < nt; ++i) {
                        DsActor *t = &vm->actors[tgts[i]];
                        t->base.cond_mask |= bit;
                        if ((uint8_t)op->a > t->cond_turns[op->sub_op]) {
                            t->cond_turns[op->sub_op] = (uint8_t)op->a;
                        }
                    }
                }
                break;
            }

            case DS_OP_CLEAR_COND: {
                uint32_t nt = collect_targets(vm, ctx, op->target, tgts);
                for (uint32_t i = 0; i < nt; ++i) {
                    DsActor *t = &vm->actors[tgts[i]];
                    int32_t left = (op->b > 0) ? op->b : 12;
                    for (uint32_t bit_i = 0; bit_i < 12u && left > 0; ++bit_i) {
                        uint32_t bit = 1u << bit_i;
                        if ((t->base.cond_mask & bit) && ((uint32_t)op->a & bit)) {
                            t->base.cond_mask &= ~bit;
                            t->cond_turns[bit_i] = 0u;
                            --left;
                        }
                    }
                }
                break;
            }

            case DS_OP_SHIFT_BAND: {
                uint32_t nt = collect_targets(vm, ctx, op->target, tgts);
                for (uint32_t i = 0; i < nt; ++i) {
                    DsActor *t = &vm->actors[tgts[i]];
                    if (op->sub_op == 1u) { /* Swap with actor */
                        uint8_t tmp = t->base.band;
                        t->base.band = vm->actors[ctx->actor_idx].base.band;
                        vm->actors[ctx->actor_idx].base.band = tmp;
                    } else {
                        int32_t nb = clamp_i32((int32_t)t->base.band - op->a, 0, 2);
                        t->base.band = (uint8_t)nb;
                    }
                }
                break;
            }

            case DS_OP_INTERCEPT: {
                int32_t rem = ctx->last_value - op->a;
                if (rem < 0) rem = 0;
                int32_t redirected = (rem * op->b) / 100;
                ctx->last_value = rem - redirected;
                if (redirected > 0) {
                    apply_damage(vm, &vm->actors[ctx->actor_idx], redirected, DS_DMG_BLUNT, 0);
                }
                break;
            }

            /* ---- Group C: Coupled Physical Space & Materials ---- */
            case DS_OP_MOD_SPACE_STATE:
                apply_space_delta(vm, op->sub_op, op->a);
                break;

            case DS_OP_TRIGGER_MECH: {
                const DsMechanismRec *m = NULL;
                uint32_t id = (uint32_t)op->a;
                if (id < vm->mech_count && vm->mechs[id].mech_id == id) {
                    m = &vm->mechs[id];
                } else {
                    for (uint32_t i = 0; i < vm->mech_count; ++i) {
                        if (vm->mechs[i].mech_id == id) { m = &vm->mechs[i]; break; }
                    }
                }
                if (!m) { ctx->outcome = DS_OUT_FAIL; break; }
                DsMechStateEntry *ms = get_or_add_mech_state(vm, m);
                if (!ms || ms->jammed) { ctx->outcome = DS_OUT_FAIL; break; }

                if (op->sub_op == 3u) { ms->jammed = 1u; break; }
                uint8_t sc = (m->state_count > 0u) ? m->state_count : 2u;
                if (op->sub_op == 0u)      ms->state = (uint8_t)((ms->state + 1u) % sc);
                else if (op->sub_op == 1u) ms->state = (uint8_t)((ms->state + (uint8_t)op->b) % sc);
                else if (op->sub_op == 2u) ms->state = (uint8_t)((uint32_t)op->b % sc);

                for (uint32_t i = 0; i < m->conduit_count; ++i) {
                    uint32_t ci = m->first_conduit + i;
                    if (ci >= vm->conduit_count) break;
                    const DsConduitEdgeRec *ce = &vm->conduits[ci];
                    if (ce->trigger_state != ms->state) continue;
                    if (ce->channel_id == 6u) {
                        set_link_state(vm, ce->target_link_id, (uint8_t)ce->delta);
                    } else if (ce->target_level == vm->party_coord.level_id &&
                               ce->target_space == vm->party_coord.space_id) {
                        apply_space_delta(vm, ce->channel_id, (int32_t)ce->delta);
                    }
                }
                ctx->last_value = ms->state; /* World layer handles other rooms for this state. */
                ctx->outcome = DS_OUT_SUCCESS;
                break;
            }

            case DS_OP_REACT_MATERIAL: {
                uint32_t nt = collect_targets(vm, ctx, op->target, tgts);
                int32_t hits = 0;
                for (uint32_t i = 0; i < nt; ++i) {
                    uint32_t mats = ds_vm_actor_materials(vm, tgts[i]);
                    if ((mats & (uint32_t)op->a) == 0u) continue;
                    ++hits;
                    if (op->sub_op == 0u) {
                        int32_t raw = ds_vm_roll_packed_dice(vm, op->b);
                        apply_damage(vm, &vm->actors[tgts[i]], raw, (uint8_t)op->c, 0);
                    } else if (op->sub_op == 1u && op->c >= 0 && op->c < 12) {
                        vm->actors[tgts[i]].base.cond_mask |= (1u << (uint32_t)op->c);
                        vm->actors[tgts[i]].cond_turns[op->c] = (uint8_t)((op->b > 0) ? op->b : 1);
                    }
                }
                ctx->last_value = hits;
                break;
            }

            case DS_OP_SPAWN_HAZARD:
                if (vm->hazard_count < DS_VM_MAX_HAZARDS) {
                    DsHazard *hz = &vm->hazards[vm->hazard_count++];
                    hz->hazard_id = op->sub_op;
                    hz->duration  = (uint8_t)op->a;
                    hz->potency   = (uint8_t)op->b;
                    hz->band_mask = (uint8_t)op->c;
                }
                break;

            case DS_OP_SET_CHANNEL_RULE:
                if (op->sub_op < 3u) {
                    vm->channel_rule[op->sub_op]       = (uint8_t)op->a;
                    vm->channel_rule_turns[op->sub_op] = (uint8_t)op->b;
                }
                break;

            /* ---- Group D: Knowledge & World Deltas ---- */
            case DS_OP_RECORD_FACT:
                ctx->outcome = DS_OUT_FAIL;
                if (vm->datalog && vm->atoms && (uint32_t)op->a < vm->atom_count) {
                    DsAtomRec copy = vm->atoms[op->a];
                    copy.epistemic_tag = op->sub_op;
                    if (ds_dl_add_fact(vm->datalog, &copy)) ctx->outcome = DS_OUT_SUCCESS;
                }
                break;

            case DS_OP_LEARN_LAW: {
                DsDeltaLaw *law = NULL;
                for (uint32_t i = 0; i < vm->law_count; ++i) {
                    if (vm->laws[i].law_id == (uint32_t)op->a) {
                        law = &vm->laws[i];
                        break;
                    }
                }
                if (law && law->status >= op->sub_op) {
                    ctx->outcome = DS_OUT_DUPLICATE;
                    ctx->last_value = 0;
                } else if (!law && vm->law_count >= DS_VM_MAX_LAWS) {
                    ctx->outcome = DS_OUT_FAIL;
                    ctx->last_value = 0;
                } else {
                    if (!law) {
                        law = &vm->laws[vm->law_count++];
                        law->learned_at = vm->party_coord;
                        law->law_id = (uint32_t)op->a;
                        law->origin_body = vm->party_coord.body_id;
                        law->flags = 0u;
                    }
                    law->status = op->sub_op;
                    ctx->outcome = DS_OUT_SUCCESS;
                    ctx->last_value = 1;
                }
                push_log(vm, 2u, DS_OP_LEARN_LAW, (uint16_t)ctx->outcome, op->a, ctx->last_value);
                break;
            }

            case DS_OP_DECODE_TECH: {
                uint8_t limit = (vm->actor_count < DS_PARTY_SIZE) ? vm->actor_count : DS_PARTY_SIZE;
                for (uint8_t i = 0; i < limit; ++i) {
                    if (vm->actors[i].base.tech_fam_tier < 7u) {
                        vm->actors[i].base.tech_fam_tier++;
                    }
                    if (op->b > 0) ds_vm_award_xp(&vm->actors[i].base, (uint32_t)op->b);
                }
                break;
            }

            case DS_OP_SET_LINK_STATE:
                set_link_state(vm, (uint32_t)op->a, op->sub_op);
                break;

            case DS_OP_SET_DELTA_VAR: {
                DsVarEntry *v = get_or_add_var(vm, (uint32_t)op->a);
                if (v) {
                    if (op->sub_op == 0u)      v->value = op->b;
                    else if (op->sub_op == 1u) v->value += op->b;
                    else if (op->sub_op == 2u) v->value = 0;
                }
                break;
            }

            /* ---- Group E: Societies, Factions & Brokerage ---- */
            case DS_OP_MOD_STANDING: {
                DsStandingEntry *s = get_or_add_standing(vm, (uint16_t)op->a);
                if (s) {
                    s->standing = (int16_t)clamp_i32((int32_t)s->standing + op->b, -100, 100);
                    s->debt = (int16_t)clamp_i32((int32_t)s->debt + op->c, -1000, 1000);
                }
                if (op->sub_op == 1u && vm->factions) {
                    for (uint32_t i = 0; i < vm->faction_count; ++i) {
                        if (vm->factions[i].faction_id == (uint16_t)op->a &&
                            vm->factions[i].rival_faction_id != DS_NONE_U16) {
                            DsStandingEntry *r = get_or_add_standing(vm, vm->factions[i].rival_faction_id);
                            if (r) r->standing = (int16_t)clamp_i32((int32_t)r->standing - (op->b / 2), -100, 100);
                            break;
                        }
                    }
                }
                break;
            }

            case DS_OP_MOD_ATTITUDE: {
                DsStandingEntry *s = get_or_add_standing(vm, (uint16_t)op->a);
                if (s) s->attitude = (int8_t)clamp_i32((int32_t)s->attitude + op->b, -2, 2);
                break;
            }

            case DS_OP_BROKER_FACT: {
                const DsSocietyRec *soc = &vm->active_society;
                uint16_t fid = (op->b > 0) ? (uint16_t)op->b : ctx->target_faction_id;
                DsStandingEntry *st = get_or_add_standing(vm, fid);
                int32_t st_delta = 0;
                int32_t pay = 0;

                switch (op->sub_op) {
                    case 0u:
                        st_delta = 10 + (int32_t)soc->val_order * 4 - (int32_t)soc->val_secrecy * 4;
                        pay = 50 * (op->c + 1);
                        break;
                    case 1u:
                        st_delta = -15 + (int32_t)soc->val_mercantile * 4;
                        pay = (soc->val_mercantile >= 0) ? (90 * (op->c + 1)) : 0;
                        break;
                    case 2u:
                        st_delta = 5 + (int32_t)soc->val_secrecy * 5 + (int32_t)soc->val_mercantile * 3;
                        pay = 75 * (op->c + 1) + (int32_t)(soc->val_secrecy + 3) * 15;
                        break;
                    case 3u:
                        st_delta = 8 + (int32_t)soc->val_secrecy * 5 + (int32_t)soc->val_tradition * 3;
                        pay = 40 * (op->c + 1);
                        break;
                    default:
                        break;
                }
                if (st) {
                    st->standing = (int16_t)clamp_i32((int32_t)st->standing + st_delta, -100, 100);
                    if (st_delta <= -20) st->attitude = -2;
                }
                if (soc->currency_id < DS_VM_MAX_CURRENCIES && pay > 0) {
                    vm->currency[soc->currency_id] += pay;
                }
                ctx->last_value = pay;
                ctx->outcome = (pay > 0 || st_delta > 0) ? DS_OUT_SUCCESS : DS_OUT_FAIL;
                push_log(vm, 2u, DS_OP_BROKER_FACT, op->sub_op, st_delta, pay);
                break;
            }

            case DS_OP_MOD_CURRENCY:
                if (op->sub_op < DS_VM_MAX_CURRENCIES) {
                    int32_t nv = vm->currency[op->sub_op] + op->a;
                    vm->currency[op->sub_op] = (nv < 0) ? 0 : nv;
                }
                break;

            case DS_OP_MOD_INVENTORY: {
                uint8_t owner = (op->sub_op == 0u) ? 0xFEu :
                                (op->sub_op == 2u) ? 0xFFu : ctx->actor_idx;
                bool found = false;
                for (uint32_t i = 0; i < vm->inv_count; ++i) {
                    if (vm->inv[i].item_def_id == (uint16_t)op->a && vm->inv[i].owner_idx == owner) {
                        int32_t nc = (int32_t)vm->inv[i].count + op->b;
                        vm->inv[i].count = (uint16_t)((nc < 0) ? 0 : nc);
                        found = true;
                        break;
                    }
                }
                if (!found && op->b > 0 && vm->inv_count < DS_VM_MAX_INV) {
                    DsInvSlot *sl = &vm->inv[vm->inv_count++];
                    memset(sl, 0, sizeof(*sl));
                    sl->item_def_id = (uint16_t)op->a;
                    sl->count = (uint16_t)op->b;
                    sl->owner_idx = owner;
                }
                break;
            }

            /* ---- Group F: Traversal, Vessels & Rest ---- */
            case DS_OP_MOVE_PARTY:
                vm->party_coord.space_id = (uint16_t)op->a;
                vm->world_ticks += 1u;
                push_log(vm, 0u, DS_OP_MOVE_PARTY, op->sub_op, op->a, 0);
                break;

            case DS_OP_MOVE_VESSEL:
                vm->vessel.route_node_id = (uint32_t)op->a;
                vm->vessel.fuel   = (int16_t)clamp_i32(vm->vessel.fuel   - op->b, 0, vm->vessel.fuel_max);
                vm->vessel.supply = (int16_t)clamp_i32(vm->vessel.supply - op->c, 0, vm->vessel.supply_max);
                vm->world_ticks += 4u;
                break;

            case DS_OP_MOD_VESSEL_SYS:
                if (op->sub_op < 6u) {
                    vm->vessel.sys[op->sub_op] = (uint8_t)clamp_i32((int32_t)vm->vessel.sys[op->sub_op] + op->a, 0, 100);
                    vm->vessel.power[op->sub_op] = (int8_t)clamp_i32((int32_t)vm->vessel.power[op->sub_op] + op->b, -10, 10);
                }
                break;

            case DS_OP_APPLY_REST: {
                if (op->b < 0 || vm->vessel.supply < op->b) {
                    ctx->outcome = DS_OUT_FAIL;
                    break;
                }
                uint8_t limit = (vm->actor_count < DS_PARTY_SIZE) ? vm->actor_count : DS_PARTY_SIZE;
                for (uint8_t i = 0; i < limit; ++i) {
                    DsActor *h = &vm->actors[i];
                    if (!h->is_active || h->is_foe) continue;
                    h->base.focus = h->base.focus_max;
                    if (op->sub_op == 1u) {
                        h->base.hp = h->base.hp_max;
                        h->base.cond_mask &= ~DS_COND_DOWNED;
                        h->base.strain = (uint8_t)clamp_i32((int32_t)h->base.strain - ((op->a > 0) ? op->a : 2), 0, 6);
                    } else {
                        int32_t heal = h->base.hp_max / 3;
                        h->base.hp = (int16_t)clamp_i32((int32_t)h->base.hp + heal, 0, (int32_t)h->base.hp_max);
                        h->base.strain = (uint8_t)clamp_i32((int32_t)h->base.strain - op->a, 0, 6);
                    }
                }
                vm->vessel.supply = (int16_t)clamp_i32(vm->vessel.supply - op->b, 0, vm->vessel.supply_max);
                vm->world_ticks += (op->sub_op == 1u) ? 8u : 1u;
                ctx->outcome = DS_OUT_SUCCESS;
                break;
            }

            case DS_OP_EMIT_LOG:
                push_log(vm, op->sub_op, DS_OP_EMIT_LOG, (uint16_t)op->a, op->b, op->c);
                break;

            default:
                return false;
        }
    }
    return true;
}

#ifdef DS_VM_SELFTEST

extern const DsEffectOp g_seed_ops[DS_SEED_OP_COUNT];

int main(void) {
    DsVmState vm;
    ds_vm_init(&vm, 0xCAFEBABE12345678ULL);

    DsItemDef items[1];
    memset(items, 0, sizeof(items));
    items[0].item_def_id = 10;
    items[0].material_bits = DS_MAT_LUBRICANT | DS_MAT_FLAMMABLE;
    vm.item_defs = items;
    vm.item_def_count = 1;

    vm.actor_count = 4;
    vm.actors[0].is_active = 1;
    vm.actors[0].base.attrs[DS_ATTR_ACU] = 6;
    vm.actors[0].base.skills[DS_SK_RANGED] = 3;
    vm.actors[0].base.skills[DS_SK_MECHANISMS] = 3;
    vm.actors[0].base.hp = 24; vm.actors[0].base.hp_max = 24;
    vm.actors[0].base.band = DS_BAND_MID;

    vm.actors[1].is_active = 1;
    vm.actors[1].base.hp = 28; vm.actors[1].base.hp_max = 28;
    vm.actors[1].base.soak = 2; vm.actors[1].base.band = DS_BAND_FRONT;

    for (uint8_t f = 2; f < 4; ++f) {
        vm.actors[f].is_active = 1; vm.actors[f].is_foe = 1;
        vm.actors[f].base.hp = 20; vm.actors[f].base.hp_max = 20;
        vm.actors[f].base.guard = 10; vm.actors[f].base.band = DS_BAND_MID;
    }

    vm.space_ch[DS_SPCH_WATER] = 60u;
    DsExecCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.actor_idx = 0; ctx.target_idx = 2; ctx.active_channel = DS_CH_TECH;
    ds_vm_exec(&vm, &ctx, &g_seed_ops[69], 6u);
    printf("1. Arc Discharge in flooded room -> Foe2 HP=%d, Foe3 HP=%d (chained via Wet)\n",
           vm.actors[2].base.hp, vm.actors[3].base.hp);
    if (vm.actors[2].base.hp >= 20 || vm.actors[3].base.hp >= 20) return 1;

    DsConduitEdgeRec conds[2] = {
        { 402, 0, 0, 0, 1, DS_SPCH_WATER, -45, 1 },
        { 402, 9, 0, 0, 1, 6, 0, 0 }
    };
    DsMechanismRec mechs[1] = { { 402, 1, 0, 0, 0, 2, 0, 0, 2, 0, 14 } };
    vm.mechs = mechs; vm.mech_count = 1;
    vm.conduits = conds; vm.conduit_count = 2;

    DsEffectOp sluice_ops[2] = {
        { DS_OP_TRIGGER_MECH, DS_TGT_SPACE, 0, 0, 402, 0, 0 },
        { DS_OP_LEARN_LAW,    DS_TGT_SELF,  0, 2, 55,  0, 0 }
    };
    memset(&ctx, 0, sizeof(ctx));
    ctx.actor_idx = 0;
    ds_vm_exec(&vm, &ctx, sluice_ops, 2u);
    uint8_t first_law_out = ctx.outcome;
    ds_vm_exec(&vm, &ctx, &sluice_ops[1], 1u);
    printf("2. Sluice drain -> WTR=%u%% (expected 15%%), Law first=0x%x dup=0x%x\n",
           vm.space_ch[DS_SPCH_WATER], first_law_out, ctx.outcome);
    if (vm.space_ch[DS_SPCH_WATER] != 15u || first_law_out != DS_OUT_SUCCESS || ctx.outcome != DS_OUT_DUPLICATE) return 1;

    memset(&ctx, 0, sizeof(ctx));
    ctx.actor_idx = 1; ctx.target_idx = 0; ctx.last_value = 14;
    ds_vm_exec(&vm, &ctx, &g_seed_ops[8], 2u);
    printf("3. Interpose 14 dmg -> ally takes %d, Warden HP=%d (after 2 Soak)\n",
           ctx.last_value, vm.actors[1].base.hp);
    if (ctx.last_value != 5 || vm.actors[1].base.hp != 25) return 1;

    vm.active_society.val_mercantile = -3;
    vm.active_society.currency_id = 0;
    DsEffectOp broker_op = { DS_OP_BROKER_FACT, DS_TGT_FACTION, 0, 1, 1, 7, 1 };
    memset(&ctx, 0, sizeof(ctx)); ctx.actor_idx = 0;
    ds_vm_exec(&vm, &ctx, &broker_op, 1u);
    printf("4. Blackmail High-Honour polity -> pay=%d, standing=%d, attitude=%d\n",
           ctx.last_value, vm.standings[0].standing, vm.standings[0].attitude);
    if (ctx.last_value != 0 || vm.standings[0].attitude != -2) return 1;

    printf("ALL VM TESTS PASSED.\n");
    return 0;
}
#endif

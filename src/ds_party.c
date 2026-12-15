/* Non-player playing characters. The party picks the method, actor and
 * target from current capabilities. No camera or character sheet state. */
#include "ds_party.h"
#include <stdio.h>
#include <string.h>

typedef struct {
    uint8_t actor, skill, target;
    const DsTechniqueDef *tech;
    const char *reason;
} Plan;

static Plan specialist(const DsWorld *w, uint8_t skill) {
    uint8_t attr = w->core.skills[skill].default_attr;
    uint8_t actor = ds_vm_pick_specialist(&w->vm, attr, skill, NULL);
    return (Plan){.actor = actor, .skill = skill, .reason = actor == UINT8_MAX ? "Nobody can act." : NULL};
}

static bool available(const DsWorld *w, uint8_t i, unsigned id) {
    const DsHeroState *h = &w->vm.actors[i].base;
    const DsTechniqueDef *t = &w->core.techs[id];
    return ds_vm_available(&w->vm, i) && (h->tech_bits[id / 32] & (1u << (id % 32))) &&
           t->trigger == DS_TRG_ON_USE && h->focus >= t->focus_cost && h->ap >= t->ap_cost && t->channel < 3 &&
           w->vm.channel_rule[t->channel] != 2 &&
           (t->channel == DS_CH_MUNDANE || !(h->cond_mask & DS_COND_SUPPRESSED));
}

static bool standing_foe(const DsActor *a) {
    return a->is_active && a->is_foe && a->base.hp > 0 && !(a->base.cond_mask & DS_COND_DOWNED);
}

bool ds_party_threat(const DsWorld *w) {
    for (uint8_t i = DS_PARTY_SIZE; i < w->vm.actor_count; ++i)
        if (standing_foe(&w->vm.actors[i])) return true;
    return false;
}

/* Estimate benefit from the actual roll, dice and material operations.
 * No trial runs of bytecode or peeking at the next random number. */
static int mean_damage(int32_t dice) {
    return DS_DICE_COUNT(dice) * (DS_DICE_SIDES(dice) + 1) / 2 + DS_DICE_MOD(dice);
}

static Plan confront(const DsWorld *w, unsigned acted) {
    const DsVmState *vm = &w->vm;
    Plan best = {.actor = UINT8_MAX, .reason = "The way is clear."};
    int best_score = -100000;
    for (uint8_t f = DS_PARTY_SIZE; f < vm->actor_count; ++f) {
        const DsHeroState *foe = &vm->actors[f].base;
        if (!standing_foe(&vm->actors[f])) continue;
        if (!best.tech) best.reason = "No available technique. The party needs to recover.";
        for (uint8_t i = 0; i < DS_PARTY_SIZE; ++i) {
            if (acted & (1u << i)) continue;
            const DsActor *a = &vm->actors[i];
            const DsHeroState *h = &a->base;
            for (unsigned k = 0; k < w->core.tech_count; ++k) {
                const DsTechniqueDef *t = &w->core.techs[k];
                if (!available(w, i, k) || t->range_band < foe->band) continue;
                const DsEffectOp *ops = w->core.ops + t->op_offset;
                const DsEffectOp *roll = NULL, *damage = NULL, *reaction = NULL;
                for (unsigned j = 0; j < t->op_count; ++j) {
                    const DsEffectOp *op = ops + j;
                    if (op->opcode == DS_OP_ROLL_TEST && op->target == DS_TGT_CHOSEN) roll = op;
                    if (op->opcode == DS_OP_DEAL_DAMAGE && op->target == DS_TGT_CHOSEN) damage = op;
                    if (op->opcode == DS_OP_REACT_MATERIAL && op->target == DS_TGT_BAND_FOES && !op->sub_op)
                        reaction = op;
                }
                if (!damage || !roll || roll->sub_op >= DS_ATTR_COUNT || (unsigned)roll->a >= DS_SKILL_COUNT)
                    continue;
                int power = mean_damage(damage->a);
                if ((unsigned)damage->c < DS_ATTR_COUNT) power += h->attrs[damage->c] / 2;
                if (!(damage->b & 1)) power -= foe->soak;
                if (power > foe->hp) power = foe->hp;
                if (reaction) {
                    for (uint8_t j = DS_PARTY_SIZE; j < vm->actor_count; ++j)
                        if (standing_foe(&vm->actors[j]) && vm->actors[j].base.band == foe->band &&
                            (ds_vm_actor_materials(vm, j) & (uint32_t)reaction->a))
                            power += mean_damage(reaction->b);
                }
                int rule = vm->channel_rule[t->channel];
                int ability = h->attrs[roll->sub_op] + h->skills[roll->a] - h->strain + a->queued_flat +
                              2 * a->queued_edge +
                              (rule == 3   ? 2
                               : rule == 1 ? -2
                                           : 0);
                int score = 3 * power + 4 * (ability - foe->guard) - 2 * t->focus_cost;
                if (power >= foe->hp) score += 12;
                if (score > best_score) {
                    best_score = score;
                    best = (Plan){i, (uint8_t)roll->a, f, t, NULL};
                }
            }
        }
    }
    return best;
}

static Plan recover(const DsWorld *w) {
    Plan rest = specialist(w, DS_SK_PHYSICK);
    if (rest.reason) return rest;
    int worst = 0;
    uint8_t patient = 0;
    bool tired = false;
    for (uint8_t i = 0; i < DS_PARTY_SIZE; ++i) {
        const DsActor *a = &w->vm.actors[i];
        if (!a->is_active || a->is_foe) continue;
        const DsHeroState *h = &a->base;
        int need = h->hp_max - h->hp;
        if (h->cond_mask & DS_COND_POISONED) need += 10;
        if (h->cond_mask & DS_COND_DOWNED) need += 100;
        if (need > worst) {
            worst = need;
            patient = i;
        }
        if (h->focus < h->focus_max || h->strain) tired = true;
    }
    if (!worst && !tired) {
        rest.reason = "Fully rested";
        return rest;
    }
    /* Prefer learned Field Triage for injuries, especially a downed companion. */
    const unsigned triage = 8;
    int best = -1000;
    Plan treatment = {0};
    if (worst) {
        for (uint8_t i = 0; i < DS_PARTY_SIZE; ++i) {
            if (!available(w, i, triage)) continue;
            const DsHeroState *h = &w->vm.actors[i].base;
            int score = h->attrs[DS_ATTR_ACU] + h->skills[DS_SK_PHYSICK] - h->strain;
            if (score > best) {
                best = score;
                treatment = (Plan){i, DS_SK_PHYSICK, patient, &w->core.techs[triage], NULL};
            }
        }
    }
    if (treatment.tech) return treatment;
    if (w->vm.vessel.supply < 1) rest.reason = "The party needs supplies to rest.";
    return rest;
}

static Plan decide(const DsWorld *w, unsigned goal) {
    switch (goal) {
    case DS_EXPLORE:
        return specialist(w, w->cur_mech ? DS_SK_MECHANISMS : DS_SK_SURVEY);
    case DS_INVESTIGATE:
        return specialist(w, w->cur_lock ? DS_SK_LORE : DS_SK_SURVEY);
    case DS_CHALLENGE:
        if (ds_party_threat(w)) return confront(w, 0);
        return specialist(w, w->cur_lock ? DS_SK_LORE : DS_SK_COMMAND);
    case DS_RECOVER:
        return recover(w);
    default:
        return (Plan){.actor = UINT8_MAX, .reason = "Unknown goal."};
    }
}

const char *ds_party_preview(const DsWorld *w, unsigned goal, char *note, size_t cap) {
    Plan p = decide(w, goal);
    const char *title = goal == DS_EXPLORE       ? (w->cur_mech ? "Work machinery" : "Explore room")
                        : goal == DS_INVESTIGATE ? (w->cur_lock ? "Study clues" : "Scout routes")
                        : goal == DS_CHALLENGE   ? (ds_party_threat(w) ? "Repel threat"
                                                    : w->cur_lock      ? "Solve mystery"
                                                                       : "Assess risk")
                                                 : "Recover";
    if (p.reason)
        snprintf(note, cap, "%s", p.reason);
    else {
        const char *method = p.tech               ? ds_bin_str(&w->core.bin, p.tech->name, NULL)
                             : goal == DS_RECOVER ? "Rest · 1 supply"
                                                  : ds_bin_str(&w->core.bin, w->core.skills[p.skill].name, NULL);
        if (goal == DS_CHALLENGE && !p.tech && w->cur_lock) {
            if (ds_world_lock_is_solved(w, w->cur_lock->lock_id))
                method = "Solved";
            else if (ds_world_evidence(w) == 15)
                method = "Ready";
        }
        snprintf(note, cap, "%s · %s", w->vm.actors[p.actor].base.name, method);
    }
    return title;
}

static bool use_technique(DsWorld *w, Plan p, DsExecCtx *ctx) {
    *ctx = (DsExecCtx){.actor_idx = p.actor, .target_idx = p.target, .active_channel = p.tech->channel};
    if (!ds_vm_exec(&w->vm, ctx, w->core.ops + p.tech->op_offset, p.tech->op_count)) return false;
    w->vm.actors[p.actor].base.focus -= p.tech->focus_cost;
    return true;
}

bool ds_party_act(DsWorld *w, unsigned goal, char *report, size_t cap) {
    Plan p = decide(w, goal);
    if (p.reason) {
        snprintf(report, cap, "%s", p.reason);
        return false;
    }
    const char *name = w->vm.actors[p.actor].base.name;
    char detail[320] = "";
    bool ok;
    DsExecCtx ctx = {.actor_idx = p.actor};
    if (goal == DS_CHALLENGE && p.tech) {
        /* One exchange. Reconsider the remaining targets after every result. */
        unsigned acted = 0;
        size_t used = 0;
        while (p.tech) {
            if (!use_technique(w, p, &ctx)) return false;
            const char *method = ds_bin_str(&w->core.bin, p.tech->name, NULL);
            if (used < cap) {
                int n = snprintf(report + used, cap - used, "%s%s · %s (%s)", used ? "   " : "",
                                 w->vm.actors[p.actor].base.name, method,
                                 (ctx.outcome & DS_OUT_ANY_PASS) ? "hit" : "miss");
                if (n > 0) used += (size_t)n;
            }
            acted |= 1u << p.actor;
            p = confront(w, acted);
        }
        /* Survivors push back. Companions fall back before a total party loss. */
        for (uint8_t i = DS_PARTY_SIZE; i < w->vm.actor_count; ++i) {
            if (!standing_foe(&w->vm.actors[i])) continue;
            uint8_t guard = ds_vm_pick_specialist(&w->vm, DS_ATTR_VIG, DS_SK_CLOSE, NULL);
            if (guard == UINT8_MAX) break;
            DsHeroState *h = &w->vm.actors[guard].base;
            if (h->hp <= 6) continue;
            DsExecCtx counter = {.actor_idx = i, .target_idx = guard};
            DsEffectOp hit = {DS_OP_DEAL_DAMAGE, DS_TGT_CHOSEN, 0, DS_DMG_BLUNT, DS_DICE(1, 4, 2), 0, -1};
            ds_vm_exec(&w->vm, &counter, &hit, 1);
        }
        return true;
    }
    if (goal == DS_RECOVER && p.tech) {
        if (!use_technique(w, p, &ctx)) return false;
        const DsHeroState *patient = &w->vm.actors[p.target].base;
        snprintf(report, cap, "%s uses Field Triage. %s now has %d/%d HP.", name, patient->name, patient->hp,
                 patient->hp_max);
        return true;
    }
    if (goal == DS_RECOVER) {
        DsEffectOp rest = {DS_OP_APPLY_REST, DS_TGT_ALL_ALLIES, 0, 0, 1, 1, 0};
        ok = ds_vm_exec(&w->vm, &ctx, &rest, 1) && ctx.outcome == DS_OUT_SUCCESS;
        snprintf(report, cap, "%s organizes a rest. Focus restored. %d supplies left.", name, w->vm.vessel.supply);
        return ok;
    }
    if (goal == DS_CHALLENGE && !w->cur_lock) {
        unsigned risk = 0;
        for (unsigned i = 0; i < w->exit_count; ++i) {
            unsigned chance = ds_encounter_chance(w, i);
            if (chance > risk) risk = chance;
        }
        snprintf(detail, sizeof(detail), "Danger tier %u. Highest encounter chance on these routes is %u%%.",
                 w->cur_site->danger_tier, risk);
        ok = true;
    } else if (goal == DS_CHALLENGE)
        ok = ds_world_deduce(w, detail, sizeof(detail));
    else if (goal == DS_EXPLORE && w->cur_mech)
        ok = ds_world_operate_mech(w, p.actor, detail, sizeof(detail));
    else if (goal == DS_INVESTIGATE && !w->cur_lock) {
        unsigned open = 0;
        for (unsigned i = 0; i < w->exit_count; ++i)
            if (w->exits[i].state != 1 && w->exits[i].state != 2) ++open;
        snprintf(detail, sizeof(detail), "%u of %u routes open. See Ways for destinations.", open, w->exit_count);
        ok = true;
    } else
        ok = ds_world_inspect_space(w, p.actor, detail, sizeof(detail));
    snprintf(report, cap, "%s · %s", name, detail);
    return ok;
}

/* Only real, open local journeys into non-hub rooms can trigger a meeting.
 * Preview, map inspection, loading and failed movement consume no randomness. */
unsigned ds_encounter_chance(const DsWorld *w, unsigned exit_id) {
    if (exit_id >= w->exit_count) return 0;
    const DsExitView *e = &w->exits[exit_id];
    if (e->to_body_id != DS_NONE_U16 || e->state == 1 || e->state == 2 || e->to_site >= w->planet.site_count)
        return 0;
    const DsSiteRec *site = &w->planet.sites[e->to_site];
    if (e->to_level >= site->level_count) return 0;
    const DsLevelRec *level = &w->planet.levels[site->first_level + e->to_level];
    if (e->to_space >= level->space_count ||
        w->planet.spaces[level->first_space + e->to_space].space_kind == DS_SPACE_HUB)
        return 0;
    return 10 + 3 * (site->danger_tier > 7 ? 7 : site->danger_tier);
}

static void encounter(DsWorld *w, char *report, size_t cap) {
    static const struct {
        const char *name;
        uint8_t hp, guard, soak, band;
        uint32_t materials;
    } kinds[] = {{"Lantern moth", 9, 12, 0, DS_BAND_MID, DS_MAT_FLAMMABLE},
                 {"Quillback", 15, 10, 2, DS_BAND_FRONT, 0},
                 {"Vault hound", 13, 12, 1, DS_BAND_FRONT, 0},
                 {"Brass mimic", 18, 11, 2, DS_BAND_FRONT, DS_MAT_CONDUCTIVE},
                 {"Wire spider", 10, 14, 1, DS_BAND_MID, DS_MAT_CONDUCTIVE},
                 {"Sluice eel", 12, 13, 0, DS_BAND_MID, DS_MAT_WET},
                 {"Reef crawler", 19, 10, 2, DS_BAND_FRONT, DS_MAT_WET}};
    DsVmState *vm = &w->vm;
    unsigned first = vm->space_ch[DS_SPCH_WATER] >= 25 ? 5 : w->cur_space->tech_tier >= 5 ? 2 : 0;
    unsigned choices = first == 5 ? 2 : 3;
    unsigned count = 1 + (unsigned)(ds_vm_rng_next(vm) % 2);
    for (unsigned i = 0; i < count; ++i) {
        unsigned kind = first + (unsigned)(ds_vm_rng_next(vm) % choices);
        DsActor *a = &vm->actors[DS_PARTY_SIZE + i];
        memset(a, 0, sizeof(*a));
        a->is_active = a->is_foe = 1;
        a->material_bits = kinds[kind].materials;
        DsHeroState *h = &a->base;
        snprintf(h->name, sizeof(h->name), "%s", kinds[kind].name);
        for (unsigned slot = 0; slot < 6; ++slot) h->equip_item[slot] = DS_NONE_U16;
        h->hp = h->hp_max = kinds[kind].hp;
        h->guard = kinds[kind].guard;
        h->soak = kinds[kind].soak;
        h->band = kinds[kind].band;
    }
    vm->actor_count = (uint8_t)(DS_PARTY_SIZE + count);
    char exchange[192] = "";
    ds_party_act(w, DS_CHALLENGE, exchange, sizeof(exchange));
    snprintf(report, cap, "%s%s%s · %s. %s", vm->actors[DS_PARTY_SIZE].base.name, count == 2 ? " and " : "",
             count == 2 ? vm->actors[DS_PARTY_SIZE + 1].base.name : "",
             ds_party_threat(w) ? "Threat remains" : "Way clear", exchange);
}

bool ds_party_journey(DsWorld *w, enum DsJourney journey, unsigned exit_id, char *report, size_t cap) {
    if (journey == DS_ROUTE && exit_id >= w->exit_count) return false;
    bool flight = journey == DS_ROUTE && w->exits[exit_id].to_body_id != DS_NONE_U16;
    unsigned chance = journey == DS_ROUTE ? ds_encounter_chance(w, exit_id) : 0;
    Plan p = specialist(w, journey == DS_REFUEL ? DS_SK_BROKER : flight ? DS_SK_PILOT : DS_SK_TRAVERSE);
    if (p.reason) {
        snprintf(report, cap, "%s", p.reason);
        return false;
    }
    char detail[240] = "";
    bool ok = journey == DS_REFUEL    ? ds_world_refuel(w, detail, sizeof(detail))
              : journey == DS_TO_PORT ? ds_world_travel_to_port(w, detail, sizeof(detail))
                                      : ds_world_travel_exit(w, exit_id, detail, sizeof(detail));
    if (!ok) {
        snprintf(report, cap, "%s", detail);
        return false;
    }
    const char *name = w->vm.actors[p.actor].base.name;
    snprintf(report, cap, "%s · %s", name, detail);
    /* Companions notice evidence in passing. They never choose the next route. */
    if (journey == DS_ROUTE && w->cur_lock && w->cur_space->level_id == w->cur_lock->level_id) {
        unsigned room = w->cur_space->space_id;
        if (room >= 1 && room <= 4 && !(ds_world_evidence(w) & (1u << (room - 1)))) {
            Plan observer = specialist(w, room == 4 ? DS_SK_LORE : DS_SK_SURVEY);
            if (ds_world_inspect_space(w, observer.actor, detail, sizeof(detail)))
                snprintf(report, cap, "%s leads the way. %s records %s in %s.", name,
                         w->vm.actors[observer.actor].base.name, room == 4 ? "a law" : "a clue", w->space_name);
        }
    }
    if (chance && ds_vm_rng_next(&w->vm) % 100 < chance) encounter(w, report, cap);
    return true;
}

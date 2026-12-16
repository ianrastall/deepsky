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
    return ds_vm_available(&w->vm, i) && h->level >= t->tier && (h->tech_bits[id / 32] & (1u << (id % 32))) &&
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
                if (h->level < ds_vm_skill_level((unsigned)roll->a)) continue;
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

static Plan triage_for(const DsWorld *w, uint8_t patient, unsigned acted) {
    int best = -1000;
    Plan treatment = {.actor = UINT8_MAX};
    if (patient == UINT8_MAX) return treatment;
    const DsHeroState *target = &w->vm.actors[patient].base;
    for (uint8_t i = 0; i < DS_PARTY_SIZE; ++i) {
        if (acted & (1u << i)) continue;
        unsigned triage = DS_TECH_TRIAGE;
        if (triage >= w->core.tech_count || !available(w, i, triage)) {
            triage = DS_TECH_FIRST_AID;
            if (triage >= w->core.tech_count || !available(w, i, triage) ||
                target->hp <= 0 || target->hp >= target->hp_max || (target->cond_mask & DS_COND_DOWNED))
                continue;
        }
        const DsHeroState *h = &w->vm.actors[i].base;
        int score = h->attrs[DS_ATTR_ACU] + (int)ds_vm_skill_rank(h,DS_SK_PHYSICK) - h->strain +
                    (triage == DS_TECH_TRIAGE ? 32 : 0);
        if (score > best) {
            best = score;
            treatment = (Plan){i, DS_SK_PHYSICK, patient, &w->core.techs[triage], NULL};
        }
    }
    return treatment;
}

static bool critical_health(const DsHeroState *hero) {
    return hero->hp <= 5 || 5 * hero->hp <= hero->hp_max || (hero->cond_mask & DS_COND_DOWNED);
}

static uint8_t combat_patient(const DsWorld *w, bool critical_only) {
    int worst = 0;
    uint8_t patient = UINT8_MAX;
    for (uint8_t i = 0; i < DS_PARTY_SIZE; ++i) {
        const DsActor *a = &w->vm.actors[i];
        const DsHeroState *h = &a->base;
        if (!a->is_active || a->is_foe || (critical_only && !critical_health(h))) continue;
        bool poisoned = (h->cond_mask & DS_COND_POISONED) != 0;
        if (!critical_health(h) && !poisoned && 2 * h->hp > h->hp_max) continue;
        int need = 100 - 100 * h->hp / (h->hp_max > 0 ? h->hp_max : 1);
        if (poisoned) need += 30;
        if (critical_health(h)) need += 100;
        if (h->hp <= 0 || (h->cond_mask & DS_COND_DOWNED)) need += 200;
        if (need > worst) {
            worst = need;
            patient = i;
        }
    }
    return patient;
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
    Plan treatment = triage_for(w, worst ? patient : UINT8_MAX, 0);
    if (treatment.tech) return treatment;
    if (w->vm.vessel.supply < 1) rest.reason = "The party needs supplies to rest.";
    return rest;
}

static Plan basic_attack(const DsWorld *w, unsigned acted);

static Plan decide(const DsWorld *w, unsigned goal) {
    switch (goal) {
    case DS_EXPLORE:
        return specialist(w, w->cur_mech ? DS_SK_MECHANISMS : DS_SK_SURVEY);
    case DS_INVESTIGATE:
        return specialist(w, w->cur_lock ? DS_SK_LORE : DS_SK_SURVEY);
    case DS_CHALLENGE:
        if (ds_party_threat(w)) {
            Plan p = triage_for(w, combat_patient(w, false), 0);
            if (p.tech) return p;
            p = confront(w, 0);
            if (p.tech) return p;
            p = basic_attack(w, 0);
            if (p.actor == UINT8_MAX) p.reason = "The party is down.";
            return p;
        }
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
        if (goal == DS_CHALLENGE && !p.tech && ds_party_threat(w)) method = "Basic attack";
        else if (goal == DS_CHALLENGE && w->cur_lock && !p.tech) {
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

static Plan basic_attack(const DsWorld *w, unsigned acted) {
    Plan best = {.actor = UINT8_MAX};
    int best_score = -1000;
    for (uint8_t f = DS_PARTY_SIZE; f < w->vm.actor_count; ++f) {
        const DsActor *foe = &w->vm.actors[f];
        if (!standing_foe(foe)) continue;
        uint8_t skill = foe->base.band == DS_BAND_FRONT ? DS_SK_CLOSE : DS_SK_RANGED;
        uint8_t attr = w->core.skills[skill].default_attr;
        for (uint8_t i = 0; i < DS_PARTY_SIZE; ++i) {
            if ((acted & (1u << i)) || !ds_vm_available(&w->vm, i)) continue;
            const DsHeroState *h = &w->vm.actors[i].base;
            int score = h->attrs[attr] + h->skills[skill] - h->strain - foe->base.guard - foe->base.soak;
            if (score > best_score) {
                best_score = score;
                best = (Plan){.actor = i, .skill = skill, .target = f};
            }
        }
    }
    return best;
}

DsCombatVitals ds_party_combat_vitals(const DsWorld *w) {
    DsCombatVitals state = {0};
    for (unsigned i=0;i<w->vm.actor_count && i<DS_ENCOUNTER_ACTORS;++i) {
        const DsHeroState *h = &w->vm.actors[i].base;
        state.hp[i]=h->hp;
        state.focus[i]=h->focus;
        state.hp_max[i]=h->hp_max;
        state.focus_max[i]=h->focus_max;
        if (i < DS_PARTY_SIZE) {
            state.xp[i]=h->xp;
            state.level[i]=h->level;
            state.strain[i]=h->strain;
        }
    }
    return state;
}

static DsCombatBeat *new_beat(DsCombatTrace *trace,const DsWorld *w,uint8_t target) {
    if (!trace || trace->count>=DS_COMBAT_MAX_BEATS) return NULL;
    DsCombatBeat *beat=&trace->beat[trace->count++];
    beat->actor=UINT8_MAX;
    beat->target=target;
    beat->after=ds_party_combat_vitals(w);
    /* A treatment after retreat still plays over the encounter's last view. */
    if (trace->count > 1) {
        const DsCombatVitals *previous=&trace->beat[trace->count-2].after;
        for (unsigned i=w->vm.actor_count;i<DS_ENCOUNTER_ACTORS;++i) {
            beat->after.hp[i]=previous->hp[i];
            beat->after.hp_max[i]=previous->hp_max[i];
        }
    }
    return beat;
}

static void trace_attack(DsCombatTrace *trace,const DsWorld *w,uint8_t actor,uint8_t target,const char *method,
                         bool hit,int hp_before) {
    DsCombatBeat *beat=new_beat(trace,w,target);
    if (!beat) return;
    beat->actor=actor;
    const char *attacker=w->vm.actors[actor].base.name, *victim=w->vm.actors[target].base.name;
    if (actor < DS_PARTY_SIZE && target < DS_PARTY_SIZE) {
        snprintf(beat->setup,sizeof(beat->setup),"%s uses %s on %s.",attacker,method,victim);
        int healed=beat->after.hp[target]-hp_before;
        if (healed > 0)
            snprintf(beat->result,sizeof(beat->result),"%s %srecovers %d HP.",victim,
                     hp_before <= 0 ? "gets back up and " : "",healed);
        else snprintf(beat->result,sizeof(beat->result),"%s finishes treating %s.",attacker,victim);
        return;
    }
    if (method) snprintf(beat->setup,sizeof(beat->setup),"%s uses %s against %s.",attacker,method,victim);
    else snprintf(beat->setup,sizeof(beat->setup),"%s strikes back at %s.",attacker,victim);
    int damage=hp_before-beat->after.hp[target];
    if (damage>0)
        snprintf(beat->result,sizeof(beat->result),"%s loses %d HP%s.",victim,damage,
                 beat->after.hp[target]==0 ? " and goes down" : "");
    else if (hit) snprintf(beat->result,sizeof(beat->result),"The blow does no damage to %s.",victim);
    else snprintf(beat->result,sizeof(beat->result),"%s misses %s.",attacker,victim);
}

static void add_combat_work(DsWorld *w, unsigned actor, unsigned amount) {
    uint32_t *score=&w->combat_work[actor];
    *score += amount > UINT32_MAX - *score ? UINT32_MAX - *score : amount;
}

static void award_victory(DsWorld *w, char *report, size_t cap, DsCombatTrace *trace) {
    unsigned pool = 0, paid = 0;
    for (uint8_t i = DS_PARTY_SIZE; i < w->vm.actor_count; ++i) {
        const DsActor *a = &w->vm.actors[i];
        if (a->is_active && a->is_foe)
            pool += 14 + a->base.hp_max + a->base.guard / 4 + w->cur_site->danger_tier / 2;
    }
    uint64_t total = 0;
    for (unsigned i = 0; i < DS_PARTY_SIZE; ++i) total += w->combat_work[i];
    char result[136] = "";
    size_t used = 0;
    for (uint8_t i = 0; i < DS_PARTY_SIZE; ++i) {
        if (!total || !w->combat_work[i]) continue;
        uint32_t xp=(uint32_t)(((uint64_t)pool*w->combat_work[i]+total/2)/total);
        if (!xp) continue;
        DsHeroState *h=&w->vm.actors[i].base;
        unsigned levels=ds_vm_award_xp(h,xp);
        if (trace) {
            trace->xp_award[i]=xp;
            trace->leveled+=levels!=0;
        }
        paid+=xp;
        if (used<sizeof(result)) {
            int n=snprintf(result+used,sizeof(result)-used,"%s%.15s +%u%s",
                           used ? " · " : "XP: ",h->name,xp,levels ? " ↑" : "");
            if (n>0) used+=(size_t)n;
        }
    }
    memset(w->combat_work,0,sizeof(w->combat_work));
    if (!paid) return;
    if (cap) snprintf(report,cap,"\n%s",result);
    if (trace) trace->xp=paid;
    DsCombatBeat *beat=new_beat(trace,w,UINT8_MAX);
    if (beat) {
        snprintf(beat->setup,sizeof(beat->setup),"The room falls quiet.");
        snprintf(beat->result,sizeof(beat->result),"%s",result);
    }
}

static uint8_t counter_guard(const DsWorld *w) {
    uint8_t guard = UINT8_MAX;
    int best = -1000;
    for (uint8_t i = 0; i < DS_PARTY_SIZE; ++i) {
        if (!ds_vm_available(&w->vm, i)) continue;
        const DsHeroState *h = &w->vm.actors[i].base;
        int score = h->attrs[DS_ATTR_VIG] + h->skills[DS_SK_CLOSE] + 2 * h->soak -
                    h->strain + (h->band == DS_BAND_FRONT ? 4 : 0) -
                    (critical_health(h) ? 16 : 2 * h->hp <= h->hp_max ? 6 : 0);
        if (score > best) {
            guard = i;
            best = score;
        }
    }
    return guard;
}

static bool fight_exchange(DsWorld *w, char *report, size_t cap, DsCombatTrace *trace) {
    unsigned acted = 0;
    size_t used = 0;
    while (ds_party_threat(w)) {
        Plan p = triage_for(w, combat_patient(w, false), acted);
        if (!p.tech) p = confront(w, acted);
        if (!p.tech) p = basic_attack(w, acted);
        if (p.actor == UINT8_MAX) break;
        DsCombatVitals before=ds_party_combat_vitals(w);
        int hp_before=w->vm.actors[p.target].base.hp;
        uint32_t cond_before=w->vm.actors[p.target].base.cond_mask;
        DsExecCtx ctx;
        const char *method;
        if (p.tech) {
            if (!use_technique(w, p, &ctx)) break;
            method = ds_bin_str(&w->core.bin, p.tech->name, NULL);
        } else {
            ctx = (DsExecCtx){.actor_idx = p.actor, .target_idx = p.target, .active_channel = DS_CH_MUNDANE};
            DsEffectOp aim = {DS_OP_ROLL_TEST, DS_TGT_CHOSEN, 0, w->core.skills[p.skill].default_attr, p.skill, 0, 0};
            DsEffectOp hit = {DS_OP_DEAL_DAMAGE, DS_TGT_CHOSEN, 0, DS_DMG_BLUNT, DS_DICE(1, 6, 2), 0, -1};
            ds_vm_exec(&w->vm, &ctx, &aim, 1);
            if (ctx.outcome & DS_OUT_ANY_PASS) ds_vm_exec(&w->vm, &ctx, &hit, 1);
            method = "basic attack";
        }
        if (p.target < DS_PARTY_SIZE) {
            const DsHeroState *patient=&w->vm.actors[p.target].base;
            if (patient->hp>hp_before) add_combat_work(w,p.actor,patient->hp-hp_before);
            if ((cond_before & DS_COND_DOWNED) && !(patient->cond_mask & DS_COND_DOWNED))
                add_combat_work(w,p.actor,3);
            if ((cond_before & DS_COND_POISONED) && !(patient->cond_mask & DS_COND_POISONED))
                add_combat_work(w,p.actor,1);
        } else {
            for (unsigned i=DS_PARTY_SIZE;i<w->vm.actor_count && i<DS_ENCOUNTER_ACTORS;++i) {
                int dealt=before.hp[i]-w->vm.actors[i].base.hp;
                if (dealt>0) add_combat_work(w,p.actor,dealt);
            }
        }
        trace_attack(trace,w,p.actor,p.target,method,(ctx.outcome&DS_OUT_ANY_PASS)!=0,hp_before);
        if (used < cap) {
            int n = snprintf(report + used, cap - used, "%s%s · %s (%s)", used ? "\n" : "",
                             w->vm.actors[p.actor].base.name, method,
                             p.target < DS_PARTY_SIZE ? "treatment" : (ctx.outcome & DS_OUT_ANY_PASS) ? "hit" : "miss");
            if (n > 0) used += (size_t)n;
        }
        acted |= 1u << p.actor;
    }
    /* Survivors counterattack, even when the party has run out of techniques. */
    unsigned damage = 0, downed = 0;
    for (uint8_t i = DS_PARTY_SIZE; i < w->vm.actor_count; ++i) {
        if (!standing_foe(&w->vm.actors[i])) continue;
        uint8_t guard = counter_guard(w);
        if (guard == UINT8_MAX) break;
        DsExecCtx counter = {.actor_idx = i, .target_idx = guard};
        int raw=ds_vm_roll_packed_dice(&w->vm,DS_DICE(1,4,2));
        DsEffectOp hit = {DS_OP_DEAL_DAMAGE, DS_TGT_CHOSEN, 0, DS_DMG_BLUNT, DS_DICE(0,0,raw), 0, -1};
        int hp_before=w->vm.actors[guard].base.hp;
        ds_vm_exec(&w->vm, &counter, &hit, 1);
        trace_attack(trace,w,i,guard,NULL,true,hp_before);
        int taken=hp_before-w->vm.actors[guard].base.hp;
        int exposed=hp_before<raw ? hp_before : raw;
        if (exposed>taken) add_combat_work(w,guard,exposed-taken);
        damage += taken;
        downed += !ds_vm_available(&w->vm, guard);
    }
    if (damage && used < cap) {
        int n = snprintf(report+used,cap-used,"\nCounterattack · %u HP lost",damage);
        if (n > 0) used += (size_t)n;
        if (downed && used < cap) snprintf(report+used,cap-used," · %u down",downed);
    }
    if (acted) {
        ++w->vm.world_ticks;
        if (!ds_party_threat(w)) award_victory(w, used < cap ? report + used : NULL,
                                               used < cap ? cap - used : 0, trace);
    }
    return acted != 0;
}

static bool party_outmatched(const DsWorld *w) {
    int health = 0, enemies = 0, hostile_health = 0;
    for (uint8_t i = 0; i < DS_PARTY_SIZE; ++i)
        if (ds_vm_available(&w->vm, i)) health += w->vm.actors[i].base.hp;
    for (uint8_t i = DS_PARTY_SIZE; i < w->vm.actor_count; ++i)
        if (standing_foe(&w->vm.actors[i])) {
            ++enemies;
            hostile_health += w->vm.actors[i].base.hp;
        }
    return health <= enemies * 5 + hostile_health * (confront(w, 0).tech ? 2 : 3) / 3;
}

static bool retreat_to_room(DsWorld *w, char *report, size_t cap) {
    bool mobile = false;
    for (uint8_t i = 0; i < DS_PARTY_SIZE; ++i)
        if (ds_vm_available(&w->vm, i) && !(w->vm.actors[i].base.cond_mask & DS_COND_PINNED)) mobile = true;
    if (!mobile) return false;
    unsigned best = w->exit_count;
    for (unsigned i = 0; i < w->exit_count; ++i) {
        const DsExitView *e = &w->exits[i];
        if (e->to_body_id != DS_NONE_U16 || e->state == 1 || e->state == 2 ||
            e->to_site != w->cur_site->site_id || e->to_space >= 64) continue;
        if (!(ds_world_visited(w, e->to_level) & (UINT64_C(1) << e->to_space)) && e->to_space != 0) continue;
        if (best == w->exit_count || e->travel_ticks < w->exits[best].travel_ticks) best = i;
    }
    if (best == w->exit_count) return false;
    char move[96];
    if (!ds_world_travel_exit(w, best, move, sizeof(move))) return false;
    snprintf(report, cap, "The party falls back to %s.", w->space_name);
    return true;
}

enum DsCombatStatus ds_party_combat_trace(DsWorld *w, enum DsCombatPolicy policy, DsCombatTrace *trace,
                                          char *report, size_t cap) {
    if (trace) *trace=(DsCombatTrace){0};
    if (!ds_party_threat(w)) return DS_COMBAT_NONE;
    if (specialist(w, DS_SK_CLOSE).actor == UINT8_MAX) {
        snprintf(report, cap, "The party is down.");
        return DS_COMBAT_DEFEAT;
    }
    uint8_t critical = combat_patient(w, true);
    bool withdraw = policy == DS_COMBAT_WITHDRAW ||
                    (policy == DS_COMBAT_ADAPTIVE && (critical != UINT8_MAX || party_outmatched(w)));
    size_t prefix = 0;
    if (withdraw) {
        char movement[100];
        DsCombatVitals before=ds_party_combat_vitals(w);
        bool escaped=retreat_to_room(w,movement,sizeof(movement));
        DsCombatBeat *beat=new_beat(trace,w,UINT8_MAX);
        const char *result=escaped ? movement : "The way back is blocked. The party stands its ground.";
        if (beat) {
            if (escaped) beat->after=before;
            if (critical == UINT8_MAX) snprintf(beat->setup,sizeof(beat->setup),"The party looks for a way out.");
            else {
                const DsHeroState *h = &w->vm.actors[critical].base;
                snprintf(beat->setup,sizeof(beat->setup),"%s is %s. The party tries to withdraw.",h->name,
                         h->hp <= 0 || (h->cond_mask & DS_COND_DOWNED) ? "down" : "critically hurt");
            }
            snprintf(beat->result,sizeof(beat->result),"%s",result);
        }
        if (escaped) {
            Plan p=triage_for(w, combat_patient(w, false), 0);
            DsExecCtx ctx;
            if (p.tech) {
                int hp_before=w->vm.actors[p.target].base.hp;
                if (use_technique(w,p,&ctx)) {
                    trace_attack(trace,w,p.actor,p.target,ds_bin_str(&w->core.bin,p.tech->name,NULL),true,hp_before);
                    ++w->vm.world_ticks;
                }
            }
            snprintf(report,cap,"%s",result);
            return DS_COMBAT_RETREAT;
        }
        if (cap) {
            snprintf(report, cap, "Retreat blocked. The party fights.\n");
            prefix = strlen(report);
        }
    }
    fight_exchange(w, cap ? report + prefix : report, cap - prefix,trace);
    if (!ds_party_threat(w)) return DS_COMBAT_VICTORY;
    return specialist(w, DS_SK_CLOSE).actor == UINT8_MAX ? DS_COMBAT_DEFEAT : DS_COMBAT_ACTIVE;
}

enum DsCombatStatus ds_party_combat_step(DsWorld *w, enum DsCombatPolicy policy, char *report, size_t cap) {
    return ds_party_combat_trace(w,policy,NULL,report,cap);
}

bool ds_party_act(DsWorld *w, unsigned goal, char *report, size_t cap) {
    if (goal == DS_CHALLENGE && ds_party_threat(w)) return fight_exchange(w, report, cap,NULL);
    Plan p = decide(w, goal);
    if (p.reason) {
        snprintf(report, cap, "%s", p.reason);
        return false;
    }
    const char *name = w->vm.actors[p.actor].base.name;
    char detail[320] = "";
    bool ok;
    DsExecCtx ctx = {.actor_idx = p.actor};
    if (goal == DS_RECOVER && p.tech) {
        if (!use_technique(w, p, &ctx)) return false;
        const DsHeroState *patient = &w->vm.actors[p.target].base;
        snprintf(report, cap, "%s uses %s. %s now has %d/%d HP.", name,
                 ds_bin_str(&w->core.bin,p.tech->name,NULL),patient->name,patient->hp,patient->hp_max);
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
    } else if (goal == DS_CHALLENGE) {
        bool settled=ds_world_lock_is_solved(w,w->cur_lock->lock_id);
        ok = ds_world_deduce(w, detail, sizeof(detail));
        if (ok && !settled) {
            unsigned xp=12+w->cur_site->danger_tier;
            unsigned levels=ds_vm_award_xp(&w->vm.actors[p.actor].base,xp);
            size_t end=strlen(detail);
            snprintf(detail+end,sizeof(detail)-end," +%u XP%s",xp,levels ? " · Level up" : "");
        }
    } else if (goal == DS_EXPLORE && w->cur_mech)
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
    unsigned chance = 10 + 3 * (site->danger_tier > 7 ? 7 : site->danger_tier);
    return ds_world_dispatch_published(w, e->to_site, e->to_level) ? (chance + 1) / 2 : chance;
}

bool ds_party_dispatch(DsWorld *w, enum DsDispatchAction action, char *report, size_t cap) {
    if (ds_party_threat(w)) return false;
    Plan p = specialist(w, action == DS_DISPATCH_SEARCH ? DS_SK_SURVEY : DS_SK_BROKER);
    if (p.reason) {
        snprintf(report, cap, "%s", p.reason);
        return false;
    }
    char result[200] = "";
    bool ok = ds_world_dispatch_act(w, action, result, sizeof(result));
    unsigned xp=ok && action==DS_DISPATCH_SEARCH ? 10+w->cur_site->danger_tier : 0;
    DsHeroState *hero=&w->vm.actors[p.actor].base;
    if (xp) {
        unsigned levels=ds_vm_award_xp(hero,xp);
        snprintf(report,cap,"%s · +%u XP%s · %s",hero->name,xp,levels ? " · Level up" : "",result);
    } else if (result[0]) snprintf(report, cap, "%s · %s",hero->name,result);
    return ok;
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
    memset(w->combat_work,0,sizeof(w->combat_work));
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
    snprintf(report, cap, "%s%s%s %s the way.", vm->actors[DS_PARTY_SIZE].base.name, count == 2 ? " and " : "",
             count == 2 ? vm->actors[DS_PARTY_SIZE + 1].base.name : "", count == 2 ? "block" : "blocks");
}

bool ds_party_journey(DsWorld *w, enum DsJourney journey, unsigned exit_id, char *report, size_t cap) {
    if (journey == DS_ROUTE && exit_id >= w->exit_count) return false;
    bool flight = journey == DS_ROUTE && w->exits[exit_id].to_body_id != DS_NONE_U16;
    unsigned chance = journey == DS_ROUTE ? ds_encounter_chance(w, exit_id) : 0;
    bool discovery=false;
    if (chance) {
        const DsExitView *e=&w->exits[exit_id];
        discovery=e->to_space<64 && !(ds_world_visited_at(w,w->planet.body_id,e->to_site,e->to_level) &
                                      (UINT64_C(1)<<e->to_space));
    }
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
    if (discovery) ds_vm_award_xp(&w->vm.actors[p.actor].base,1);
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

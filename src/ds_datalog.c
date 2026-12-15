/* ds_datalog.c — Stratified Datalog Engine & 7-Rule Floor Verifier (C17)
 *
 * Build library object (Win11 x64):
 *   cl /nologo /std:c17 /W4 /WX /c ds_datalog.c
 *
 * Build & run built-in Floor 57 self-test:
 *   cl /nologo /std:c17 /W4 /WX /DDS_DATALOG_SELFTEST ds_datalog.c /Fe:ds_datalog_test.exe
 *   .\ds_datalog_test.exe
 */
#include "ds_datalog.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* =========================================================================
 * Fact Store & Hash Table
 * ========================================================================= */

static uint32_t fnv1a_fact(const DsGroundFact *f) {
    uint32_t h = 2166136261u;
    const uint8_t *p = (const uint8_t *)f;
    /* Hash pred_id, arity, arg_types, arg[0..2] (first 16 bytes, skip epistemic) */
    for (size_t i = 0; i < 16u; ++i) {
        h ^= (uint32_t)p[i];
        h *= 16777619u;
    }
    return h;
}

static bool fact_eq(const DsGroundFact *a, const DsGroundFact *b) {
    return a->pred_id == b->pred_id &&
           a->arity == b->arity &&
           a->arg_types == b->arg_types &&
           a->arg[0] == b->arg[0] &&
           a->arg[1] == b->arg[1] &&
           a->arg[2] == b->arg[2];
}

static bool dl_rehash(DsDatalog *dl, uint32_t new_cap) {
    uint32_t *slots = (uint32_t *)calloc(new_cap, sizeof(uint32_t));
    if (!slots) return false;
    uint32_t mask = new_cap - 1u;
    for (uint32_t i = 0; i < dl->fact_count; ++i) {
        uint32_t pos = fnv1a_fact(&dl->facts[i]) & mask;
        while (slots[pos] != 0u) pos = (pos + 1u) & mask;
        slots[pos] = i + 1u;
    }
    free(dl->hash_slots);
    dl->hash_slots = slots;
    dl->hash_cap = new_cap;
    return true;
}

bool ds_dl_init(DsDatalog *dl, uint32_t initial_cap) {
    memset(dl, 0, sizeof(*dl));
    if (initial_cap > (1u << 30)) return false; /* Double-sized, power-of-two hash table */
    uint32_t cap = 256u;
    while (cap < initial_cap) cap <<= 1u;
    dl->facts = (DsGroundFact *)calloc(cap, sizeof(DsGroundFact));
    dl->fact_next = (uint32_t *)calloc(cap, sizeof(uint32_t));
    dl->hash_slots = (uint32_t *)calloc(cap * 2u, sizeof(uint32_t));
    if (!dl->facts || !dl->fact_next || !dl->hash_slots) {
        ds_dl_free(dl);
        return false;
    }
    dl->fact_cap = cap;
    dl->hash_cap = cap * 2u;
    return true;
}

void ds_dl_free(DsDatalog *dl) {
    free(dl->facts);
    free(dl->fact_next);
    free(dl->hash_slots);
    memset(dl, 0, sizeof(*dl));
}

void ds_dl_clear(DsDatalog *dl) {
    dl->fact_count = 0u;
    memset(dl->hash_slots, 0, dl->hash_cap * sizeof(uint32_t));
    memset(dl->pred_head, 0, sizeof(dl->pred_head));
}

static bool dl_insert_ground(DsDatalog *dl, const DsGroundFact *gf, bool *out_added) {
    if (out_added) *out_added = false;
    if (gf->pred_id >= DS_DL_MAX_PREDS) return false;

    uint32_t mask = dl->hash_cap - 1u;
    uint32_t pos = fnv1a_fact(gf) & mask;
    while (dl->hash_slots[pos] != 0u) {
        uint32_t idx = dl->hash_slots[pos] - 1u;
        if (fact_eq(&dl->facts[idx], gf)) {
            if (gf->epistemic_tag > dl->facts[idx].epistemic_tag) {
                dl->facts[idx].epistemic_tag = gf->epistemic_tag;
            }
            return true;
        }
        pos = (pos + 1u) & mask;
    }

    if (dl->fact_count >= dl->fact_cap) {
        uint32_t ncap = dl->fact_cap * 2u;
        DsGroundFact *nf = (DsGroundFact *)realloc(dl->facts, ncap * sizeof(DsGroundFact));
        if (!nf) return false;
        dl->facts = nf;
        uint32_t *nn = (uint32_t *)realloc(dl->fact_next, ncap * sizeof(uint32_t));
        if (!nn) return false;
        dl->fact_next = nn;
        dl->fact_cap = ncap;
    }
    if ((dl->fact_count + 1u) * 2u >= dl->hash_cap) {
        if (dl->hash_cap > UINT32_MAX / 2u) return false;
        if (!dl_rehash(dl, dl->hash_cap * 2u)) return false;
        mask = dl->hash_cap - 1u;
        pos = fnv1a_fact(gf) & mask;
        while (dl->hash_slots[pos] != 0u) pos = (pos + 1u) & mask;
    }

    uint32_t idx = dl->fact_count++;
    dl->facts[idx] = *gf;
    dl->fact_next[idx] = dl->pred_head[gf->pred_id];
    dl->pred_head[gf->pred_id] = idx + 1u;
    dl->hash_slots[pos] = idx + 1u;
    if (out_added) *out_added = true;
    return true;
}

static bool dl_contains_ground(const DsDatalog *dl, const DsGroundFact *gf) {
    uint32_t mask = dl->hash_cap - 1u;
    uint32_t pos = fnv1a_fact(gf) & mask;
    while (dl->hash_slots[pos] != 0u) {
        uint32_t idx = dl->hash_slots[pos] - 1u;
        if (fact_eq(&dl->facts[idx], gf)) return true;
        pos = (pos + 1u) & mask;
    }
    return false;
}

bool ds_dl_add_fact(DsDatalog *dl, const DsAtomRec *atom) {
    if (atom->arity > 3u) return false;
    DsGroundFact gf;
    memset(&gf, 0, sizeof(gf));
    gf.pred_id = atom->pred_id;
    gf.arity = atom->arity;
    gf.arg_types = atom->arg_types;
    for (uint8_t i = 0; i < atom->arity && i < 3u; ++i) {
        gf.arg[i] = atom->arg[i];
    }
    gf.epistemic_tag = atom->epistemic_tag;
    return dl_insert_ground(dl, &gf, NULL);
}

/* =========================================================================
 * Stratification (Bellman-Ford Relaxation Over Predicate Dependencies)
 * ========================================================================= */

bool ds_dl_stratify(const DsAtomRec *atoms, DsRuleRec *rules,
                    uint32_t rule_count, uint8_t *out_max_stratum) {
    uint16_t pred_stratum[DS_DL_MAX_PREDS];
    memset(pred_stratum, 0, sizeof(pred_stratum));

    bool changed = true;
    uint32_t iter = 0u;
    uint32_t limit = rule_count + 2u;

    while (changed) {
        changed = false;
        if (++iter > limit) return false; /* Negative or aggregate cycle */

        for (uint32_t r = 0; r < rule_count; ++r) {
            const DsAtomRec *head = &atoms[rules[r].head_atom_idx];
            if (head->pred_id >= DS_DL_MAX_PREDS) return false;
            uint16_t hs = pred_stratum[head->pred_id];

            uint32_t b = rules[r].first_body_idx;
            uint32_t end = b + rules[r].body_count;
            uint32_t in_sum_left = 0u;

            for (; b < end; ++b) {
                const DsAtomRec *it = &atoms[b];
                if (it->item_kind == DS_ITEM_SUM_AGG) {
                    in_sum_left = (uint32_t)it->arg[2];
                    continue;
                }
                if (it->item_kind == DS_ITEM_ATOM || it->item_kind == DS_ITEM_NOT_ATOM) {
                    if (it->pred_id >= DS_DL_MAX_PREDS) return false;
                    uint16_t bs = pred_stratum[it->pred_id];
                    uint16_t need = (it->item_kind == DS_ITEM_NOT_ATOM || in_sum_left > 0u)
                                    ? (uint16_t)(bs + 1u)
                                    : bs;
                    if (need > hs) {
                        hs = need;
                        pred_stratum[head->pred_id] = hs;
                        changed = true;
                    }
                }
                if (in_sum_left > 0u) --in_sum_left;
            }
        }
    }

    uint16_t max_s = 0u;
    for (uint32_t r = 0; r < rule_count; ++r) {
        uint16_t s = pred_stratum[atoms[rules[r].head_atom_idx].pred_id];
        if (s > 255u) return false;
        rules[r].stratum = (uint8_t)s;
        if (s > max_s) max_s = s;
    }
    if (out_max_stratum) *out_max_stratum = (uint8_t)max_s;
    return true;
}

/* =========================================================================
 * Unification, Arithmetic, Witness-Bag Sum & Backtracking Evaluator
 * ========================================================================= */

typedef struct {
    int32_t  val[DS_DL_MAX_VARS];
    uint8_t  type[DS_DL_MAX_VARS];
    uint16_t bound_mask;
} DsEnv;

typedef struct {
    DsEnv   *items;
    uint32_t count;
    uint32_t cap;
} DsWitnessBag;

static bool resolve_arg(const DsEnv *env, const DsAtomRec *atom, uint8_t idx,
                        int32_t *out_val, uint8_t *out_type) {
    uint8_t t = DS_ARG_GET(atom->arg_types, idx);
    int32_t v = atom->arg[idx];
    if (t == DS_ARG_VAR) {
        if (v < 0 || v >= (int32_t)DS_DL_MAX_VARS) return false;
        if ((env->bound_mask & (1u << (uint32_t)v)) == 0u) return false;
        *out_val = env->val[v];
        *out_type = env->type[v];
        return true;
    }
    *out_val = v;
    *out_type = t;
    return true;
}

static bool eval_arith(const DsAtomRec *it, const DsEnv *in_env, DsEnv *out_env) {
    int32_t lhs = 0, rhs = 0;
    uint8_t lt = 0, rt = 0;
    if (!resolve_arg(in_env, it, 1u, &lhs, &lt) || lt != DS_ARG_INT) return false;
    if (!resolve_arg(in_env, it, 2u, &rhs, &rt) || rt != DS_ARG_INT) return false;

    int64_t wide = 0;
    switch (it->op_code) {
        case DS_ARITH_ADD: wide = (int64_t)lhs + rhs; break;
        case DS_ARITH_SUB: wide = (int64_t)lhs - rhs; break;
        case DS_ARITH_MUL: wide = (int64_t)lhs * rhs; break;
        case DS_ARITH_DIV: if (rhs == 0) return false; wide = (int64_t)lhs / rhs; break;
        default: return false;
    }
    if (wide < INT32_MIN || wide > INT32_MAX) return false;
    int32_t res = (int32_t)wide;

    *out_env = *in_env;
    uint8_t dt = DS_ARG_GET(it->arg_types, 0u);
    int32_t dv = it->arg[0];
    if (dt == DS_ARG_VAR) {
        if (dv < 0 || dv >= (int32_t)DS_DL_MAX_VARS) return false;
        if (out_env->bound_mask & (1u << (uint32_t)dv)) {
            return out_env->type[dv] == DS_ARG_INT && out_env->val[dv] == res;
        }
        out_env->bound_mask |= (uint16_t)(1u << (uint32_t)dv);
        out_env->val[dv] = res;
        out_env->type[dv] = DS_ARG_INT;
        return true;
    }
    return dt == DS_ARG_INT && dv == res;
}

static bool eval_cmp(const DsAtomRec *it, const DsEnv *env) {
    int32_t lhs = 0, rhs = 0;
    uint8_t lt = 0, rt = 0;
    if (!resolve_arg(env, it, 0u, &lhs, &lt)) return false;
    if (!resolve_arg(env, it, 1u, &rhs, &rt)) return false;

    if (it->op_code == DS_CMP_EQ)  return lt == rt && lhs == rhs;
    if (it->op_code == DS_CMP_NEQ) return lt != rt || lhs != rhs;
    if (lt != DS_ARG_INT || rt != DS_ARG_INT) return false;

    switch (it->op_code) {
        case DS_CMP_LT: return lhs < rhs;
        case DS_CMP_LE: return lhs <= rhs;
        case DS_CMP_GT: return lhs > rhs;
        case DS_CMP_GE: return lhs >= rhs;
        default: return false;
    }
}

static bool unify_atom(const DsAtomRec *pat, const DsGroundFact *gf,
                       const DsEnv *in_env, DsEnv *out_env) {
    if (pat->arity != gf->arity) return false;
    *out_env = *in_env;
    for (uint8_t i = 0; i < pat->arity; ++i) {
        uint8_t pt = DS_ARG_GET(pat->arg_types, i);
        uint8_t ft = DS_ARG_GET(gf->arg_types, i);
        int32_t pv = pat->arg[i];
        int32_t fv = gf->arg[i];

        if (pt == DS_ARG_VAR) {
            if (pv < 0 || pv >= (int32_t)DS_DL_MAX_VARS) return false;
            if (out_env->bound_mask & (1u << (uint32_t)pv)) {
                if (out_env->type[pv] != ft || out_env->val[pv] != fv) return false;
            } else {
                out_env->bound_mask |= (uint16_t)(1u << (uint32_t)pv);
                out_env->val[pv] = fv;
                out_env->type[pv] = ft;
            }
        } else {
            if (pt != ft || pv != fv) return false;
        }
    }
    return true;
}

static bool env_eq(const DsEnv *a, const DsEnv *b) {
    if (a->bound_mask != b->bound_mask) return false;
    for (uint32_t v = 0; v < DS_DL_MAX_VARS; ++v) {
        if (a->bound_mask & (1u << v)) {
            if (a->type[v] != b->type[v] || a->val[v] != b->val[v]) return false;
        }
    }
    return true;
}

static void witness_bag_add(DsWitnessBag *bag, const DsEnv *env) {
    for (uint32_t i = 0; i < bag->count; ++i) {
        if (env_eq(&bag->items[i], env)) return;
    }
    if (bag->count >= bag->cap) {
        uint32_t ncap = bag->cap ? bag->cap * 2u : 16u;
        DsEnv *ni = (DsEnv *)realloc(bag->items, ncap * sizeof(DsEnv));
        if (!ni) return;
        bag->items = ni;
        bag->cap = ncap;
    }
    bag->items[bag->count++] = *env;
}

typedef void (*DsMatchCallback)(const DsEnv *env, void *userdata);

static void eval_body(const DsDatalog *dl, const DsAtomRec *atoms,
                      uint32_t idx, uint32_t end, const DsEnv *env,
                      DsMatchCallback cb, void *ud);

static void collect_witness_cb(const DsEnv *env, void *ud) {
    witness_bag_add((DsWitnessBag *)ud, env);
}

static void eval_body(const DsDatalog *dl, const DsAtomRec *atoms,
                      uint32_t idx, uint32_t end, const DsEnv *env,
                      DsMatchCallback cb, void *ud) {
    if (idx >= end) {
        cb(env, ud);
        return;
    }

    const DsAtomRec *it = &atoms[idx];
    if (it->arity > 3u) return;
    DsEnv next;

    switch (it->item_kind) {
        case DS_ITEM_ATOM: {
            if (it->pred_id >= DS_DL_MAX_PREDS) return;
            for (uint32_t h = dl->pred_head[it->pred_id]; h != 0u; h = dl->fact_next[h - 1u]) {
                if (unify_atom(it, &dl->facts[h - 1u], env, &next)) {
                    eval_body(dl, atoms, idx + 1u, end, &next, cb, ud);
                }
            }
            break;
        }
        case DS_ITEM_NOT_ATOM: {
            DsGroundFact gf;
            memset(&gf, 0, sizeof(gf));
            gf.pred_id = it->pred_id;
            gf.arity = it->arity;
            uint8_t ts[3] = {0, 0, 0};
            for (uint8_t i = 0; i < it->arity; ++i) {
                if (!resolve_arg(env, it, i, &gf.arg[i], &ts[i])) return;
            }
            gf.arg_types = DS_ARG_PACK(ts[0], ts[1], ts[2]);
            if (!dl_contains_ground(dl, &gf)) {
                eval_body(dl, atoms, idx + 1u, end, env, cb, ud);
            }
            break;
        }
        case DS_ITEM_ARITH: {
            if (eval_arith(it, env, &next)) {
                eval_body(dl, atoms, idx + 1u, end, &next, cb, ud);
            }
            break;
        }
        case DS_ITEM_CMP: {
            if (eval_cmp(it, env)) {
                eval_body(dl, atoms, idx + 1u, end, env, cb, ud);
            }
            break;
        }
        case DS_ITEM_SUM_AGG: {
            /* Witness-bag sum over the following sub-atoms.
             * Distinct full witness tuples are preserved even when sum_var repeats. */
            int32_t dst_var = it->arg[0];
            int32_t sum_var = it->arg[1];
            uint32_t sub_len = (uint32_t)it->arg[2];
            if (dst_var < 0 || dst_var >= (int32_t)DS_DL_MAX_VARS ||
                sum_var < 0 || sum_var >= (int32_t)DS_DL_MAX_VARS ||
                sub_len > end - idx - 1u) {
                return;
            }
            DsWitnessBag bag = { NULL, 0u, 0u };
            eval_body(dl, atoms, idx + 1u, idx + 1u + sub_len, env, collect_witness_cb, &bag);

            int64_t total = 0;
            for (uint32_t w = 0; w < bag.count; ++w) {
                if ((bag.items[w].bound_mask & (1u << (uint32_t)sum_var)) &&
                    bag.items[w].type[sum_var] == DS_ARG_INT) {
                    total += bag.items[w].val[sum_var];
                }
            }
            free(bag.items);
            if (total < INT32_MIN || total > INT32_MAX) return;

            next = *env;
            if (next.bound_mask & (1u << (uint32_t)dst_var)) {
                if (next.type[dst_var] != DS_ARG_INT || next.val[dst_var] != total) return;
            } else {
                next.bound_mask |= (uint16_t)(1u << (uint32_t)dst_var);
                next.val[dst_var] = (int32_t)total;
                next.type[dst_var] = DS_ARG_INT;
            }
            eval_body(dl, atoms, idx + 1u + sub_len, end, &next, cb, ud);
            break;
        }
        default:
            break;
    }
}

typedef struct {
    DsDatalog       *dl;
    const DsAtomRec *head;
    bool             changed;
    bool             failed;
} DsRuleEmitCtx;

static void emit_head_cb(const DsEnv *env, void *ud) {
    DsRuleEmitCtx *ctx = (DsRuleEmitCtx *)ud;
    DsGroundFact gf;
    memset(&gf, 0, sizeof(gf));
    gf.pred_id = ctx->head->pred_id;
    gf.arity = ctx->head->arity;
    uint8_t ts[3] = {0, 0, 0};
    for (uint8_t i = 0; i < gf.arity; ++i) {
        if (!resolve_arg(env, ctx->head, i, &gf.arg[i], &ts[i])) return;
    }
    gf.arg_types = DS_ARG_PACK(ts[0], ts[1], ts[2]);
    gf.epistemic_tag = 2u; /* Derived facts count as Proof */
    bool added = false;
    if (!dl_insert_ground(ctx->dl, &gf, &added)) ctx->failed = true;
    if (added) ctx->changed = true;
}

bool ds_dl_eval(DsDatalog *dl, const DsAtomRec *atoms,
                const DsRuleRec *rules, uint32_t rule_count,
                uint8_t max_stratum) {
    DsEnv empty;
    memset(&empty, 0, sizeof(empty));

    for (uint16_t s = 0u; s <= (uint16_t)max_stratum; ++s) {
        bool changed = true;
        while (changed) {
            changed = false;
            for (uint32_t r = 0; r < rule_count; ++r) {
                if (rules[r].stratum != (uint8_t)s) continue;
                DsRuleEmitCtx ctx = { dl, &atoms[rules[r].head_atom_idx], false, false };
                if (ctx.head->arity > 3u) return false;
                eval_body(dl, atoms,
                          rules[r].first_body_idx,
                          rules[r].first_body_idx + rules[r].body_count,
                          &empty, emit_head_cb, &ctx);
                if (ctx.failed) return false;
                if (ctx.changed) changed = true;
            }
        }
    }
    return true;
}

/* =========================================================================
 * Lock Querying & Contradiction Detection
 * ========================================================================= */

typedef struct {
    const DsLockQueryRec *lock;
    DsLockResults        *res;
} DsLockCollectCtx;

static void collect_lock_cb(const DsEnv *env, void *ud) {
    DsLockCollectCtx *ctx = (DsLockCollectCtx *)ud;
    const DsLockQueryRec *lk = ctx->lock;
    int32_t vals[4] = {0, 0, 0, 0};
    uint8_t types[4] = {0, 0, 0, 0};

    for (uint8_t b = 0; b < lk->blank_count && b < 4u; ++b) {
        uint8_t v = lk->blanks[b].var_slot;
        if (v >= DS_DL_MAX_VARS || (env->bound_mask & (1u << v)) == 0u) return;
        vals[b] = env->val[v];
        types[b] = env->type[v];
    }

    /* Deduplicate projected blank tuples */
    for (uint32_t i = 0; i < ctx->res->count; ++i) {
        bool same = true;
        for (uint8_t b = 0; b < lk->blank_count; ++b) {
            if (ctx->res->vals[i][b] != vals[b] || ctx->res->types[i][b] != types[b]) {
                same = false;
                break;
            }
        }
        if (same) return;
    }
    if (ctx->res->count < DS_DL_MAX_LOCK_HITS) {
        uint32_t slot = ctx->res->count++;
        for (uint8_t b = 0; b < lk->blank_count; ++b) {
            ctx->res->vals[slot][b] = vals[b];
            ctx->res->types[slot][b] = types[b];
        }
    }
}

bool ds_dl_query_lock(const DsDatalog *dl, const DsAtomRec *atoms,
                      const DsLockQueryRec *lock, DsLockResults *out) {
    memset(out, 0, sizeof(*out));
    if (!lock->blank_count || lock->blank_count > 4u) return false;
    DsEnv empty;
    memset(&empty, 0, sizeof(empty));
    DsLockCollectCtx ctx = { lock, out };
    eval_body(dl, atoms,
              lock->first_query_atom,
              lock->first_query_atom + lock->query_atom_count,
              &empty, collect_lock_cb, &ctx);
    return true;
}

uint32_t ds_dl_find_contradictions(const DsDatalog *dl,
                                   DsContradiction *out, uint32_t max_out) {
    uint32_t found = 0u;
    for (uint32_t p = 0; p < DS_DL_MAX_PREDS && found < max_out; ++p) {
        for (uint32_t a = dl->pred_head[p]; a != 0u; a = dl->fact_next[a - 1u]) {
            const DsGroundFact *fa = &dl->facts[a - 1u];
            if (fa->arity < 2u || fa->epistemic_tag != 1u) continue; /* Claim */
            for (uint32_t b = dl->pred_head[p]; b != 0u; b = dl->fact_next[b - 1u]) {
                const DsGroundFact *fb = &dl->facts[b - 1u];
                if (fb->arity != fa->arity || fb->epistemic_tag != 2u) continue; /* Proof */
                if (fa->arg[0] == fb->arg[0] &&
                    DS_ARG_GET(fa->arg_types, 0u) == DS_ARG_GET(fb->arg_types, 0u) &&
                    fa->arg[1] != fb->arg[1]) {
                    out[found].claim_fact_idx = a - 1u;
                    out[found].proof_fact_idx = b - 1u;
                    if (++found >= max_out) return found;
                }
            }
        }
    }
    return found;
}

/* =========================================================================
 * 7-Rule Floor / Site Verifier (Forge Pass 4)
 * ========================================================================= */

static bool lock_matches_expected(const DsLockQueryRec *lk, const DsLockResults *r) {
    if (r->count != 1u) return false;
    for (uint8_t b = 0; b < lk->blank_count; ++b) {
        uint8_t expected_type = lk->blanks[b].kind == DS_BLANK_NUMBER ? DS_ARG_INT : DS_ARG_TERM;
        if (r->types[0][b] != expected_type || r->vals[0][b] != lk->blanks[b].expected_val) return false;
    }
    return true;
}

static bool eval_subset(DsDatalog *dl, const DsFloorCheckInput *in,
                        const bool *skip_room, const bool *skip_law) {
    ds_dl_clear(dl);
    DsRuleRec *active = (DsRuleRec *)malloc((in->rule_count + 1u) * sizeof(DsRuleRec));
    if (!active) return false;
    uint32_t acount = 0u;

    for (uint32_t r = 0; r < in->room_count; ++r) {
        if (skip_room && skip_room[r]) continue;
        const DsCheckRoom *rm = &in->rooms[r];
        for (uint32_t i = 0; i < rm->fact_count; ++i) {
            if (!ds_dl_add_fact(dl, &in->atoms[rm->first_fact + i])) { free(active); return false; }
        }
        for (uint32_t i = 0; i < rm->local_rule_count; ++i) {
            if (acount >= in->rule_count) { free(active); return false; }
            active[acount++] = in->rules[rm->first_local_rule + i];
        }
    }
    for (uint32_t l = 0; l < in->law_count; ++l) {
        if (skip_law && skip_law[l]) continue;
        const DsCheckLaw *lw = &in->laws[l];
        if (skip_room && lw->taught_count) {
            bool available = false;
            for (uint32_t t = 0; t < lw->taught_count; ++t) {
                uint32_t r = in->taught_rooms[lw->first_taught + t];
                if (r >= in->room_count) { free(active); return false; }
                if (!skip_room[r]) available = true;
            }
            if (!available) continue;
        }
        for (uint32_t i = 0; i < lw->rule_count; ++i) {
            const DsRuleRec *rr = &in->rules[lw->first_rule + i];
            if (rr->body_count == 0u) {
                /* Fact-only law (e.g., stone(iron-pig, 3)) */
                if (!ds_dl_add_fact(dl, &in->atoms[rr->head_atom_idx])) { free(active); return false; }
            } else {
                if (acount >= in->rule_count) { free(active); return false; }
                active[acount++] = *rr;
            }
        }
    }

    uint8_t max_s = 0u;
    bool ok = ds_dl_stratify(in->atoms, active, acount, &max_s);
    if (ok) ok = ds_dl_eval(dl, in->atoms, active, acount, max_s);
    free(active);
    return ok;
}

DsVerifyReport ds_dl_verify_floor(const DsFloorCheckInput *in) {
    DsVerifyReport rep;
    memset(&rep, 0, sizeof(rep));

    DsDatalog dl;
    if (!ds_dl_init(&dl, 512u)) {
        rep.code = DS_VFY_ERR_UNSTRATIFIABLE;
        return rep;
    }

    bool *skip_room = (bool *)calloc(in->room_count + 1u, sizeof(bool));
    bool *skip_law  = (bool *)calloc(in->law_count + 1u, sizeof(bool));
    if (!skip_room || !skip_law) {
        free(skip_room); free(skip_law); ds_dl_free(&dl);
        rep.code = DS_VFY_ERR_UNSTRATIFIABLE;
        return rep;
    }

    /* Rule 1: Full floor evaluation gives unique matching answer for every lock */
    if (!eval_subset(&dl, in, NULL, NULL)) {
        rep.code = DS_VFY_ERR_UNSTRATIFIABLE;
        goto cleanup;
    }

    for (uint32_t k = 0; k < in->lock_count; ++k) {
        DsLockResults res;
        ds_dl_query_lock(&dl, in->atoms, &in->locks[k], &res);
        if (res.count != 1u) {
            rep.code = DS_VFY_ERR_LOCK_NOT_UNIQUE;
            rep.lock_idx = k;
            rep.found_count = res.count;
            goto cleanup;
        }
        if (!lock_matches_expected(&in->locks[k], &res)) {
            rep.code = DS_VFY_ERR_LOCK_WRONG_ANSWER;
            rep.lock_idx = k;
            goto cleanup;
        }
    }

    /* Rule 2: Every clue room in a district is strictly necessary
     * (also strips any floor law taught exclusively by that clue room). */
    for (uint32_t k = 0; k < in->lock_count; ++k) {
        int8_t d = in->lock_districts[k];
        for (uint32_t r = 0; r < in->room_count; ++r) {
            if (!in->rooms[r].is_clue || in->rooms[r].district_idx != d) continue;

            memset(skip_room, 0, in->room_count * sizeof(bool));
            skip_room[r] = true;

            if (!eval_subset(&dl, in, skip_room, NULL)) {
                rep.code = DS_VFY_ERR_UNSTRATIFIABLE;
                goto cleanup;
            }
            DsLockResults res;
            ds_dl_query_lock(&dl, in->atoms, &in->locks[k], &res);
            if (lock_matches_expected(&in->locks[k], &res)) {
                rep.code = DS_VFY_ERR_CLUE_REDUNDANT;
                rep.lock_idx = k;
                rep.culprit_id = in->rooms[r].room_id;
                goto cleanup;
            }
        }
    }

    /* Rule 3 & Rule 4: Law necessity, local teaching, carried-law placement */
    for (uint32_t l = 0; l < in->law_count; ++l) {
        const DsCheckLaw *lw = &in->laws[l];
        if (lw->taught_count == 0u) {
            rep.code = DS_VFY_ERR_LAW_NOT_TAUGHT;
            rep.culprit_id = lw->law_id;
            goto cleanup;
        }

        memset(skip_law, 0, in->law_count * sizeof(bool));
        skip_law[l] = true;
        if (!eval_subset(&dl, in, NULL, skip_law)) {
            rep.code = DS_VFY_ERR_UNSTRATIFIABLE;
            goto cleanup;
        }

        for (uint32_t k = 0; k < in->lock_count; ++k) {
            DsLockResults res;
            ds_dl_query_lock(&dl, in->atoms, &in->locks[k], &res);
            if (!lock_matches_expected(&in->locks[k], &res) && lw->is_carried) {
                /* Carried law used by lock k must be re-taught off district k's clue path */
                int8_t d = in->lock_districts[k];
                bool taught_off_path = false;
                for (uint32_t t = 0; t < lw->taught_count; ++t) {
                    uint32_t rm_idx = in->taught_rooms[lw->first_taught + t];
                    if (rm_idx >= in->room_count) {
                        rep.code = DS_VFY_ERR_LAW_NOT_TAUGHT;
                        rep.culprit_id = lw->law_id;
                        goto cleanup;
                    }
                    const DsCheckRoom *rm = &in->rooms[rm_idx];
                    if (!(rm->is_clue && rm->district_idx == d)) {
                        taught_off_path = true;
                        break;
                    }
                }
                if (!taught_off_path) {
                    rep.code = DS_VFY_ERR_CARRIED_ON_PATH;
                    rep.lock_idx = k;
                    rep.culprit_id = lw->law_id;
                    goto cleanup;
                }
            }
        }
    }

    /* Rule 5: At least 4 distinct terms of every blank's kind on the floor */
    for (uint32_t k = 0; k < in->lock_count; ++k) {
        for (uint8_t b = 0; b < in->locks[k].blank_count; ++b) {
            uint8_t kind = in->locks[k].blanks[b].kind;
            if (kind == DS_BLANK_NUMBER) continue;
            uint32_t cands = 0u;
            uint32_t ids[4];
            for (uint32_t t = 0; t < in->term_count && cands < 4u; ++t) {
                if (in->terms[t].term_kind != kind) continue;
                uint32_t id = in->terms[t].term_id;
                uint32_t i = 0u;
                while (i < cands && ids[i] != id) ++i;
                if (i == cands) ids[cands++] = id;
            }
            if (cands < 4u) {
                rep.code = DS_VFY_ERR_FEW_CANDIDATES;
                rep.lock_idx = k;
                rep.culprit_id = (uint32_t)b;
                rep.found_count = cands;
                goto cleanup;
            }
        }
    }

    /* Rule 7: Detect cross-district interlocks */
    uint32_t needs[6] = {0};
    for (uint32_t k = 0; k < in->lock_count; ++k) {
        int8_t own_d = in->lock_districts[k];
        for (int8_t other_d = 0; other_d < 6; ++other_d) {
            if (other_d == own_d) continue;
            memset(skip_room, 0, in->room_count * sizeof(bool));
            bool any = false;
            for (uint32_t r = 0; r < in->room_count; ++r) {
                if (in->rooms[r].is_clue && in->rooms[r].district_idx == other_d) {
                    skip_room[r] = true;
                    any = true;
                }
            }
            if (!any) continue;
            if (!eval_subset(&dl, in, skip_room, NULL)) {
                rep.code = DS_VFY_ERR_UNSTRATIFIABLE;
                goto cleanup;
            }
            DsLockResults res;
            ds_dl_query_lock(&dl, in->atoms, &in->locks[k], &res);
            if (!lock_matches_expected(&in->locks[k], &res)) {
                uint32_t bit = 1u << (uint32_t)other_d;
                if (k < 16u) rep.interlock_mask[k] |= bit;
                if (own_d >= 0 && own_d < 6) needs[own_d] |= bit;
            }
        }
    }

    /* Transitive closure also catches cycles spanning three or more districts. */
    for (uint32_t via = 0; via < 6u; ++via) {
        for (uint32_t d = 0; d < 6u; ++d) {
            if (needs[d] & (1u << via)) needs[d] |= needs[via];
        }
    }
    for (uint32_t k = 0; k < in->lock_count; ++k) {
        int8_t d = in->lock_districts[k];
        if (d >= 0 && d < 6 && (needs[d] & (1u << d))) {
            rep.code = DS_VFY_ERR_INTERLOCK_CYCLE;
            rep.lock_idx = k;
            break;
        }
    }

cleanup:
    free(skip_room);
    free(skip_law);
    ds_dl_free(&dl);
    return rep;
}

/* =========================================================================
 * Built-in Self-Test: Floor 57 Weighing House (Witness-Bag Sum) & Pig Market
 * ========================================================================= */
#ifdef DS_DATALOG_SELFTEST

static DsAtomRec mk_atom2(uint16_t p, uint8_t t0, int32_t a0, uint8_t t1, int32_t a1) {
    DsAtomRec a; memset(&a, 0, sizeof(a));
    a.pred_id = p; a.arity = 2; a.arg_types = DS_ARG_PACK(t0, t1, 0);
    a.arg[0] = a0; a.arg[1] = a1; a.item_kind = DS_ITEM_ATOM; a.epistemic_tag = 2;
    return a;
}
static DsAtomRec mk_atom3(uint16_t p, uint8_t t0, int32_t a0, uint8_t t1, int32_t a1, uint8_t t2, int32_t a2) {
    DsAtomRec a; memset(&a, 0, sizeof(a));
    a.pred_id = p; a.arity = 3; a.arg_types = DS_ARG_PACK(t0, t1, t2);
    a.arg[0] = a0; a.arg[1] = a1; a.arg[2] = a2; a.item_kind = DS_ITEM_ATOM; a.epistemic_tag = 2;
    return a;
}
static DsAtomRec mk_arith(uint8_t op, int32_t dst_v, uint8_t t1, int32_t a1, uint8_t t2, int32_t a2) {
    DsAtomRec a; memset(&a, 0, sizeof(a));
    a.arity = 3; a.arg_types = DS_ARG_PACK(DS_ARG_VAR, t1, t2);
    a.arg[0] = dst_v; a.arg[1] = a1; a.arg[2] = a2;
    a.item_kind = DS_ITEM_ARITH; a.op_code = op;
    return a;
}
static DsAtomRec mk_cmp(uint8_t op, uint8_t t0, int32_t a0, uint8_t t1, int32_t a1) {
    DsAtomRec a; memset(&a, 0, sizeof(a));
    a.arity = 2; a.arg_types = DS_ARG_PACK(t0, t1, 0);
    a.arg[0] = a0; a.arg[1] = a1;
    a.item_kind = DS_ITEM_CMP; a.op_code = op;
    return a;
}
static DsAtomRec mk_sum(int32_t dst_v, int32_t sum_v, int32_t body_len) {
    DsAtomRec a; memset(&a, 0, sizeof(a));
    a.arity = 3; a.arg_types = DS_ARG_PACK(DS_ARG_VAR, DS_ARG_VAR, DS_ARG_INT);
    a.arg[0] = dst_v; a.arg[1] = sum_v; a.arg[2] = body_len;
    a.item_kind = DS_ITEM_SUM_AGG;
    return a;
}

int main(void) {
    /* Predicates */
    enum { P_STONE=1, P_BODY, P_BELT, P_SIDE, P_VOTES, P_WEIGHS, P_SIDE_WT, P_CARRIED };
    /* Terms */
    enum { T_PIG=1, T_WARDEN, T_ADA, T_BRANN, T_ROPE, T_SHUTTERS, T_KEEPERS,
           T_LAMPWIVES, T_CAGERS, T_SHUT_EAST };
    /* Var slots */
    enum { V_P=0, V_W, V_B, V_N, V_K, V_TMP, V_M, V_S, V_X, V_A, V_T, V_BV, V_D };

    DsAtomRec atoms[64];
    uint32_t na = 0;

    /* Room 0 (ballot-slate): indices [0..5] */
    uint32_t r0_f = na;
    atoms[na++] = mk_atom2(P_SIDE,  DS_ARG_TERM, T_SHUT_EAST, DS_ARG_TERM, T_SHUTTERS);
    atoms[na++] = mk_atom2(P_SIDE,  DS_ARG_TERM, T_SHUT_EAST, DS_ARG_TERM, T_KEEPERS);
    atoms[na++] = mk_atom3(P_VOTES, DS_ARG_TERM, T_WARDEN,    DS_ARG_TERM, T_SHUT_EAST, DS_ARG_TERM, T_SHUTTERS);
    atoms[na++] = mk_atom3(P_VOTES, DS_ARG_TERM, T_ADA,       DS_ARG_TERM, T_SHUT_EAST, DS_ARG_TERM, T_SHUTTERS);
    atoms[na++] = mk_atom3(P_VOTES, DS_ARG_TERM, T_BRANN,     DS_ARG_TERM, T_SHUT_EAST, DS_ARG_TERM, T_SHUTTERS);
    atoms[na++] = mk_atom3(P_VOTES, DS_ARG_TERM, T_ROPE,      DS_ARG_TERM, T_SHUT_EAST, DS_ARG_TERM, T_KEEPERS);

    /* Room 1 (members-hooks): indices [6..13] — Ada=7 and Brann=7 test witness-bag sum! */
    uint32_t r1_f = na;
    atoms[na++] = mk_atom2(P_BODY, DS_ARG_TERM, T_WARDEN, DS_ARG_INT, 8);
    atoms[na++] = mk_atom2(P_BODY, DS_ARG_TERM, T_ADA,    DS_ARG_INT, 7);
    atoms[na++] = mk_atom2(P_BODY, DS_ARG_TERM, T_BRANN,  DS_ARG_INT, 7);
    atoms[na++] = mk_atom2(P_BODY, DS_ARG_TERM, T_ROPE,   DS_ARG_INT, 11);
    atoms[na++] = mk_atom2(P_BELT, DS_ARG_TERM, T_WARDEN, DS_ARG_INT, 0);
    atoms[na++] = mk_atom2(P_BELT, DS_ARG_TERM, T_ADA,    DS_ARG_INT, 0);
    atoms[na++] = mk_atom2(P_BELT, DS_ARG_TERM, T_BRANN,  DS_ARG_INT, 0);
    atoms[na++] = mk_atom2(P_BELT, DS_ARG_TERM, T_ROPE,   DS_ARG_INT, 6);

    /* Law 0 (pig-weight, carried from 56): stone(iron-pig, 3) */
    uint32_t l0_h = na; atoms[na++] = mk_atom2(P_STONE, DS_ARG_TERM, T_PIG, DS_ARG_INT, 3);

    /* Law 1 (worn-weight): weighs(?p, ?w) :- body(?p,?b), belt(?p,?n), stone(pig,?k), ?tmp=?n*?k, ?w=?b+?tmp */
    uint32_t l1_h = na; atoms[na++] = mk_atom2(P_WEIGHS, DS_ARG_VAR, V_P, DS_ARG_VAR, V_W);
    uint32_t l1_b = na;
    atoms[na++] = mk_atom2(P_BODY,  DS_ARG_VAR,  V_P,   DS_ARG_VAR, V_B);
    atoms[na++] = mk_atom2(P_BELT,  DS_ARG_VAR,  V_P,   DS_ARG_VAR, V_N);
    atoms[na++] = mk_atom2(P_STONE, DS_ARG_TERM, T_PIG, DS_ARG_VAR, V_K);
    atoms[na++] = mk_arith(DS_ARITH_MUL, V_TMP, DS_ARG_VAR, V_N, DS_ARG_VAR, V_K);
    atoms[na++] = mk_arith(DS_ARITH_ADD, V_W,   DS_ARG_VAR, V_B, DS_ARG_VAR, V_TMP);

    /* Law 2 (weighed-vote):
     * side-weight(?m,?s,?w) :- side(?m,?s), ?w = sum ?x : votes(?p,?m,?s), weighs(?p,?x)
     * carried(?m,?s,?d)     :- side-weight(?m,?s,?a), side-weight(?m,?t,?b), ?s!=?t, ?a>?b, ?d=?a-?b */
    uint32_t l2a_h = na; atoms[na++] = mk_atom3(P_SIDE_WT, DS_ARG_VAR, V_M, DS_ARG_VAR, V_S, DS_ARG_VAR, V_W);
    uint32_t l2a_b = na;
    atoms[na++] = mk_atom2(P_SIDE,   DS_ARG_VAR, V_M, DS_ARG_VAR, V_S);
    atoms[na++] = mk_sum(V_W, V_X, 2);
    atoms[na++] = mk_atom3(P_VOTES,  DS_ARG_VAR, V_P, DS_ARG_VAR, V_M, DS_ARG_VAR, V_S);
    atoms[na++] = mk_atom2(P_WEIGHS, DS_ARG_VAR, V_P, DS_ARG_VAR, V_X);

    uint32_t l2b_h = na; atoms[na++] = mk_atom3(P_CARRIED, DS_ARG_VAR, V_M, DS_ARG_VAR, V_S, DS_ARG_VAR, V_D);
    uint32_t l2b_b = na;
    atoms[na++] = mk_atom3(P_SIDE_WT, DS_ARG_VAR, V_M, DS_ARG_VAR, V_S, DS_ARG_VAR, V_A);
    atoms[na++] = mk_atom3(P_SIDE_WT, DS_ARG_VAR, V_M, DS_ARG_VAR, V_T, DS_ARG_VAR, V_BV);
    atoms[na++] = mk_cmp(DS_CMP_NEQ, DS_ARG_VAR, V_S, DS_ARG_VAR, V_T);
    atoms[na++] = mk_cmp(DS_CMP_GT,  DS_ARG_VAR, V_A, DS_ARG_VAR, V_BV);
    atoms[na++] = mk_arith(DS_ARITH_SUB, V_D, DS_ARG_VAR, V_A, DS_ARG_VAR, V_BV);

    /* Lock Query: carried(shut-east, ?s, ?d) */
    uint32_t q0 = na;
    atoms[na++] = mk_atom3(P_CARRIED, DS_ARG_TERM, T_SHUT_EAST, DS_ARG_VAR, V_S, DS_ARG_VAR, V_D);

    DsRuleRec rules[4] = {
        { 0, 0, l0_h,  0,     0, 0, 0, 0 },
        { 1, 0, l1_h,  l1_b,  5, 0, 0, 1 },
        { 2, 0, l2a_h, l2a_b, 4, 0, 0x02, 2 },
        { 3, 0, l2b_h, l2b_b, 5, 0, 0, 2 }
    };

    /* Rooms: 0=ballot-slate (clue), 1=members-hooks (clue), 2=weigh-beam (pure-law clue), 3=stamp-bench (cache) */
    DsCheckRoom rooms[4] = {
        { 100, 0, 1, r0_f, 6, 0, 0 },
        { 101, 0, 1, r1_f, 8, 0, 0 },
        { 102, 0, 1, 0,    0, 0, 0 },
        { 103, 1, 0, 0,    0, 0, 0 }
    };
    uint32_t taught[3] = { 3, 1, 2 }; /* pig-weight->stamp-bench, worn-weight->members-hooks, weighed-vote->weigh-beam */
    DsCheckLaw laws[3] = {
        { 10, 1, 0, 1, 0, 1 }, /* pig-weight (carried, taught off-path in cache room 3) */
        { 11, 0, 1, 1, 1, 1 }, /* worn-weight (taught in clue room 1) */
        { 12, 0, 2, 2, 2, 1 }  /* weighed-vote (taught in pure-law clue room 2) */
    };

    DsLockQueryRec lock;
    memset(&lock, 0, sizeof(lock));
    lock.lock_id = 1; lock.first_query_atom = q0; lock.query_atom_count = 1; lock.blank_count = 2;
    lock.blanks[0] = (DsLockBlank){ DS_TERM_FACTION, V_S, 0, T_KEEPERS };
    lock.blanks[1] = (DsLockBlank){ DS_BLANK_NUMBER, V_D, 0, 7 };
    int8_t lock_dists[1] = { 0 };

    /* 4 faction terms on the floor to satisfy Rule 5 */
    DsTermRec terms[4] = {
        { {0,0,0}, T_SHUTTERS,  0, DS_TERM_FACTION, 0 },
        { {0,0,0}, T_KEEPERS,   0, DS_TERM_FACTION, 0 },
        { {0,0,0}, T_LAMPWIVES, 0, DS_TERM_FACTION, 0 },
        { {0,0,0}, T_CAGERS,    0, DS_TERM_FACTION, 0 }
    };

    DsFloorCheckInput in = {
        atoms, na, rules, 4, rooms, 4, laws, 3, taught, &lock, 1, lock_dists, terms, 4
    };

    DsVerifyReport rep = ds_dl_verify_floor(&in);
    printf("Floor 57 Weighing House check -> code=%d (expected 0=OK)\n", rep.code);
    if (rep.code != DS_VFY_OK) return 1;

    terms[3].term_id = terms[0].term_id;
    if (ds_dl_verify_floor(&in).code != DS_VFY_ERR_FEW_CANDIDATES) return 1;
    terms[3].term_id = T_CAGERS;

    /* Negative test: moving carried law pig-weight onto district 0's clue path must trigger Rule 4 */
    taught[0] = 0;
    rep = ds_dl_verify_floor(&in);
    printf("Carried-law on clue path test -> code=%d (expected 6=CARRIED_ON_PATH)\n", rep.code);
    return (rep.code == DS_VFY_ERR_CARRIED_ON_PATH) ? 0 : 1;
}
#endif

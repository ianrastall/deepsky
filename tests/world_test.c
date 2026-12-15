/* Run via tests/run.ps1 in a disposable quick world. */
#include "ds_world.h"
#include <assert.h>
#include <stdio.h>
#ifdef NDEBUG
#error These tests require assertions enabled.
#endif

static DsWorld w;
static char msg[256];

static void test_interlocks(void) {
    DsAtomRec atoms[4] = {0};
    DsCheckRoom rooms[2] = {0};
    DsLockQueryRec locks[2] = {0};
    int8_t districts[2] = {0, 1};
    for (uint32_t i = 0; i < 2; ++i) {
        atoms[i].pred_id = (uint16_t)i;
        atoms[i].arity = 1;
        atoms[i].arg_types = DS_ARG_INT;
        atoms[i].arg[0] = 42;
        atoms[2 + i] = atoms[i];
        atoms[2 + i].arg_types = DS_ARG_VAR;
        atoms[2 + i].arg[0] = 0;
        rooms[i].first_fact = i;
        rooms[i].fact_count = 1;
        rooms[i].is_clue = 1;
        rooms[i].district_idx = districts[i];
        locks[i].first_query_atom = 2;
        locks[i].query_atom_count = 2;
        locks[i].blank_count = 1;
        locks[i].blanks[0].kind = DS_BLANK_NUMBER;
        locks[i].blanks[0].expected_val = 42;
    }
    DsFloorCheckInput input = { atoms, 4, NULL, 0, rooms, 2, NULL, 0, NULL, locks, 2, districts, NULL, 0 };
    assert(ds_dl_verify_floor(&input).code == DS_VFY_ERR_INTERLOCK_CYCLE);
    locks[0].query_atom_count = 1;
    DsVerifyReport report = ds_dl_verify_floor(&input);
    assert(report.code == DS_VFY_OK && report.interlock_mask[1] == 1);
}

static void test_vm(void) {
    DsExecCtx ctx = {0};
    DsEffectOp rest = { DS_OP_APPLY_REST, DS_TGT_ALL_ALLIES, 0, 0, 1, 1, 0 };
    w.vm.vessel.supply = 0;
    w.vm.actors[0].base.focus = 0;
    uint64_t ticks = w.vm.world_ticks;
    assert(ds_vm_exec(&w.vm, &ctx, &rest, 1));
    assert(ctx.outcome == DS_OUT_FAIL && !w.vm.actors[0].base.focus && w.vm.world_ticks == ticks);
    w.vm.vessel.supply = 1;
    assert(ds_vm_exec(&w.vm, &ctx, &rest, 1));
    assert(ctx.outcome == DS_OUT_SUCCESS && w.vm.actors[0].base.focus && !w.vm.vessel.supply);

    DsEffectOp learn = { DS_OP_LEARN_LAW, DS_TGT_SELF, 0, 1, 5601, 0, 0 };
    uint32_t laws = w.vm.law_count;
    assert(ds_vm_exec(&w.vm, &ctx, &learn, 1));
    learn.sub_op = 2;
    assert(ds_vm_exec(&w.vm, &ctx, &learn, 1));
    assert(ctx.outcome == DS_OUT_SUCCESS && w.vm.law_count == laws + 1 && w.vm.laws[laws].status == 2);

    DsEffectOp link = { DS_OP_SET_LINK_STATE, DS_TGT_SPACE, 0, 1, 0, 0, 0 };
    assert(ds_vm_exec(&w.vm, &ctx, &link, 1));
    assert(ds_world_link_state(&w, &w.planet.links[0]) == 1);
}

static void test_lock(void) {
    assert(w.cur_lock && w.cur_lock->lock_id == 0);
    int32_t answer = w.cur_lock->blanks[0].expected_val;
    int32_t choice = -1;
    assert(!ds_world_submit_lock(&w, &choice, 1, msg, sizeof(msg)));
    assert(ds_world_lock_attempts(&w, 0) == 0);
    choice = answer + 1;
    assert(!ds_world_submit_lock(&w, &choice, 1, msg, sizeof(msg)));
    assert(ds_world_lock_attempts(&w, 0) == 1);
    int32_t coins = w.vm.currency[0];
    assert(ds_world_submit_lock(&w, &answer, 1, msg, sizeof(msg)));
    assert(ds_world_submit_lock(&w, &answer, 1, msg, sizeof(msg)));
    assert(w.vm.currency[0] == coins + (int32_t)w.cur_lock->reward_value * 85 / 100);
}

/* Compare against the original full scan at hubs, stairs, rooms and minor sites. */
static void test_index(void) {
    for (uint16_t b = 0; b < 5; ++b) {
        const DsPlanetView *p = &w.planet;
        assert(ds_world_enter(&w, b, 0, 0, 0));
        for (uint32_t s = 0; s < p->site_count; ++s) {
            const DsSiteIndex *idx = &p->index[s];
            assert(idx->links <= idx->mechs && idx->mechs <= idx->locks && idx->locks <= idx[1].links);
            assert(idx->mechs - idx->links < 40);
            for (uint32_t i = idx->links; i < idx->mechs; ++i) {
                const DsLinkRec *lk = &p->links[p->refs[i]];
                assert(lk->from_site == s || (lk->to_body_id == DS_NONE_U16 && lk->to_site == s));
                if (i > idx->links) assert(p->refs[i] > p->refs[i-1]);
            }
        }
        for (uint32_t s = 0; s < p->site_count; s += 31) {
            for (uint16_t l = 0; l < 2; ++l) {
                for (uint16_t r = 0; r < 3; ++r) {
                    assert(ds_world_enter(&w, b, s, l, r));
                    const DsWorldCoord c = w.vm.party_coord;
                    uint32_t n = 0;
                    for (uint32_t i = 0; i < p->link_count; ++i) {
                        const DsLinkRec *lk = &p->links[i];
                        bool f = lk->from_site == s && lk->from_level == c.level_id && lk->from_space == c.space_id;
                        bool rev = lk->back_way != 0xFF && lk->to_body_id == DS_NONE_U16 &&
                                   lk->to_site == s && lk->to_level == c.level_id && lk->to_space == c.space_id;
                        if (f || rev) {
                            assert(n < w.exit_count && w.exits[n].link_id == lk->link_id);
                            ++n;
                        }
                    }
                    assert(n == w.exit_count);
                }
            }
        }
    }
    assert(ds_world_enter(&w, 0, 0, 0, 0));
}

static void test_travel(void) {
    uint32_t exit_idx = 0;
    while (exit_idx < w.exit_count && w.exits[exit_idx].to_body_id != 1) ++exit_idx;
    assert(exit_idx < w.exit_count);
    assert(w.exits[exit_idx].fuel_cost == 12 && w.exits[exit_idx].travel_ticks == 2);
    w.vm.vessel.fuel = 11;
    uint64_t t = w.vm.world_ticks;
    assert(!ds_world_travel_exit(&w, exit_idx, msg, sizeof(msg)));
    assert(w.vm.vessel.fuel == 11 && w.vm.world_ticks == t && w.planet.body_id == 0);
    int32_t coin = w.vm.currency[0];
    assert(ds_world_refuel(&w, msg, sizeof(msg)));
    assert(w.vm.vessel.fuel == 31 && w.vm.currency[0] == coin - 20 && w.vm.world_ticks == t + 1);
    int16_t fuel = w.vm.vessel.fuel;
    uint64_t ticks = w.vm.world_ticks;
    const DsSpaceRec *start = w.cur_space;
    const char *moon = "test world/body-001-silt-moon.bin";
    assert(rename(moon, "moon.bak") == 0);
    assert(!ds_world_travel_exit(&w, exit_idx, msg, sizeof(msg)));
    assert(w.vm.vessel.fuel == fuel && w.vm.world_ticks == ticks && w.cur_space == start);
    assert(rename("moon.bak", moon) == 0);
    assert(ds_world_travel_exit(&w, exit_idx, msg, sizeof(msg)));
    assert(w.planet.body_id == 1 && w.vm.vessel.fuel == fuel - 12 && w.vm.world_ticks == ticks + 2);
    assert(!ds_world_lock_is_solved(&w, 0) && !ds_world_lock_attempts(&w, 0));
    assert(ds_world_link_state(&w, &w.planet.links[0]) == 0);
    w.vm.currency[0] = 3;
    assert(ds_world_refuel(&w, msg, sizeof(msg)) && w.vm.vessel.fuel == 22 && !w.vm.currency[0]);
    assert(!ds_world_refuel(&w, msg, sizeof(msg)));
    w.vm.currency[0] = coin;
    w.vm.vessel.fuel = 99;
    assert(ds_world_refuel(&w, msg, sizeof(msg)) && w.vm.vessel.fuel == 100 && w.vm.currency[0] == coin - 1);
    assert(!ds_world_refuel(&w, msg, sizeof(msg)));
    for (uint32_t i = 0; i < w.exit_count; ++i) {
        if (w.exits[i].to_body_id == 0) {
            assert(ds_world_travel_exit(&w, i, msg, sizeof(msg)));
            break;
        }
    }
    assert(w.planet.body_id == 0 && w.vm.vessel.fuel == 88);
    assert(ds_world_enter(&w, 0, 0, 1, 0));
    assert(!ds_world_refuel(&w, msg, sizeof(msg)) && w.vm.vessel.fuel == 88);
}

static void test_mechanisms(void) {
    assert(ds_world_enter(&w, 0, 0, 0, 1));
    assert(ds_world_operate_mech(&w, 0, msg, sizeof(msg)));
    assert(ds_world_enter(&w, 1, 0, 0, 1));
    assert(w.vm.space_ch[DS_SPCH_POWER] == 60);
    assert(ds_world_operate_mech(&w, 0, msg, sizeof(msg)));
    assert(w.vm.mech_state_count == 2 && w.vm.mech_states[1].state == 1);
    assert(w.vm.space_ch[DS_SPCH_POWER] == 60);
    assert(ds_world_enter(&w, 1, 0, 0, 2));
    assert(w.vm.space_ch[DS_SPCH_POWER] == 100);

    /* A second cycle on a flooded site has no matching trigger. */
    assert(ds_world_enter(&w, 0, 1024, 0, 1));
    assert(w.vm.space_ch[DS_SPCH_WATER] == 55);
    assert(ds_world_operate_mech(&w, 0, msg, sizeof(msg)));
    assert(ds_world_operate_mech(&w, 0, msg, sizeof(msg)));
    assert(w.vm.space_ch[DS_SPCH_WATER] == 55);
    assert(ds_world_enter(&w, 0, 1024, 0, 2));
    assert(w.vm.space_ch[DS_SPCH_WATER] == 15);
}

static void test_save(void) {
    ds_vm_rng_next(&w.vm);
    assert(ds_world_save_delta(&w, 2, -1, 3, 1) == DS_BIN_OK);
    uint64_t next = ds_vm_rng_next(&w.vm);
    ds_world_close(&w);
    uint8_t hero, facing;
    int8_t x, y;
    assert(ds_world_open(&w, "test world", 7, &hero, &x, &y, &facing));
    assert(hero == 2 && x == -1 && y == 3 && facing == 1);
    assert(w.vm.space_ch[DS_SPCH_WATER] == 15 && ds_vm_rng_next(&w.vm) == next);
    assert(ds_world_lock_is_solved(&w, 0) && ds_world_lock_attempts(&w, 0) == 1);
    assert(ds_world_enter(&w, 1, 0, 0, 2));
    assert(!ds_world_lock_is_solved(&w, 0) && w.vm.space_ch[DS_SPCH_POWER] == 100);
    assert(ds_world_enter(&w, 1, 0, 0, 1));
    assert(ds_world_operate_mech(&w, 0, msg, sizeof(msg)) && w.vm.mech_states[1].state == 0);

    DsSaveMeta meta = {0};
    meta.party_coord = w.vm.party_coord;
    DsHeroState heroes[DS_PARTY_SIZE];
    for (unsigned i = 0; i < DS_PARTY_SIZE; ++i) heroes[i] = w.vm.actors[i].base;
    uint64_t seed = w.sys.bin.header->world_seed;
    uint64_t other_manifest = w.sys.bin.header->content_hash ^ 1;
    ds_world_close(&w);
    DsBinWriter writer;
    ds_bin_writer_init(&writer);
    assert(ds_bin_writer_add(&writer, DS_TAG_META, sizeof(meta), 1, &meta, 0));
    assert(ds_bin_writer_add(&writer, DS_TAG_PRTY, sizeof(*heroes), DS_PARTY_SIZE, heroes, 0));
    const char *path = "test world/journey.delta";
    assert(ds_bin_writer_commit(&writer, path, DS_FILE_DELTA, seed, 7, 1, 0) == DS_BIN_OK);
    assert(ds_world_open(&w, "test world", 7, NULL, NULL, NULL, NULL) && w.has_delta_file);
    ds_world_close(&w);
    assert(ds_bin_writer_commit(&writer, path, DS_FILE_DELTA, seed + 1, 7, 1, 0) == DS_BIN_OK);
    assert(!ds_world_open(&w, "test world", 7, NULL, NULL, NULL, NULL));
    assert(w.last_err[0] && !w.sys.bin.base && !w.core.bin.base && !w.datalog.facts);
    assert(ds_bin_writer_add(&writer, DS_TAG_DSYS, sizeof(other_manifest), 1, &other_manifest, 0));
    assert(ds_bin_writer_commit(&writer, path, DS_FILE_DELTA, seed, 7, 1, 0) == DS_BIN_OK);
    assert(!ds_world_open(&w, "test world", 7, NULL, NULL, NULL, NULL));
}

int main(void) {
    test_interlocks();
    assert(ds_world_open(&w, "test world", 7, NULL, NULL, NULL, NULL));
    test_index();
    test_vm();
    test_lock();
    test_travel();
    test_mechanisms();
    test_save();
    puts("World regression tests passed.");
    return 0;
}

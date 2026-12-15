/* Run via tests/run.ps1 in a disposable quick world. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "ds_world.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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
    /* This passage is the only return from room 1. A cached route must
     * become unavailable when the VM closes it. */
    assert(ds_world_enter(&w, 0, 0, 0, 1));
    ticks = w.vm.world_ticks;
    assert(ds_world_port_ticks(&w) == UINT32_MAX);
    assert(!ds_world_travel_to_port(&w, msg, sizeof(msg)));
    assert(w.vm.world_ticks == ticks && w.cur_space->space_id == 1);
    assert(ds_world_enter(&w, 0, 0, 0, 0));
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

static void test_starts(void) {
    uint32_t first = 0;
    bool varied = false;
    for (unsigned i=0; i<12; ++i) {
        assert(ds_world_open(&w, "test world", 7, NULL, NULL, NULL, NULL));
        assert(!w.has_delta_file && w.planet.body_id == 0 && w.cur_level && w.cur_site->level_count);
        assert(!w.cur_space->space_id && !w.cur_space->level_id && w.cur_space->space_kind == DS_SPACE_HUB);
        assert(w.exit_count && w.planet.routes.hubs == 384 && w.planet.routes.launch);
        assert(w.vm.world_ticks == 1 && w.vm.vessel.fuel == DS_START_FUEL);
        assert(ds_world_port_ticks(&w) != UINT32_MAX);
        if (i == 0) first = w.cur_site->site_id;
        else if (first != w.cur_site->site_id) varied = true;
        if (i < 11) ds_world_close(&w);
    }
    assert(varied);
}

/* Independent of the graph builder, each non-port location must expose
 * a playable exit that reduces its remaining travel time by the exact cost. */
static void check_way_home(void) {
    uint32_t cost = ds_world_port_ticks(&w);
    assert(cost != UINT32_MAX);
    if (ds_world_at_port(&w)) {
        assert(cost == 0);
        return;
    }
    DsWorldCoord old = w.vm.party_coord;
    for (uint32_t i=0; i<w.exit_count; ++i) {
        DsExitView e = w.exits[i];
        if (e.to_body_id != DS_NONE_U16 || e.state == 1 || e.state == 2) continue;
        assert(ds_world_travel_exit(&w, i, msg, sizeof(msg)));
        uint32_t next = ds_world_port_ticks(&w);
        assert(ds_world_enter(&w, 0, old.site_id, old.level_id, old.space_id));
        if (next < cost && cost-next == e.travel_ticks) return;
    }
    assert(0 && "No playable route toward the spaceport");
}

static void test_stranded_routes(void) {
    /* Change a private copy of the quick world's links. The real file
     * and its checked header and section directory remain untouched. */
    DsBinFile copy = w.planet.bin;
    uint8_t *bytes = malloc(copy.size);
    assert(bytes);
    memcpy(bytes, copy.base, copy.size);
    copy.base = bytes;
    uint32_t n;
    DsLinkRec *links = (DsLinkRec *)ds_bin_section(&copy, DS_TAG_LINK, sizeof(DsLinkRec), &n);
    assert(links && n && links[0].from_space == 0 && links[0].to_space == 1);
    links[0].back_way = 0xff;
    const DsSystemView *sys = &w.sys;
    DsPortRoutes r;
    assert(ds_home_routes(&copy, sys->bodies, sys->body_count, sys->orbits, sys->orbit_count, NULL, 0, &r));
    assert(r.launch && r.reachable < r.locations && r.ticks[1] == UINT32_MAX);
    free(r.ticks);
    links[0] = w.planet.links[0];
    for (uint32_t i=0;i<n;++i)
        if (links[i].to_body_id != DS_NONE_U16) links[i].init_state = 2;
    assert(ds_home_routes(&copy, sys->bodies, sys->body_count, sys->orbits, sys->orbit_count, NULL, 0, &r));
    assert(!r.launch && r.reachable == r.locations);
    free(r.ticks);
    free(bytes);
}

static void test_routes(void) {
    uint32_t checked = 0;
    const DsPlanetView *p = &w.planet;
    for (uint32_t i=0; i<p->site_count; ++i) {
        const DsSiteRec *site = &p->sites[i];
        uint16_t levels = site->level_count ? site->level_count : 1;
        for (uint16_t j=0; j<levels; ++j) {
            uint16_t count = site->level_count ? p->levels[site->first_level+j].space_count : 1;
            for (uint16_t k=0; k<count; ++k) {
                assert(ds_world_enter(&w, 0, i, j, k));
                check_way_home();
                ++checked;
            }
        }
    }
    assert(checked == 8832 && checked == p->routes.reachable);
    assert(ds_world_enter(&w, 0, 20, 1, 3));
    /* Three rooms, a stair, nineteen roads and one regional crossing. */
    uint32_t cost = 3*2 + 3 + 19*4 + 6;
    assert(ds_world_port_ticks(&w) == cost);
    uint64_t before = w.vm.world_ticks;
    assert(ds_world_travel_to_port(&w,msg,sizeof(msg)));
    assert(ds_world_at_port(&w) && w.vm.world_ticks == before+cost && w.vm.vessel.fuel == DS_START_FUEL);
    assert(!ds_world_travel_to_port(&w,msg,sizeof(msg)));
    assert(w.vm.world_ticks == before+cost);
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
    assert(!ds_world_travel_to_port(&w,msg,sizeof(msg)) && w.planet.body_id == 1);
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
    assert(w.cur_site->site_id == 1024 && w.cur_space->space_id == 2 && w.has_delta_file);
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

static void test_embedded_world(void) {
    /* Isolate saves even when this test is launched outside the runner. */
    assert(CreateDirectoryW(L"test profile Ω", NULL));
    assert(SetEnvironmentVariableW(L"LOCALAPPDATA", L"test profile Ω"));
    assert(ds_world_open(&w, NULL, 7, NULL, NULL, NULL, NULL));
    assert(w.embedded && !w.has_delta_file && w.planet.body_id == 0);
    assert(!w.core.bin.map_handle && !w.sys.bin.map_handle);
    assert(GetFileAttributesW(L"test profile Ω\\DeepSky v3") == INVALID_FILE_ATTRIBUTES);
    for (uint16_t id = 0; id < 5; ++id) {
        assert(ds_world_enter(&w, id, 0, 0, 0));
        assert(w.planet.body_id == id && !w.planet.bin.map_handle);
    }
    assert(ds_world_enter(&w, 1, 0, 0, 2));
    assert(ds_world_save_delta(&w, 2, -1, 3, 1) == DS_BIN_OK);
    assert(strstr(w.save_path, "\\DeepSky v3\\journey-007-"));
    ds_world_close(&w);
    uint8_t hero, facing;
    int8_t x, y;
    assert(ds_world_open(&w, NULL, 7, &hero, &x, &y, &facing));
    assert(w.has_delta_file && w.planet.body_id == 1 && w.cur_space->space_id == 2);
    assert(hero == 2 && x == -1 && y == 3 && facing == 1);
    ds_world_close(&w);
}

int main(void) {
    test_embedded_world();
    test_interlocks();
    test_starts();
    test_stranded_routes();
    test_routes();
    test_index();
    test_vm();
    test_lock();
    test_travel();
    test_mechanisms();
    test_save();
    puts("World regression tests passed.");
    return 0;
}

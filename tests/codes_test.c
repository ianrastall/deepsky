/* Verify zero-copy mounting, S#P#Z#C#D#F#R# codes, and dispatch routing. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ds_world.h"

static void fail(const char *msg) {
    fprintf(stderr, "[FAIL] %s\n", msg);
    exit(1);
}

static void check(bool cond, const char *msg) {
    if (!cond) fail(msg);
}

static bool is_clean_upper_code(const char *s) {
    if (!s || s[0] != 'S') return false;
    for (const char *p = s; *p; ++p) {
        bool ok = (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9');
        if (!ok) return false;
    }
    return true;
}

int main(int argc, char **argv) {
    const char *mod_root = (argc > 1 && argv[1][0]) ? argv[1] : "bin\\modules";
    check(SetEnvironmentVariableA("DEEPSKY_MODULES_DIR", mod_root) != 0,
          "SetEnvironmentVariableA(DEEPSKY_MODULES_DIR) failed");

    check(CreateDirectoryW(L"codes_profile", NULL) || GetLastError() == ERROR_ALREADY_EXISTS,
          "CreateDirectoryW(codes_profile) failed");
    wchar_t abs_prof[MAX_PATH];
    check(GetFullPathNameW(L"codes_profile", MAX_PATH, abs_prof, NULL) > 0, "GetFullPathNameW failed");
    check(SetEnvironmentVariableW(L"LOCALAPPDATA", abs_prof) != 0, "SetEnvironmentVariableW(LOCALAPPDATA) failed");

    DsModuleInfo mods[DS_MAX_MODULES];
    unsigned count = ds_world_scan_modules(mods, DS_MAX_MODULES);
    check(count > 0u, "ds_world_scan_modules found 0 modules");

    DsWorld w;
    uint8_t hero = 0, facing = 0;
    int8_t px = 0, py = 0;
    if (!ds_world_open_module(&w, mods[0].dir, mods[0].system_id, mods[0].name, &hero, &px, &py, &facing)) {
        fprintf(stderr, "[FAIL] ds_world_open_module: %s\n", w.last_err);
        return 1;
    }

    /* 1. Zero-copy SIDX/SREF/LINK/PTCK verification */
    check((w.planet.bin.header->header_flags & DS_HDR_EXPANDED_LINKS) != 0u,
          "Initial planet missing DS_HDR_EXPANDED_LINKS flag");
    check(!w.planet.owned_links && !w.planet.owned_index && !w.planet.owned_refs,
          "Initial planet fell back to heap allocation instead of zero-copy SIDX/SREF/LINK");

    uint32_t hub_site = w.sys.bodies[0].primary_hub_site;
    check(ds_world_enter(&w, 0u, hub_site, 0u, 0u), "ds_world_enter(P1 primary hub) failed");
    check(!w.planet.owned_links && !w.planet.owned_index && !w.planet.owned_refs,
          "P1 fell back to heap allocation for links/index/refs");
    check(!(w.vm.link_count == 0u && w.planet.routes.owned_ticks != NULL),
          "P1 fell back to runtime BFS instead of zero-copy PTCK");
    check(ds_world_port_ticks(&w) == 0u, "Expected 0 ticks to port at P1 primary hub");

    /* 2. Pure code naming across all bodies and active segments */
    for (uint32_t i = 0u; i < w.sys.body_count; ++i) {
        char pcode[16];
        snprintf(pcode, sizeof(pcode), "P%u", i + 1u);
        const char *bname = ds_bin_str(&w.sys.bin, w.sys.bodies[i].name, NULL);
        check(bname && strcmp(bname, pcode) == 0, "Body manifest name must be P# code");
    }

    char exp_mod[16], exp_top[32], exp_loc[64];
    snprintf(exp_mod, sizeof(exp_mod), "S%u", (unsigned)w.system_id);
    snprintf(exp_top, sizeof(exp_top), "S%u / P1", (unsigned)w.system_id);
    snprintf(exp_loc, sizeof(exp_loc), "S%uP1Z1C1D1F1R1", (unsigned)w.system_id);
    check(strcmp(mods[0].name, exp_mod) == 0, "Module name must be S#");
    check(strcmp(w.top_code, exp_top) == 0, "top_code must be 'S# / P1'");
    check(strcmp(w.lex_seg[5], "Z1C1D1") == 0, "Primary hub breadcrumb code must be Z1C1D1");
    check(strcmp(w.space_name, "F1 / R1") == 0, "Primary hub room name must be 'F1 / R1'");
    check(strcmp(w.loc_code, exp_loc) == 0 && strcmp(w.full_coord, exp_loc) == 0,
          "Primary hub full loc_code mismatch");

    check(w.exit_count > 0u, "Primary hub has no exits");
    for (uint32_t i = 0u; i < w.exit_count; ++i) {
        check(is_clean_upper_code(w.exits[i].coord_label), "Exit coord_label is not clean uppercase code");
    }

    /* 3. Hierarchical Z/C/D round-trip on non-zero zone, country, dungeon, floor, room */
    check(w.planet.zone_count >= 2u && w.planet.zones[1].region_count >= 2u, "Expected multi-zone/country planet");
    uint32_t target_reg = w.planet.zones[1].first_region + 1u;
    uint32_t built_in_reg = UINT32_MAX, reg_first = UINT32_MAX;
    for (uint32_t i = 0u; i < w.planet.site_count; ++i) {
        if (w.planet.sites[i].region_id == target_reg) {
            if (reg_first == UINT32_MAX) reg_first = i;
            if (w.planet.sites[i].level_count >= 2u && i > reg_first) { built_in_reg = i; break; }
        }
    }
    check(built_in_reg != UINT32_MAX, "Expected built multi-floor site in Z2C2");
    check(ds_world_enter(&w, 0u, built_in_reg, 1u, 2u), "Enter Z2C2 built site failed");
    uint32_t local_d = (built_in_reg - reg_first) + 1u;
    char exp_zcd[32], exp_deep[64];
    snprintf(exp_zcd, sizeof(exp_zcd), "Z2C2D%u", local_d);
    snprintf(exp_deep, sizeof(exp_deep), "S%uP1Z2C2D%uF2R3", (unsigned)w.system_id, local_d);
    check(strcmp(w.lex_seg[5], exp_zcd) == 0, "Breadcrumb Z2C2D# mismatch");
    check(strcmp(w.space_name, "F2 / R3") == 0, "Room title F2 / R3 mismatch");
    check(strcmp(w.loc_code, exp_deep) == 0, "Deep loc_code mismatch");

    DsWorldCoord parsed = {0};
    check(ds_world_parse_code(&w, w.loc_code, &parsed), "Round-trip parse failed");
    check(parsed.system_id == w.system_id && parsed.body_id == 0u &&
          parsed.site_id == built_in_reg && parsed.level_id == 1u && parsed.space_id == 2u,
          "Parsed deep coord mismatch");

    /* Case-insensitive, hyphenated, and relative shorthands */
    char alt[64];
    snprintf(alt, sizeof(alt), "s%u-p1-z2-c2-d%u-f1-r2", (unsigned)w.system_id, local_d);
    check(ds_world_parse_code(&w, alt, &parsed) && parsed.site_id == built_in_reg &&
          parsed.level_id == 0u && parsed.space_id == 1u,
          "Lowercase hyphenated code parse failed");
    check(ds_world_parse_code(&w, "R4", &parsed) && parsed.site_id == built_in_reg &&
          parsed.level_id == 1u && parsed.space_id == 3u,
          "Relative room shorthand R4 failed");
    check(ds_world_parse_code(&w, "F1R2", &parsed) && parsed.site_id == built_in_reg &&
          parsed.level_id == 0u && parsed.space_id == 1u,
          "Relative floor/room shorthand F1R2 failed");
    check(ds_world_parse_code(&w, "Z1C1D1", &parsed) && parsed.site_id == 0u &&
          parsed.level_id == 0u && parsed.space_id == 0u,
          "Relative Z1C1D1 shorthand failed");

    /* 4. Unbuilt surface site omits F and R, titles as D#, breadcrumbs as Z#C# */
    uint32_t minor_site = UINT32_MAX;
    for (uint32_t i = reg_first; i < w.planet.site_count && w.planet.sites[i].region_id == target_reg; ++i) {
        if (w.planet.sites[i].level_count == 0u) { minor_site = i; break; }
    }
    check(minor_site != UINT32_MAX, "Expected minor surface site in Z2C2");
    check(ds_world_enter(&w, 0u, minor_site, 0u, 0u), "Could not enter minor surface site");
    check(is_clean_upper_code(w.loc_code), "Surface minor site code not clean uppercase");
    check(strchr(w.loc_code, 'F') == NULL && strchr(w.loc_code, 'R') == NULL,
          "Surface minor site loc_code should omit F and R");
    check(strcmp(w.lex_seg[6], "Z2C2") == 0, "Surface breadcrumb prefix must be Z2C2");
    char exp_minor_d[24];
    snprintf(exp_minor_d, sizeof(exp_minor_d), "D%u", (minor_site - reg_first) + 1u);
    check(strcmp(w.space_name, exp_minor_d) == 0, "Surface title must be D#");
    check(ds_world_parse_code(&w, w.loc_code, &parsed) &&
          parsed.site_id == minor_site && (parsed.flags & 0x02u) != 0u,
          "Surface minor site round-trip parse failed");

    /* Negative checks */
    char bad[64];
    snprintf(bad, sizeof(bad), "S%uP1Z1C1D1F1R1", (unsigned)w.system_id + 99u);
    check(!ds_world_parse_code(&w, bad, &parsed), "Accepted wrong system_id");
    snprintf(bad, sizeof(bad), "S%uP1Z999C1D1F1R1", (unsigned)w.system_id);
    check(!ds_world_parse_code(&w, bad, &parsed), "Accepted out-of-range zone");
    snprintf(bad, sizeof(bad), "S%uP1Z1C999D1F1R1", (unsigned)w.system_id);
    check(!ds_world_parse_code(&w, bad, &parsed), "Accepted out-of-range country");
    snprintf(bad, sizeof(bad), "S%uP1C1AD1D1F1R1", (unsigned)w.system_id);
    check(!ds_world_parse_code(&w, bad, &parsed), "Accepted obsolete AD token");
    snprintf(bad, sizeof(bad), "%sF1R1", w.loc_code);
    check(!ds_world_parse_code(&w, bad, &parsed), "Accepted floor/room on surface site");
    check(!ds_world_parse_code(&w, "S1P0D1", &parsed), "Accepted 0-based planet token");
    check(!ds_world_parse_code(&w, "garbage", &parsed), "Accepted garbage coordinate");

    /* Remote planet shorthand */
    snprintf(bad, sizeof(bad), "S%uP2", (unsigned)w.system_id);
    check(ds_world_parse_code(&w, bad, &parsed) && parsed.body_id == 1u &&
          parsed.site_id == w.sys.bodies[1].primary_hub_site,
          "Remote planet shorthand S#P2 failed");

    /* 5. Guided dispatch flow & persistent astrometric bearings */
    check(ds_world_enter(&w, 0u, hub_site, 0u, 0u), "Return to P1 hub failed");
    DsDispatch lead;
    check(ds_world_dispatch(&w, &lead), "Dispatch initialization failed");
    check(lead.situation[0] && lead.first_note[0] && lead.second_note[0] && lead.decision[0],
          "Dispatch fields must be non-empty");
    check(w.void_bearings == 0u, "Expected 0 initial void bearings");

    char msg[256];
    DsNextStep step;
    unsigned hops = 0u;
    while (hops++ < 32u) {
        check(ds_world_next_step(&w, &step), "ds_world_next_step returned false");
        check(step.label[0] && step.detail[0], "Next-step prompt must be non-empty");
        if (step.kind == DS_NEXT_EXIT) {
            check(ds_world_travel_exit(&w, step.param0, msg, sizeof(msg)), "Guided exit failed");
        } else if (step.kind == DS_NEXT_DISPATCH_ACT) {
            check(ds_world_dispatch_act(&w, (enum DsDispatchAction)step.param0, msg, sizeof(msg)),
                  "Guided dispatch action failed");
            if (step.param0 == (uint8_t)DS_DISPATCH_PUBLISH) break;
        } else {
            fail("Unexpected next step before dispatch completion");
        }
    }
    check(hops < 32u, "Guided dispatch did not complete within 32 steps");
    check(w.void_bearings == 1u, "Expected 1 bearing logged after dispatch settlement");

    ds_world_close(&w);
    check(ds_world_open_module(&w, mods[0].dir, mods[0].system_id, mods[0].name, &hero, &px, &py, &facing),
          "Re-open module failed");
    check(w.void_bearings == 1u, "Astrometric bearing did not persist across sessions");

    printf("[OK] S/P/Z/C/D/F/R codes, zero-copy mount, and dispatch routing verified (%s -> %s)\n",
           exp_top, exp_deep);
    ds_world_close(&w);
    return 0;
}

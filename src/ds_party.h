#ifndef DS_PARTY_H
#define DS_PARTY_H

#include "ds_world.h"

/* Only intentions and destinations cross the boundary from the HUD.
 * Previewing a decision never advances the simulation. */
enum DsGoal { DS_EXPLORE, DS_INVESTIGATE, DS_CHALLENGE, DS_RECOVER, DS_GOAL_COUNT };
enum DsJourney { DS_ROUTE, DS_TO_PORT, DS_REFUEL };
enum DsCombatPolicy { DS_COMBAT_ADAPTIVE, DS_COMBAT_ENGAGE, DS_COMBAT_WITHDRAW, DS_COMBAT_POLICY_COUNT };
enum DsCombatStatus { DS_COMBAT_NONE, DS_COMBAT_ACTIVE, DS_COMBAT_VICTORY, DS_COMBAT_RETREAT, DS_COMBAT_DEFEAT };
enum { DS_ENCOUNTER_ACTORS = DS_PARTY_SIZE + 2, DS_COMBAT_MAX_BEATS = DS_ENCOUNTER_ACTORS + 2 };

typedef struct {
    int16_t hp[DS_ENCOUNTER_ACTORS], focus[DS_ENCOUNTER_ACTORS];
    int16_t hp_max[DS_ENCOUNTER_ACTORS], focus_max[DS_ENCOUNTER_ACTORS];
    uint32_t xp[DS_PARTY_SIZE];
    uint8_t level[DS_PARTY_SIZE], strain[DS_PARTY_SIZE];
} DsCombatVitals;

typedef struct {
    char setup[136], result[136];
    DsCombatVitals after;
    uint8_t actor, target;
} DsCombatBeat;

typedef struct {
    DsCombatBeat beat[DS_COMBAT_MAX_BEATS];
    unsigned count, xp, leveled;
    uint32_t xp_award[DS_PARTY_SIZE];
} DsCombatTrace;

const char *ds_party_preview(const DsWorld *w, unsigned goal, char *note, size_t cap);
bool ds_party_act(DsWorld *w, unsigned goal, char *report, size_t cap);
bool ds_party_journey(DsWorld *w, enum DsJourney journey, unsigned exit_id, char *report, size_t cap);
bool ds_party_dispatch(DsWorld *w, enum DsDispatchAction action, char *report, size_t cap);
bool ds_party_threat(const DsWorld *w);
enum DsCombatStatus ds_party_combat_step(DsWorld *w, enum DsCombatPolicy policy, char *report, size_t cap);
enum DsCombatStatus ds_party_combat_trace(DsWorld *w, enum DsCombatPolicy policy, DsCombatTrace *trace,
                                          char *report, size_t cap);
DsCombatVitals ds_party_combat_vitals(const DsWorld *w);
unsigned ds_encounter_chance(const DsWorld *w, unsigned exit_id);

#endif

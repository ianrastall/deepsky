#ifndef DS_PARTY_H
#define DS_PARTY_H

#include "ds_world.h"

/* Only intentions and destinations cross the boundary from the HUD.
 * Previewing a decision never advances the simulation. */
enum DsGoal { DS_EXPLORE, DS_INVESTIGATE, DS_CHALLENGE, DS_RECOVER, DS_GOAL_COUNT };
enum DsJourney { DS_ROUTE, DS_TO_PORT, DS_REFUEL };

const char *ds_party_preview(const DsWorld *w, unsigned goal, char *note, size_t cap);
bool ds_party_act(DsWorld *w, unsigned goal, char *report, size_t cap);
bool ds_party_journey(DsWorld *w, enum DsJourney journey, unsigned exit_id, char *report, size_t cap);
bool ds_party_threat(const DsWorld *w);
unsigned ds_encounter_chance(const DsWorld *w, unsigned exit_id);

#endif

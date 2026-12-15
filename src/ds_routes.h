#ifndef DS_ROUTES_H
#define DS_ROUTES_H

#include "ds_bin.h"
#include "ds_vm.h"

typedef struct {
    /* Explicit rooms use their SPCE index. A minor site uses space_count + site_id. */
    uint32_t *ticks;
    uint32_t locations, reachable, hubs;
    bool launch;
} DsPortRoutes;

/* Shared grid geometry for the passage generator and survey diagram. */
unsigned ds_floor_plan(const DsLevelRec *level, uint8_t cells[64]);
DsLinkRec *ds_floor_links(const DsBinFile *bin, uint32_t *count);

/* Callers own out->ticks. UINT32_MAX denotes a disconnected location. */
bool ds_home_routes(const DsBinFile *bin, const DsBodyManifest *bodies, uint32_t body_count,
                    const DsOrbitalEdge *orbits, uint32_t orbit_count, const DsLinkStateEntry *changes,
                    uint32_t change_count, DsPortRoutes *out);

const DsOrbitalEdge *ds_orbit_between(const DsOrbitalEdge *edges, uint32_t count, uint16_t from, uint16_t to);

#endif

#ifndef DS_ROUTES_H
#define DS_ROUTES_H

#include "ds_bin.h"
#include "ds_vm.h"

typedef struct {
    /* Explicit rooms use their SPCE index. A minor site uses space_count + site_id. */
    const uint32_t *ticks;
    uint32_t       *owned_ticks; /* Non-NULL when heap-allocated; free via ds_port_routes_free(). */
    uint32_t        locations, reachable, hubs;
    bool            launch;
} DsPortRoutes;

void ds_port_routes_free(DsPortRoutes *r);

/* Shared grid geometry for the passage generator and survey diagram. */
unsigned ds_floor_plan(const DsLevelRec *level, uint8_t cells[64]);
DsLinkRec *ds_expand_floor_links(const DsSiteRec *sites, uint32_t ns,
                                 const DsLevelRec *levels, uint32_t nl,
                                 const DsLinkRec *raw, uint32_t ne, uint32_t *count);
DsLinkRec *ds_floor_links(const DsBinFile *bin, uint32_t *count);

/* Build per-site range index (SIDX + SREF) shared by forge and runtime fallback. */
bool ds_build_site_index(uint32_t site_count,
                         const DsLinkRec *links, uint32_t link_count,
                         const DsMechanismRec *mechs, uint32_t mech_count,
                         const DsLockQueryRec *locks, uint32_t lock_count,
                         DsSiteIndex **out_index, uint32_t **out_refs, uint32_t *out_ref_count);

/* Compute port-route distances on raw tables (already expanded links). */
bool ds_compute_port_routes(const DsSiteRec *sites, uint32_t site_count,
                            const DsLevelRec *levels, uint32_t level_count,
                            const DsSpaceRec *rooms, uint32_t space_count,
                            const DsLinkRec *links, uint32_t link_count,
                            const DsBodyManifest *bodies, uint32_t body_count,
                            const DsOrbitalEdge *orbits, uint32_t orbit_count,
                            const DsLinkStateEntry *changes, uint32_t change_count,
                            DsPortRoutes *out);

/* Callers free out via ds_port_routes_free(). UINT32_MAX denotes a disconnected location. */
bool ds_home_routes(const DsBinFile *bin, const DsBodyManifest *bodies, uint32_t body_count,
                    const DsOrbitalEdge *orbits, uint32_t orbit_count, const DsLinkStateEntry *changes,
                    uint32_t change_count, DsPortRoutes *out);

const DsOrbitalEdge *ds_orbit_between(const DsOrbitalEdge *edges, uint32_t count, uint16_t from, uint16_t to);

#endif

/* Shared by offline forge, verify-system and live P1 port travel. */
#include "ds_routes.h"
#include <stdlib.h>
#include <string.h>

void ds_port_routes_free(DsPortRoutes *r) {
    if (!r) return;
    free(r->owned_ticks);
    r->ticks = NULL;
    r->owned_ticks = NULL;
}

/* Each number is the cell of a room, in reading order across three rows.
 * The first cell is a central hub with all four neighbors. Consecutive
 * rooms share a wall, preserving the packed passages in both directions. */
unsigned ds_floor_plan(const DsLevelRec *level, uint8_t cells[64]) {
    static const uint8_t plans[][4][16] = {{{5, 6, 7, 3, 2, 1, 0, 4, 8, 9},
                                            {5, 6, 10, 9, 8, 4, 0, 1, 2, 3},
                                            {6, 7, 11, 10, 9, 8, 4, 5, 1, 2},
                                            {6, 7, 11, 10, 9, 5, 4, 0, 1, 2}},
                                           {{7, 8, 9, 4, 3, 2, 1, 0, 5, 6, 11, 12, 13},
                                            {7, 8, 9, 4, 3, 2, 1, 6, 5, 10, 11, 12, 13},
                                            {7, 8, 13, 12, 11, 10, 5, 6, 1, 2, 3, 4, 9},
                                            {7, 8, 13, 12, 11, 6, 5, 0, 1, 2, 3, 4, 9}},
                                           {{8, 9, 10, 4, 5, 11, 17, 16, 15, 14, 13, 12, 6, 7, 1, 2},
                                            {8, 9, 10, 16, 17, 11, 5, 4, 3, 2, 1, 7, 6, 12, 13, 14},
                                            {8, 9, 15, 14, 13, 7, 6, 0, 1, 2, 3, 4, 5, 11, 17, 16},
                                            {8, 9, 15, 16, 17, 11, 5, 4, 3, 2, 1, 0, 6, 7, 13, 14}}};
    unsigned n = level->space_count, cols = (n + 2) / 3;
    if (n != 10 && n != 13 && n != 16) return 0;
    const uint8_t *pattern = plans[cols - 4][level->seed & 3];
    for (unsigned i = 0; i < n; ++i) {
        unsigned cell = pattern[i];
        if (level->seed & 4) cell = (2 - cell / cols) * cols + cell % cols;
        cells[i] = (uint8_t)cell;
    }
    return cols;
}

static unsigned bearing(unsigned a, unsigned b, unsigned cols) {
    if (a + cols == b) return 2;
    if (b + cols == a) return 0;
    if (a / cols == b / cols && a + 1 == b) return 1;
    if (a / cols == b / cols && b + 1 == a) return 3;
    return 4;
}

DsLinkRec *ds_expand_floor_links(const DsSiteRec *sites, uint32_t ns,
                                 const DsLevelRec *levels, uint32_t nl,
                                 const DsLinkRec *raw, uint32_t ne, uint32_t *count) {
    if (!sites || !levels || !raw || !ne || !nl) return NULL;
    uint32_t *first = calloc(nl, sizeof(*first));
    if (!first) return NULL;
    for (uint32_t i = 0; i < ne; ++i) {
        const DsLinkRec *e = raw + i;
        if (e->to_body_id != DS_NONE_U16 || e->from_site != e->to_site || e->from_level != e->to_level) continue;
        if (e->from_site >= ns) continue;
        const DsSiteRec *site = &sites[e->from_site];
        if (e->from_level >= site->level_count || site->first_level >= nl ||
            e->from_level >= nl - site->first_level)
            continue;
        uint32_t id = site->first_level + e->from_level;
        if (first[id] == UINT32_MAX) continue;
        if (!first[id]) first[id] = i + 1;
        if (e->from_space != i + 1 - first[id] || e->to_space != e->from_space + 1 ||
            e->to_space >= levels[id].space_count || e->way != e->to_space % 4 ||
            e->back_way != (e->way + 2u) % 4 || e->link_kind || e->gate_id || e->init_state)
            first[id] = UINT32_MAX;
    }
    uint64_t capacity = ne;
    for (uint32_t i = 0; i < nl; ++i) capacity += levels[i].space_count;
    DsLinkRec *links = capacity <= UINT32_MAX / 2 ? malloc((size_t)capacity * sizeof(*links)) : NULL;
    if (!links) {
        free(first);
        return NULL;
    }
    memcpy(links, raw, (size_t)ne * sizeof(*links));
    uint32_t used = ne;
    for (uint32_t i = 0; i < nl; ++i) {
        const DsLevelRec *l = &levels[i];
        uint8_t cells[64];
        unsigned n = l->space_count, cols = ds_floor_plan(l, cells);
        if (!first[i] || first[i] > ne || !cols || n - 2 > ne - first[i]) continue;
        DsLinkRec *path = links + first[i] - 1;
        if (path[n - 2].from_site != l->site_id || path[n - 2].from_level != l->level_id ||
            path[n - 2].to_space != n - 1 || path[n - 2].to_body_id != DS_NONE_U16)
            continue;
        for (unsigned j = 1; j < n; ++j) {
            DsLinkRec *e = &path[j - 1];
            e->way = (uint8_t)bearing(cells[j - 1], cells[j], cols);
            e->back_way = (e->way + 2u) % 4;
        }
        /* Connect every hub neighbor. Collect other shared walls first so
         * the one-way passage can never replace a two-way hub door. */
        uint8_t from[16], to[16];
        unsigned extra = 0;
        for (unsigned a = 0; a < n; ++a) {
            for (unsigned b = a + 2; b < n; ++b) {
                if (bearing(cells[a], cells[b], cols) == 4) continue;
                from[extra] = (uint8_t)a;
                to[extra++] = (uint8_t)b;
            }
        }
        unsigned chute = extra > 3 ? 3 + (unsigned)((l->seed >> 4) % (extra - 3)) : extra;
        for (unsigned j = 0; j < extra; ++j) {
            unsigned a = from[j], b = to[j];
            unsigned bits = (unsigned)(l->seed >> ((8 + 4 * j) % 56));
            if (a && j != chute && (a == 1 || (bits & 3) == 0)) continue;
            if (j == chute && (bits & 8)) {
                a = to[j];
                b = from[j];
            }
            DsLinkRec e = {0};
            e.link_id = used;
            e.from_site = e.to_site = l->site_id;
            e.from_level = e.to_level = l->level_id;
            e.from_space = (uint16_t)a;
            e.to_space = (uint16_t)b;
            e.to_body_id = DS_NONE_U16;
            e.way = (uint8_t)bearing(cells[a], cells[b], cols);
            e.back_way = j == chute ? 0xff : (e.way + 2u) % 4;
            e.squares = (uint8_t)(1 + (bits >> 4) % 3);
            links[used++] = e;
        }
    }
    free(first);
    *count = used;
    return links;
}

DsLinkRec *ds_floor_links(const DsBinFile *bin, uint32_t *count) {
    uint32_t ns, nl, ne;
    const DsSiteRec *sites = ds_bin_section(bin, DS_TAG_SITE, sizeof(DsSiteRec), &ns);
    const DsLevelRec *levels = ds_bin_section(bin, DS_TAG_LEVL, sizeof(DsLevelRec), &nl);
    const DsLinkRec *raw = ds_bin_section(bin, DS_TAG_LINK, sizeof(DsLinkRec), &ne);
    if (!sites || !levels || !raw || !ne || !nl) return NULL;
    if (bin->header && (bin->header->header_flags & DS_HDR_EXPANDED_LINKS)) {
        DsLinkRec *copy = malloc((size_t)ne * sizeof(*copy));
        if (!copy) return NULL;
        memcpy(copy, raw, (size_t)ne * sizeof(*copy));
        *count = ne;
        return copy;
    }
    return ds_expand_floor_links(sites, ns, levels, nl, raw, ne, count);
}

static bool index_reverse_link(const DsLinkRec *link) {
    return link->to_body_id == DS_NONE_U16 && link->back_way != 0xFFu &&
           link->to_site != link->from_site;
}

bool ds_build_site_index(uint32_t site_count,
                         const DsLinkRec *links, uint32_t link_count,
                         const DsMechanismRec *mechs, uint32_t mech_count,
                         const DsLockQueryRec *locks, uint32_t lock_count,
                         DsSiteIndex **out_index, uint32_t **out_refs, uint32_t *out_ref_count) {
    *out_index = NULL;
    *out_refs = NULL;
    if (out_ref_count) *out_ref_count = 0u;
    if (!site_count) return false;

    uint64_t total = (uint64_t)link_count + mech_count + lock_count;
    DsSiteIndex *idx = calloc((size_t)site_count + 1u, sizeof(*idx));
    if (!idx) return false;

    for (uint32_t i = 0u; i < link_count; ++i) {
        const DsLinkRec *lk = &links[i];
        if (lk->from_site >= site_count ||
            (lk->to_body_id == DS_NONE_U16 && lk->to_site >= site_count)) {
            free(idx);
            return false;
        }
        idx[lk->from_site].links++;
        if (index_reverse_link(lk)) {
            idx[lk->to_site].links++;
            ++total;
        }
    }
    for (uint32_t i = 0u; i < mech_count; ++i) {
        if (mechs[i].site_id >= site_count) { free(idx); return false; }
        idx[mechs[i].site_id].mechs++;
    }
    for (uint32_t i = 0u; i < lock_count; ++i) {
        if (locks[i].site_id >= site_count) { free(idx); return false; }
        idx[locks[i].site_id].locks++;
    }
    if (total > UINT32_MAX) { free(idx); return false; }

    uint32_t *refs = total ? malloc((size_t)total * sizeof(*refs)) : NULL;
    if (total && !refs) { free(idx); return false; }

    uint32_t cursor = 0u;
    for (uint32_t i = 0u; i < site_count; ++i) {
        cursor = (idx[i].links += cursor);
        cursor = (idx[i].mechs += cursor);
        cursor = (idx[i].locks += cursor);
    }
    idx[site_count].links = cursor;

    for (uint32_t i = link_count; i-- > 0u;) {
        const DsLinkRec *lk = &links[i];
        refs[--idx[lk->from_site].links] = i;
        if (index_reverse_link(lk)) refs[--idx[lk->to_site].links] = i;
    }
    for (uint32_t i = mech_count; i-- > 0u;)
        refs[--idx[mechs[i].site_id].mechs] = i;
    for (uint32_t i = lock_count; i-- > 0u;)
        refs[--idx[locks[i].site_id].locks] = i;

    *out_index = idx;
    *out_refs = refs;
    if (out_ref_count) *out_ref_count = (uint32_t)total;
    return true;
}

const DsOrbitalEdge *ds_orbit_between(const DsOrbitalEdge *edges, uint32_t count, uint16_t from, uint16_t to) {
    for (uint32_t i = 0; i < count; ++i) {
        const DsOrbitalEdge *e = &edges[i];
        if ((e->from_body == from && e->to_body == to) ||
            (!(e->flags & 1u) && e->to_body == from && e->from_body == to))
            return e;
    }
    return NULL;
}

typedef struct {
    const DsSiteRec *sites;
    const DsLevelRec *levels;
    uint32_t site_count, space_count;
} Layout;

static uint32_t node(const Layout *p, uint32_t site, uint16_t level, uint16_t space) {
    if (site >= p->site_count) return UINT32_MAX;
    const DsSiteRec *s = &p->sites[site];
    if (!s->level_count) return level || space ? UINT32_MAX : p->space_count + site;
    if (level >= s->level_count) return UINT32_MAX;
    const DsLevelRec *l = &p->levels[s->first_level + level];
    return space < l->space_count ? l->first_space + space : UINT32_MAX;
}

typedef struct {
    uint32_t source, next;
    uint8_t cost;
} Incoming;

bool ds_compute_port_routes(const DsSiteRec *sites, uint32_t site_count,
                            const DsLevelRec *levels, uint32_t level_count,
                            const DsSpaceRec *rooms, uint32_t space_count,
                            const DsLinkRec *links, uint32_t link_count,
                            const DsBodyManifest *bodies, uint32_t body_count,
                            const DsOrbitalEdge *orbits, uint32_t orbit_count,
                            const DsLinkStateEntry *changes, uint32_t change_count,
                            DsPortRoutes *out) {
    *out = (DsPortRoutes){0};
    if (!sites || !levels || !rooms || !links || !body_count ||
        site_count > UINT32_MAX - space_count)
        return false;

    Layout p = {sites, levels, site_count, space_count};
    uint32_t locations = p.space_count;
    for (uint32_t i = 0; i < p.site_count; ++i) {
        const DsSiteRec *s = &p.sites[i];
        if (s->site_id != i || s->first_level > level_count || s->level_count > level_count - s->first_level) return false;
        if (!s->level_count)
            ++locations;
        for (uint32_t j = 0; j < s->level_count; ++j) {
            const DsLevelRec *l = &p.levels[s->first_level + j];
            if (l->site_id != i || l->level_id != j || !l->space_count || l->first_space > p.space_count ||
                l->space_count > p.space_count - l->first_space)
                return false;
            for (uint32_t k = 0; k < l->space_count; ++k) {
                const DsSpaceRec *sp = &rooms[l->first_space + k];
                if (sp->site_id != i || sp->level_id != j || sp->space_id != k ||
                    (!k && sp->space_kind != DS_SPACE_HUB))
                    return false;
                out->hubs += sp->space_kind == DS_SPACE_HUB;
            }
        }
    }
    uint32_t port = node(&p, bodies[0].primary_hub_site, 0, 0);
    if (port >= p.space_count) return false;

    uint32_t n = p.space_count + p.site_count;
    uint32_t *head = malloc((size_t)n * sizeof(*head)), *queue = malloc((size_t)n * sizeof(*queue));
    uint32_t *ticks = malloc((size_t)n * sizeof(*ticks));
    Incoming *arcs = malloc(2ull * link_count * sizeof(*arcs));
    uint8_t *state = malloc(link_count), *degree = calloc(n, 1);
    bool ok = false;
    if (!head || !queue || !ticks || !arcs || !state || !degree) goto done;
    memset(head, 0xff, (size_t)n * sizeof(*head));
    memset(ticks, 0xff, (size_t)n * sizeof(*ticks));
    for (uint32_t i = 0; i < link_count; ++i) state[i] = links[i].init_state;
    for (uint32_t i = change_count; i-- > 0;) {
        const DsLinkStateEntry *m = &changes[i];
        if (m->body_id == 0 && m->link_id < link_count) state[m->link_id] = m->state;
    }

    uint32_t used = 0;
    for (uint32_t i = 0; i < link_count; ++i) {
        const DsLinkRec *e = &links[i];
        uint32_t a = node(&p, e->from_site, e->from_level, e->from_space);
        if (e->link_id != i || a == UINT32_MAX || ++degree[a] > DS_WORLD_MAX_EXITS) goto done;
        bool open = state[i] != 1 && state[i] != 2;
        if (e->to_body_id != DS_NONE_U16) {
            if (e->to_body_id >= body_count || !e->to_body_id) goto done;
            const DsOrbitalEdge *edge = ds_orbit_between(orbits, orbit_count, 0, e->to_body_id);
            if (a == port && open && edge && edge->fuel_cost <= DS_START_FUEL &&
                e->to_site == bodies[e->to_body_id].primary_hub_site && !e->to_level && !e->to_space)
                out->launch = true;
            continue;
        }
        uint32_t b = node(&p, e->to_site, e->to_level, e->to_space);
        bool reverse = e->back_way != 0xff;
        if (b == UINT32_MAX || (reverse && ++degree[b] > DS_WORLD_MAX_EXITS)) goto done;
        if (!open) continue;
        uint8_t cost = e->squares ? e->squares : 1;
        arcs[used] = (Incoming){a, head[b], cost};
        head[b] = used++;
        if (reverse) {
            arcs[used] = (Incoming){b, head[a], cost};
            head[a] = used++;
        }
    }

    uint32_t tail = 1;
    queue[0] = port;
    ticks[port] = 0;
    for (uint32_t i = 0; i < tail; ++i) {
        uint32_t v = queue[i];
        for (uint32_t k = head[v]; k != UINT32_MAX; k = arcs[k].next) {
            uint32_t u = arcs[k].source;
            if (ticks[u] != UINT32_MAX) continue;
            if (ticks[v] >= UINT32_MAX - arcs[k].cost) goto done;
            ticks[u] = ticks[v] + arcs[k].cost;
            queue[tail++] = u;
        }
    }
    out->owned_ticks = ticks;
    out->ticks = ticks;
    out->locations = locations;
    out->reachable = tail;
    ok = true;
done:
    free(head);
    free(arcs);
    free(queue);
    free(state);
    free(degree);
    if (!ok) free(ticks);
    return ok;
}

bool ds_home_routes(const DsBinFile *bin, const DsBodyManifest *bodies, uint32_t body_count,
                    const DsOrbitalEdge *orbits, uint32_t orbit_count, const DsLinkStateEntry *changes,
                    uint32_t change_count, DsPortRoutes *out) {
    *out = (DsPortRoutes){0};
    uint32_t ns, nl, np, ne;
    const DsSiteRec *sites = ds_bin_section(bin, DS_TAG_SITE, sizeof(DsSiteRec), &ns);
    const DsLevelRec *levels = ds_bin_section(bin, DS_TAG_LEVL, sizeof(DsLevelRec), &nl);
    const DsSpaceRec *rooms = ds_bin_section(bin, DS_TAG_SPCE, sizeof(DsSpaceRec), &np);
    if (!sites || !levels || !rooms) return false;

    DsLinkRec *expanded = NULL;
    const DsLinkRec *links = NULL;
    if (bin->header && (bin->header->header_flags & DS_HDR_EXPANDED_LINKS)) {
        links = ds_bin_section(bin, DS_TAG_LINK, sizeof(DsLinkRec), &ne);
    } else {
        expanded = ds_floor_links(bin, &ne);
        links = expanded;
    }
    if (!links) return false;
    bool ok = ds_compute_port_routes(sites, ns, levels, nl, rooms, np, links, ne,
                                     bodies, body_count, orbits, orbit_count, changes, change_count, out);
    free(expanded);
    return ok;
}

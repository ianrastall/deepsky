/* Shared by verify-system and live Homeworld travel. */
#include "ds_routes.h"
#include <stdlib.h>
#include <string.h>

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

/* Walk incoming edges from the actual launch port. Reaching a room in this
 * traversal proves that the player can get OUT of it, including one-way links. */
bool ds_home_routes(const DsBinFile *bin, const DsBodyManifest *bodies, uint32_t body_count,
                    const DsOrbitalEdge *orbits, uint32_t orbit_count, const DsLinkStateEntry *changes,
                    uint32_t change_count, DsPortRoutes *out) {
    *out = (DsPortRoutes){0};
    Layout p;
    uint32_t nl, ne;
    p.sites = ds_bin_section(bin, DS_TAG_SITE, sizeof(DsSiteRec), &p.site_count);
    p.levels = ds_bin_section(bin, DS_TAG_LEVL, sizeof(DsLevelRec), &nl);
    const DsSpaceRec *rooms = ds_bin_section(bin, DS_TAG_SPCE, sizeof(DsSpaceRec), &p.space_count);
    const DsLinkRec *links = ds_bin_section(bin, DS_TAG_LINK, sizeof(DsLinkRec), &ne);
    if (!p.sites || !p.levels || !rooms || !links || !body_count || !ne || ne > UINT32_MAX / 2 ||
        p.site_count > UINT32_MAX - p.space_count)
        return false;

    uint32_t locations = p.space_count;
    for (uint32_t i = 0; i < p.site_count; ++i) {
        const DsSiteRec *s = &p.sites[i];
        if (s->site_id != i || s->first_level > nl || s->level_count > nl - s->first_level) return false;
        if (!s->level_count)
            ++locations;
        else
            ++out->hubs;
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
            }
        }
    }
    uint32_t port = node(&p, bodies[0].primary_hub_site, 0, 0);
    if (port >= p.space_count) return false;

    uint32_t n = p.space_count + p.site_count;
    uint32_t *head = malloc((size_t)n * sizeof(*head)), *queue = malloc((size_t)n * sizeof(*queue));
    uint32_t *ticks = malloc((size_t)n * sizeof(*ticks));
    Incoming *arcs = malloc(2ull * ne * sizeof(*arcs));
    uint8_t *state = malloc(ne), *degree = calloc(n, 1);
    bool ok = false;
    if (!head || !queue || !ticks || !arcs || !state || !degree) goto done;
    memset(head, 0xff, (size_t)n * sizeof(*head));
    memset(ticks, 0xff, (size_t)n * sizeof(*ticks));
    for (uint32_t i = 0; i < ne; ++i) state[i] = links[i].init_state;
    for (uint32_t i = change_count; i-- > 0;) {
        const DsLinkStateEntry *m = &changes[i];
        if (m->body_id == 0 && m->link_id < ne) state[m->link_id] = m->state;
    }

    uint32_t used = 0;
    for (uint32_t i = 0; i < ne; ++i) {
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

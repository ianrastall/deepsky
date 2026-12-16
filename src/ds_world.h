/* ds_world.h — DeepSky v3 Live World Session, Planet Swapper & journey.delta (C17, Win11 x64) */
#ifndef DS_WORLD_H
#define DS_WORLD_H

#include "deepsky_v3.h"
#include "ds_bin.h"
#include "ds_vm.h"
#include "ds_datalog.h"
#include "ds_routes.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DS_WORLD_MAX_DSPACES  256u
#define DS_WORLD_MAX_DTERMS   512u
#define DS_WORLD_MAX_CANDS     32u

/* Additional delta section tags for journey.delta */
#define DS_TAG_META DS_FOURCC('M','E','T','A')
#define DS_TAG_DVAR DS_FOURCC('D','V','A','R')
#define DS_TAG_DMCH DS_FOURCC('D','M','C','H')
#define DS_TAG_DLNK DS_FOURCC('D','L','N','K')
#define DS_TAG_DRNG DS_FOURCC('D','R','N','G')
#define DS_TAG_DSYS DS_FOURCC('D','S','Y','S')
#define DS_TAG_DMAP DS_FOURCC('D','M','A','P')
#define DS_TAG_DFOE DS_FOURCC('D','F','O','E')
#define DS_TAG_DCX DS_FOURCC('D','C','X','P')
#define DS_TAG_DDSP DS_FOURCC('D','D','S','P')

/* The forge currently generates 10 to 16 rooms per level. */
typedef struct {
    uint32_t site;
    uint16_t body, level;
    uint64_t rooms;
} DsSurvey;
_Static_assert(sizeof(DsSurvey) == 16, "Survey format changed");

enum DsDispatchState { DS_DISPATCH_OPEN, DS_DISPATCH_FOUND, DS_DISPATCH_PUBLISHED, DS_DISPATCH_SOLD };
enum DsDispatchAction { DS_DISPATCH_SEARCH, DS_DISPATCH_PUBLISH, DS_DISPATCH_SELL };

typedef struct {
    uint32_t site;
    uint16_t body, level;
    uint8_t state, reserved[7];
} DsDispatchRecord;
_Static_assert(sizeof(DsDispatchRecord) == 16, "Dispatch save format changed");

typedef struct {
    const char *title, *request, *seal_source, *thread_source, *published, *sold;
    const char *contact, *testimony; /* The enclosed note becomes readable when the original is recovered. */
    uint16_t rooms[4];
    uint8_t label[4], seal_room, thread_room, target;
    bool seal_read, thread_read;
    enum DsDispatchState state;
    unsigned bounty, sale;
} DsDispatch;

/* 72-byte aligned save metadata header inside journey.delta (META section) */
typedef struct {
    DsWorldCoord party_coord;
    uint64_t     world_ticks;
    int32_t      currency[DS_VM_MAX_CURRENCIES];
    int16_t      vessel_hull;
    int16_t      vessel_fuel;
    int16_t      vessel_supply;
    uint8_t      focused_hero; /* Saved character sheet selection only. */
    int8_t       pos_x;
    int8_t       pos_y;
    uint8_t      facing;
    uint8_t      reserved[6];
} DsSaveMeta;
_Static_assert(sizeof(DsSaveMeta) == 72, "DsSaveMeta must be 72 bytes");

/* Mounted core.bin views */
typedef struct {
    DsBinFile              bin;
    const DsAttrDef       *attrs;      uint32_t attr_count;
    const DsSkillDef      *skills;     uint32_t skill_count;
    const DsDisciplineDef *discs;      uint32_t disc_count;
    const DsTechniqueDef  *techs;      uint32_t tech_count;
    const DsEffectOp      *ops;        uint32_t op_count;
    const DsItemDef       *items;      uint32_t item_count;
    const DsOriginDef     *origins;    uint32_t origin_count;
    const DsCallingDef    *callings;   uint32_t calling_count;
} DsCoreView;

/* Mounted system-<id>.bin views */
typedef struct {
    DsBinFile             bin;
    const DsBodyManifest *bodies;      uint32_t body_count;
    const DsOrbitalEdge  *orbits;      uint32_t orbit_count;
} DsSystemView;

/* Three contiguous ranges in refs per site. The following site's links offset
 * marks the end of this site's locks. Offsets never enter a world file. */
typedef struct {
    uint32_t links, mechs, locks;
} DsSiteIndex;

/* Mounted planet-<id>.bin views */
typedef struct {
    DsBinFile               bin;
    DsSiteIndex            *index;
    uint32_t               *refs;
    DsPortRoutes            routes;
    uint32_t                route_revision;
    bool                    loaded;
    uint16_t                body_id;
    char                    filename[128];
    const DsDomainRec      *domains;   uint32_t domain_count;
    const DsZoneRec        *zones;     uint32_t zone_count;
    const DsRegionRec      *regions;   uint32_t region_count;
    const DsSiteRec        *sites;     uint32_t site_count;
    const DsLevelRec       *levels;    uint32_t level_count;
    const DsSpaceRec       *spaces;    uint32_t space_count;
    DsLinkRec              *links;     uint32_t link_count;
    const DsSocietyRec     *societies; uint32_t society_count;
    const DsFactionRec     *factions;  uint32_t faction_count;
    const DsMechanismRec   *mechs;     uint32_t mech_count;
    const DsConduitEdgeRec *conduits;  uint32_t conduit_count;
    const DsTermRec        *terms;     uint32_t term_count;
    const DsLawRec         *laws;      uint32_t law_count;
    const DsAtomRec        *atoms;     uint32_t atom_count;
    const DsRuleRec        *rules;     uint32_t rule_count;
    const DsLockQueryRec   *locks;     uint32_t lock_count;
} DsPlanetView;

/* Resolved outbound exit from the party's current space */
typedef struct {
    uint32_t link_id;
    uint16_t to_body_id;   /* DS_NONE_U16 = same planet */
    uint32_t to_site;
    uint16_t to_level;
    uint16_t to_space;
    uint8_t  way;
    uint8_t  link_kind;
    uint8_t  squares;
    bool     one_way;
    uint16_t fuel_cost;
    uint16_t travel_ticks;
    uint8_t  state;        /* 0=Open, 1=Locked, 2=Sealed, 3=Hidden */
    char     dest_label[64];
    char     coord_label[64];
} DsExitView;

/* Complete live campaign session */
typedef struct {
    char          sys_dir[260];
    char          save_path[1024];
    bool          embedded;
    uint16_t      system_id;
    uint16_t      embedded_body_resource;
    bool          has_delta_file;
    uint64_t      last_save_hash;
    char          last_err[640];

    DsCoreView    core;
    DsSystemView  sys;
    DsPlanetView  planet;
    DsDatalog     datalog;
    DsVmState     vm;
    DsSurvey     *surveys;
    uint32_t      survey_count, survey_capacity;
    DsDispatchRecord *dispatches;
    uint32_t      dispatch_count, dispatch_capacity;
    uint32_t      combat_work[DS_PARTY_SIZE];

    /* Active resolved hierarchy pointers (rebuilt on every move) */
    const DsDomainRec    *cur_domain;
    const DsZoneRec      *cur_zone;
    const DsRegionRec    *cur_region;
    const DsSiteRec      *cur_site;
    const DsLevelRec     *cur_level;   /* NULL for seed-expanded minor sites */
    const DsSpaceRec     *cur_space;
    const DsSocietyRec   *cur_society;
    const DsFactionRec   *cur_faction;
    const DsMechanismRec *cur_mech;    /* First mechanism in current space, or NULL */
    const DsLockQueryRec *cur_lock;    /* Site's lock query if HasMystery, or NULL */
    DsSpaceRec            synth_space; /* Backing storage when site->level_count == 0 */

    /* Cached display strings for active 9-tier lexical coordinate */
    char          lex_seg[7][48];      /* System, Body, Domain, Zone, Region, Site, Level */
    char          space_name[64];
    char          full_coord[448];
    char          clue_prose[256];

    /* Cached outbound exits from current space */
    DsExitView    exits[DS_WORLD_MAX_EXITS];
    uint32_t      exit_count;

    /* Extended sparse deltas persisted into journey.delta */
    DsDeltaSpace  dspaces[DS_WORLD_MAX_DSPACES];
    uint32_t      dspace_count;
    DsDeltaTerm   dterms[DS_WORLD_MAX_DTERMS];
    uint32_t      dterm_count;
} DsWorld;

/* NULL sys_dir selects the EXE resources and the user's local save folder. */
const uint16_t *ds_world_catalog(unsigned *count);
bool ds_world_open(DsWorld *w, const char *sys_dir, uint16_t system_id,
                   uint8_t *out_focused_hero, int8_t *out_pos_x, int8_t *out_pos_y, uint8_t *out_facing);
/* Resume the latest matching save or start in any embedded system. */
bool ds_world_open_default(DsWorld *w, uint8_t *out_focused_hero, int8_t *out_pos_x, int8_t *out_pos_y,
                           uint8_t *out_facing);
void ds_world_close(DsWorld *w);
int  ds_world_save_delta(DsWorld *w, uint8_t focused_hero, int8_t pos_x, int8_t pos_y, uint8_t facing);

/* Navigation & Live Actions */
uint64_t ds_world_visited(const DsWorld *w, uint16_t level);
uint64_t ds_world_visited_at(const DsWorld *w, uint16_t body, uint32_t site, uint16_t level);
bool ds_world_dispatch(const DsWorld *w, DsDispatch *lead);
const char *ds_dispatch_seal(unsigned label);
const char *ds_dispatch_thread(unsigned label);
bool ds_world_dispatch_act(DsWorld *w, enum DsDispatchAction action, char *report, size_t cap);
bool ds_world_dispatch_published(const DsWorld *w, uint32_t site, uint16_t level);
bool ds_world_enter(DsWorld *w, uint16_t body_id, uint32_t site_id, uint16_t level_id, uint16_t space_id);
bool ds_world_travel_exit(DsWorld *w, uint32_t exit_idx, char *out_msg, size_t msg_cap);
bool ds_world_at_port(const DsWorld *w);
uint32_t ds_world_port_ticks(DsWorld *w);
bool ds_world_travel_to_port(DsWorld *w, char *out_msg, size_t msg_cap);
bool ds_world_refuel(DsWorld *w, char *out_msg, size_t msg_cap);
bool ds_world_random_drop(DsWorld *w, char *out_msg, size_t msg_cap);

bool ds_world_operate_mech(DsWorld *w, uint8_t hero_idx, char *out_msg, size_t msg_cap);
bool ds_world_inspect_space(DsWorld *w, uint8_t hero_idx, char *out_msg, size_t msg_cap);

/* Live Lock & Ledger Queries */
unsigned ds_world_evidence(const DsWorld *w);
bool ds_world_deduce(DsWorld *w, char *out_msg, size_t msg_cap);
bool     ds_world_lock_is_solved(const DsWorld *w, uint32_t lock_id);
uint32_t ds_world_lock_attempts(const DsWorld *w, uint32_t lock_id);
bool     ds_world_submit_lock(DsWorld *w, const int32_t *vals, uint8_t val_count,
                              char *out_msg, size_t msg_cap);
uint32_t ds_world_collect_candidates(const DsWorld *w, uint8_t term_kind, bool all_ledger,
                                     uint32_t *out_term_ids, uint32_t max_out);

/* Naming & Delta Lookup Helpers */
const char *ds_world_term_name(const DsWorld *w, uint32_t term_id);
void        ds_world_site_label(const DsWorld *w, uint32_t site_id, char *buf, size_t cap);
void        ds_world_space_label(const DsWorld *w, const DsSpaceRec *sp, char *buf, size_t cap);
uint8_t     ds_world_link_state(const DsWorld *w, const DsLinkRec *lk);

#ifdef __cplusplus
}
#endif
#endif /* DS_WORLD_H */

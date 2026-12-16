/* ds_vm.h — Coursetome 32-Opcode VM (C17, Win11 x64) */
#ifndef DS_VM_H
#define DS_VM_H

#include "deepsky_v3.h"
#include "ds_datalog.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DS_VM_MAX_ACTORS     16u   /* 0..4 = Party of Five, 5..15 = Encounter Foes */
#define DS_VM_MAX_HAZARDS     8u
#define DS_VM_MAX_LOG        64u
#define DS_VM_MAX_INV        64u
#define DS_VM_MAX_LAWS      128u
#define DS_VM_MAX_VARS     4608u   /* Solve, attempt and evidence records plus VM variables */
#define DS_VM_MAX_FACTIONS   32u
#define DS_VM_MAX_LINKS      64u
#define DS_VM_MAX_MECHS     256u
#define DS_VM_MAX_CURRENCIES  8u

/* Extra outcome bit for LEARN_LAW duplicate detection */
#define DS_OUT_DUPLICATE     0x10u

/* Runtime combatant/party actor wrapping DsHeroState */
typedef struct {
    DsHeroState base;
    uint32_t    material_bits;     /* Worn gear + space-induced bits (e.g. Wet) */
    uint16_t    resist_mask;       /* Bitmask of DsDamageType resistances */
    int16_t     temp_ward;         /* Temporary damage buffer */
    int8_t      queued_edge;       /* +Edge / -Drag for next ROLL_TEST */
    int8_t      queued_flat;       /* Flat modifier for next ROLL_TEST */
    uint8_t     cond_turns[12];    /* Remaining duration per DsConditionBit */
    uint8_t     is_active;
    uint8_t     is_foe;
} DsActor;

typedef struct {
    uint8_t  hazard_id;
    uint8_t  duration;
    uint8_t  potency;
    uint8_t  band_mask;
} DsHazard;

typedef struct {
    uint16_t item_def_id;
    uint16_t count;
    uint8_t  owner_idx;            /* 0..4 = hero, 0xFE = party pack, 0xFF = vessel hold */
    uint8_t  charges;
    uint8_t  decoded;
    uint8_t  flags;
} DsInvSlot;

typedef struct {
    uint32_t vessel_id;
    uint32_t route_node_id;
    int16_t  hull, hull_max;
    int16_t  fuel, fuel_max;
    int16_t  supply, supply_max;
    uint8_t  sys[6];               /* Hull, Drive, Sensors, LifeSupport, Weapons, Rigging */
    int8_t   power[6];
} DsVesselState;

typedef struct {
    uint16_t faction_id;
    int16_t  standing;             /* -100 .. +100 */
    int16_t  debt;
    int8_t   attitude;             /* -2 Hostile .. +2 Allied */
    uint8_t  reserved;
} DsStandingEntry;

typedef struct {
    uint32_t var_id;
    int32_t  value;
} DsVarEntry;

typedef struct {
    uint32_t link_id;
    uint8_t  state;                /* 0=Open, 1=Locked, 2=Sealed, 3=Revealed */
    uint8_t  reserved;
    uint16_t body_id;
} DsLinkStateEntry;

typedef struct {
    uint32_t mech_id;
    uint8_t  state;
    uint8_t  jammed;
    uint16_t body_id;
} DsMechStateEntry;
_Static_assert(sizeof(DsLinkStateEntry) == 8 && sizeof(DsMechStateEntry) == 8, "Delta record size changed");

typedef struct {
    uint8_t  channel;              /* 0=Scene, 1=Combat, 2=Journal */
    uint8_t  op_source;            /* Opcode that emitted the event */
    uint16_t template_id;
    int32_t  arg0;
    int32_t  arg1;
} DsLogEvent;

/* Complete mutable runtime world/campaign state passed into the VM */
typedef struct {
    uint64_t rng_state;
    uint64_t world_ticks;
    DsWorldCoord party_coord;

    /* Actors: 0..4 Party, 5..15 Foes */
    DsActor  actors[DS_VM_MAX_ACTORS];
    uint8_t  actor_count;

    /* Active Space physical channels & rules */
    uint8_t  space_ch[DS_SPACE_CHANNELS]; /* Water, Light, Air, Power, Heat, Integrity */
    uint8_t  channel_rule[3];             /* 0=Normal, 1=Drag, 2=Suppressed, 3=Edge */
    uint8_t  channel_rule_turns[3];
    DsHazard hazards[DS_VM_MAX_HAZARDS];
    uint8_t  hazard_count;

    /* Active Society & Faction context (mounted from planet.bin) */
    DsSocietyRec           active_society;
    const DsFactionRec    *factions;
    uint32_t               faction_count;

    /* Mounted Mechanism / Conduit / Fact / Item tables */
    const DsMechanismRec   *mechs;
    uint32_t                mech_count;
    const DsConduitEdgeRec *conduits;
    uint32_t                conduit_count;
    const DsAtomRec        *atoms;
    uint32_t                atom_count;
    const DsItemDef        *item_defs;
    uint32_t                item_def_count;
    DsDatalog              *datalog;

    /* Sparse Deltas */
    DsVesselState    vessel;
    int32_t          currency[DS_VM_MAX_CURRENCIES];
    DsInvSlot        inv[DS_VM_MAX_INV];
    uint32_t         inv_count;
    DsDeltaLaw       laws[DS_VM_MAX_LAWS];
    uint32_t         law_count;
    DsVarEntry       vars[DS_VM_MAX_VARS];
    uint32_t         var_count;
    DsStandingEntry  standings[DS_VM_MAX_FACTIONS];
    uint32_t         standing_count;
    DsLinkStateEntry links[DS_VM_MAX_LINKS];
    uint32_t         link_count;
    uint32_t         link_revision; /* Invalidate cached travel times after a change. */
    DsMechStateEntry mech_states[DS_VM_MAX_MECHS];
    uint32_t         mech_state_count;

    /* Emitted HUD event buffer */
    DsLogEvent       logs[DS_VM_MAX_LOG];
    uint32_t         log_count;
} DsVmState;

/* Transient execution context for one opcode slice */
typedef struct {
    uint8_t  actor_idx;
    uint8_t  target_idx;
    uint8_t  triggering_idx;
    uint8_t  active_channel;       /* DsChannel of executing Technique/Item */
    uint16_t source_item_id;
    uint16_t target_faction_id;

    /* VM registers */
    uint8_t  outcome;              /* DsOutcomeMask + DS_OUT_DUPLICATE */
    int8_t   roll_edge;
    int16_t  margin;
    int32_t  last_value;
} DsExecCtx;

/* API */
void     ds_vm_init(DsVmState *vm, uint64_t rng_seed);
uint32_t ds_vm_next_level_xp(unsigned level);
unsigned ds_vm_award_xp(DsHeroState *hero, uint32_t xp);
unsigned ds_vm_skill_level(unsigned skill);
unsigned ds_vm_skill_rank(const DsHeroState *hero, unsigned skill);
uint64_t ds_vm_rng_next(DsVmState *vm);
int32_t  ds_vm_roll_packed_dice(DsVmState *vm, int32_t packed_dice);
uint32_t ds_vm_actor_materials(const DsVmState *vm, uint8_t actor_idx);
bool     ds_vm_available(const DsVmState *vm, uint8_t index);
/* Returns UINT8_MAX if nobody can act. */
uint8_t  ds_vm_pick_specialist(const DsVmState *vm, uint8_t attr_id, uint8_t skill_id, int8_t *out_assist_edge);

bool     ds_vm_exec(DsVmState *vm, DsExecCtx *ctx, const DsEffectOp *ops, uint32_t op_count);

#ifdef __cplusplus
}
#endif
#endif /* DS_VM_H */

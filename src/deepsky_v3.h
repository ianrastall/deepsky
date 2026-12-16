/* deepsky_v3.h — DeepSky v3 & Coursetome Win11 x64 Binary ABI (C17)
 *
 * Little-endian x86-64 only. Every struct is naturally aligned with zero
 * implicit compiler padding so MapViewOfFile() casts directly to typed arrays.
 * All section payloads in .bin containers begin on 64-byte boundaries.
 */
#ifndef DEEPSKY_V3_H
#define DEEPSKY_V3_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DS_SCHEMA_VER       0x0300u
#define DS_PARTY_SIZE       5u
#define DS_ATTR_COUNT       5u
#define DS_SKILL_COUNT      12u
#define DS_SPACE_CHANNELS   6u
#define DS_SPACE_HUB        0u /* Explicit hub room in DsSpaceRec.space_kind */
#define DS_START_FUEL       80u
#define DS_WORLD_MAX_EXITS  16u
#define DS_NONE_U16         0xFFFFu
#define DS_NONE_U32         0xFFFFFFFFu

/* FourCC section tags (little-endian) */
#define DS_FOURCC(a,b,c,d) \
    ((uint32_t)(uint8_t)(a) | ((uint32_t)(uint8_t)(b) << 8) | \
    ((uint32_t)(uint8_t)(c) << 16) | ((uint32_t)(uint8_t)(d) << 24))

#define DS_TAG_ATTR DS_FOURCC('A','T','T','R')
#define DS_TAG_SKIL DS_FOURCC('S','K','I','L')
#define DS_TAG_ORIG DS_FOURCC('O','R','I','G')
#define DS_TAG_CALL DS_FOURCC('C','A','L','L')
#define DS_TAG_DISC DS_FOURCC('D','I','S','C')
#define DS_TAG_TECH DS_FOURCC('T','E','C','H')
#define DS_TAG_EOPS DS_FOURCC('E','O','P','S')
#define DS_TAG_ITEM DS_FOURCC('I','T','E','M')
#define DS_TAG_BODY DS_FOURCC('B','O','D','Y')
#define DS_TAG_ORBT DS_FOURCC('O','R','B','T')
#define DS_TAG_DOMN DS_FOURCC('D','O','M','N')
#define DS_TAG_ZONE DS_FOURCC('Z','O','N','E')
#define DS_TAG_REGN DS_FOURCC('R','E','G','N')
#define DS_TAG_SITE DS_FOURCC('S','I','T','E')
#define DS_TAG_LEVL DS_FOURCC('L','E','V','L')
#define DS_TAG_SPCE DS_FOURCC('S','P','C','E')
#define DS_TAG_LINK DS_FOURCC('L','I','N','K')
#define DS_TAG_SOCI DS_FOURCC('S','O','C','I')
#define DS_TAG_FACT DS_FOURCC('F','A','C','T')
#define DS_TAG_MECH DS_FOURCC('M','E','C','H')
#define DS_TAG_COND DS_FOURCC('C','O','N','D')
#define DS_TAG_TERM DS_FOURCC('T','E','R','M')
#define DS_TAG_LAWS DS_FOURCC('L','A','W','S')
#define DS_TAG_ATOM DS_FOURCC('A','T','O','M')
#define DS_TAG_RULE DS_FOURCC('R','U','L','E')
#define DS_TAG_LOCK DS_FOURCC('L','O','C','K')
#define DS_TAG_OVRD DS_FOURCC('O','V','R','D')
#define DS_TAG_CHCE DS_FOURCC('C','H','C','E')
#define DS_TAG_STRP DS_FOURCC('S','T','R','P')
#define DS_TAG_PRTY DS_FOURCC('P','R','T','Y')
#define DS_TAG_DSPC DS_FOURCC('D','S','P','C')
#define DS_TAG_DLAW DS_FOURCC('D','L','A','W')
#define DS_TAG_DTRM DS_FOURCC('D','T','R','M')
#define DS_TAG_SIDX DS_FOURCC('S','I','D','X')
#define DS_TAG_SREF DS_FOURCC('S','R','E','F')
#define DS_TAG_PTCK DS_FOURCC('P','T','C','K')
#define DS_TAG_PMET DS_FOURCC('P','M','E','T')

#define DS_HDR_HAS_OVERRIDES   0x01u
#define DS_HDR_VERIFIED_ACYC   0x02u
#define DS_HDR_EXPANDED_LINKS  0x04u

/* Pack dice (count, sides, signed flat mod) into one int32_t */
#define DS_DICE(n, sides, mod) \
    ((int32_t)(((uint32_t)(uint8_t)(n) << 24) | \
               ((uint32_t)(uint8_t)(sides) << 16) | \
               ((uint32_t)(uint16_t)(int16_t)(mod))))

#define DS_DICE_COUNT(v) ((uint8_t)(((uint32_t)(v)) >> 24))
#define DS_DICE_SIDES(v) ((uint8_t)((((uint32_t)(v)) >> 16) & 0xFFu))
#define DS_DICE_MOD(v)   ((int16_t)((uint32_t)(v) & 0xFFFFu))

/* =========================================================================
 * Core Enumerations
 * ========================================================================= */

enum DsFileKind {
    DS_FILE_CORE = 0, DS_FILE_SECTOR = 1, DS_FILE_SYSTEM = 2,
    DS_FILE_PLANET = 3, DS_FILE_DELTA = 4
};

enum DsAttrId {
    DS_ATTR_VIG = 0, DS_ATTR_POI = 1, DS_ATTR_ACU = 2,
    DS_ATTR_SEN = 3, DS_ATTR_PRE = 4
};

enum DsSkillId {
    DS_SK_CLOSE = 0, DS_SK_TRAVERSE = 1, DS_SK_RANGED = 2, DS_SK_STEALTH = 3,
    DS_SK_PILOT = 4, DS_SK_MECHANISMS = 5, DS_SK_LORE = 6, DS_SK_PHYSICK = 7,
    DS_SK_SURVEY = 8, DS_SK_CHANNEL = 9, DS_SK_BROKER = 10, DS_SK_COMMAND = 11
};

enum DsChannel {
    DS_CH_MUNDANE = 0, DS_CH_ARCANE = 1, DS_CH_TECH = 2
};

enum DsBand {
    DS_BAND_FRONT = 0, DS_BAND_MID = 1, DS_BAND_BACK = 2
};

enum DsDamageType {
    DS_DMG_BLUNT = 0, DS_DMG_PIERCE = 1, DS_DMG_SLASH = 2,
    DS_DMG_HEAT = 3, DS_DMG_COLD = 4, DS_DMG_ELECTRIC = 5,
    DS_DMG_RADIANT = 6, DS_DMG_FORCE = 7, DS_DMG_TOXIN = 8, DS_DMG_PSYCHIC = 9
};

enum DsConditionBit {
    DS_COND_BLINDED    = 1u << 0,
    DS_COND_BURNING    = 1u << 1,
    DS_COND_CORRODED   = 1u << 2,
    DS_COND_DOWNED     = 1u << 3,
    DS_COND_FRIGHTENED = 1u << 4,
    DS_COND_MARKED     = 1u << 5,
    DS_COND_PINNED     = 1u << 6,
    DS_COND_POISONED   = 1u << 7,
    DS_COND_SHAKEN     = 1u << 8,
    DS_COND_STAGGERED  = 1u << 9,
    DS_COND_SUPPRESSED = 1u << 10,
    DS_COND_UNSEEN     = 1u << 11
};

enum DsMaterialBit {
    DS_MAT_FLAMMABLE  = 1u << 0,
    DS_MAT_CONDUCTIVE = 1u << 1,
    DS_MAT_WET        = 1u << 2,
    DS_MAT_RUSTED     = 1u << 3,
    DS_MAT_BRITTLE    = 1u << 4,
    DS_MAT_LUBRICANT  = 1u << 5,
    DS_MAT_AIRTIGHT   = 1u << 6,
    DS_MAT_MAGNETIC   = 1u << 7,
    DS_MAT_BUOYANT    = 1u << 8,
    DS_MAT_HEAVY      = 1u << 9,
    DS_MAT_SHARP      = 1u << 10,
    DS_MAT_INSULATED  = 1u << 11,
    DS_MAT_ACIDIC     = 1u << 12,
    DS_MAT_LUMINOUS   = 1u << 13,
    DS_MAT_CLOCKWORK  = 1u << 14,
    DS_MAT_POWERED    = 1u << 15
};

enum DsSpaceChannel {
    DS_SPCH_WATER = 0, DS_SPCH_LIGHT = 1, DS_SPCH_AIR = 2,
    DS_SPCH_POWER = 3, DS_SPCH_HEAT = 4, DS_SPCH_INTEGRITY = 5
};

enum DsTrigger {
    DS_TRG_ON_USE = 0, DS_TRG_ON_STATION = 1, DS_TRG_ON_ATTACKED = 2,
    DS_TRG_ON_ALLY_HIT = 3, DS_TRG_ON_TAKE_DMG = 4, DS_TRG_ON_TEST_FAIL = 5,
    DS_TRG_ON_TURN_START = 6, DS_TRG_ON_TURN_END = 7, DS_TRG_ON_HIT_DEAL = 8,
    DS_TRG_ON_ENTER_SPACE = 9, DS_TRG_ON_SPACE_CHANGE = 10, DS_TRG_ON_REST = 11
};

enum DsTermKind {
    DS_TERM_PERSON = 0, DS_TERM_FACTION = 1, DS_TERM_PLACE = 2, DS_TERM_THING = 3,
    DS_TERM_GOOD = 4, DS_TERM_MARK = 5, DS_TERM_TIME = 6, DS_TERM_MATTER = 7,
    DS_BLANK_NUMBER = 8
};

enum DsLawDomain {
    DS_LAW_MEASURE = 0, DS_LAW_MATERIAL = 1, DS_LAW_CRAFT = 2, DS_LAW_CUSTOM = 3,
    DS_LAW_MECHANISM = 4, DS_LAW_TONGUE = 5, DS_LAW_ERA = 6
};

enum DsLawScope {
    DS_SCOPE_UNIVERSAL = 0, DS_SCOPE_SYSTEM = 1, DS_SCOPE_PLANET = 2,
    DS_SCOPE_POLITY = 3, DS_SCOPE_SITE = 4
};

enum DsOutcomeMask {
    DS_OUT_MISHAP       = 0x01,
    DS_OUT_FAIL         = 0x02,
    DS_OUT_SUCCESS      = 0x04,
    DS_OUT_BREAKTHROUGH = 0x08,
    DS_OUT_ANY_PASS     = 0x0C
};

enum DsTargetSel {
    DS_TGT_SELF = 0, DS_TGT_CHOSEN = 1, DS_TGT_BAND_ALLIES = 2, DS_TGT_BAND_FOES = 3,
    DS_TGT_ALL_ALLIES = 4, DS_TGT_ALL_FOES = 5, DS_TGT_SPACE = 6, DS_TGT_VESSEL = 7,
    DS_TGT_FACTION = 8, DS_TGT_TRIGGERING = 9
};

enum DsPoolId {
    DS_POOL_HEALTH = 0, DS_POOL_FOCUS = 1, DS_POOL_STRAIN = 2, DS_POOL_AP = 3,
    DS_POOL_REFLEX = 4, DS_POOL_TEMP_WARD = 5, DS_POOL_CHARGE = 6,
    DS_POOL_HULL = 7, DS_POOL_FUEL = 8, DS_POOL_SUPPLY = 9
};

enum DsOpcode {
    /* Group A: Checks & Flow */
    DS_OP_ROLL_TEST        = 0x01,
    DS_OP_GATE_ACTOR       = 0x02,
    DS_OP_GATE_WORLD       = 0x03,
    DS_OP_SKIP_IF_NOT      = 0x04,
    DS_OP_MOD_ROLL         = 0x05,
    /* Group B: Combat & Vitals */
    DS_OP_DEAL_DAMAGE      = 0x10,
    DS_OP_HEAL_VITAL       = 0x11,
    DS_OP_MOD_POOL         = 0x12,
    DS_OP_APPLY_COND       = 0x13,
    DS_OP_CLEAR_COND       = 0x14,
    DS_OP_SHIFT_BAND       = 0x15,
    DS_OP_INTERCEPT        = 0x16,
    /* Group C: Physical Space & Materials */
    DS_OP_MOD_SPACE_STATE  = 0x20,
    DS_OP_TRIGGER_MECH     = 0x21,
    DS_OP_REACT_MATERIAL   = 0x22,
    DS_OP_SPAWN_HAZARD     = 0x23,
    DS_OP_SET_CHANNEL_RULE = 0x24,
    /* Group D: Knowledge & Deltas */
    DS_OP_RECORD_FACT      = 0x30,
    DS_OP_LEARN_LAW        = 0x31,
    DS_OP_DECODE_TECH      = 0x32,
    DS_OP_SET_LINK_STATE   = 0x33,
    DS_OP_SET_DELTA_VAR    = 0x34,
    /* Group E: Societies & Trade */
    DS_OP_MOD_STANDING     = 0x40,
    DS_OP_MOD_ATTITUDE     = 0x41,
    DS_OP_BROKER_FACT      = 0x42,
    DS_OP_MOD_CURRENCY     = 0x43,
    DS_OP_MOD_INVENTORY    = 0x44,
    /* Group F: Traversal & Rest */
    DS_OP_MOVE_PARTY       = 0x50,
    DS_OP_MOVE_VESSEL      = 0x51,
    DS_OP_MOD_VESSEL_SYS   = 0x52,
    DS_OP_APPLY_REST       = 0x53,
    DS_OP_EMIT_LOG         = 0x54
};

/* =========================================================================
 * Container Envelope & Universal Primitives
 * ========================================================================= */

typedef struct {
    uint32_t offset;
    uint16_t len;
    uint16_t flags;
} DsStrRef;
_Static_assert(sizeof(DsStrRef) == 8, "DsStrRef must be 8 bytes");

typedef struct {
    uint16_t system_id;
    uint16_t body_id;
    uint32_t site_id;
    uint16_t level_id;
    uint16_t space_id;
    int8_t   x;
    int8_t   y;
    uint8_t  facing;
    uint8_t  flags; /* 0x01=MobileVesselInternal, 0x02=ProceduralSpace */
} DsWorldCoord;
_Static_assert(sizeof(DsWorldCoord) == 16, "DsWorldCoord must be 16 bytes");

typedef struct {
    uint8_t  magic[4];       /* "DSKY" */
    uint16_t file_kind;
    uint16_t schema_ver;
    uint64_t world_seed;
    uint64_t content_hash;   /* XXH3-64 */
    uint32_t parent_id;
    uint32_t self_id;
    uint32_t section_count;
    uint32_t header_flags;   /* 0x01=HasOverrides, 0x02=VerifiedAcyclic */
    uint64_t total_bytes;
    uint64_t build_unix_utc;
    uint64_t reserved;
} DsFileHeader;
_Static_assert(sizeof(DsFileHeader) == 64, "DsFileHeader must be 64 bytes");

typedef struct {
    uint32_t tag;
    uint32_t record_size;
    uint64_t byte_offset;    /* 64-byte aligned */
    uint64_t byte_length;
    uint32_t record_count;
    uint32_t flags;
} DsSectionEntry;
_Static_assert(sizeof(DsSectionEntry) == 32, "DsSectionEntry must be 32 bytes");

/* Three contiguous ranges in SREF per site. The following site's links offset
 * marks the end of this site's locks. */
typedef struct {
    uint32_t links, mechs, locks;
} DsSiteIndex;
_Static_assert(sizeof(DsSiteIndex) == 12, "DsSiteIndex must be 12 bytes");

typedef struct {
    uint32_t locations;
    uint32_t reachable;
    uint32_t hubs;
    uint32_t flags; /* 0x01 = usable launch from primary hub */
} DsPortMeta;
_Static_assert(sizeof(DsPortMeta) == 16, "DsPortMeta must be 16 bytes");

typedef struct {
    uint8_t opcode;
    uint8_t target;
    uint8_t flags;           /* 0x01=Propagate, 0x02=UseLastVal, 0x04=Silent, 0x08=ScaleMargin */
    uint8_t sub_op;
    int32_t a;
    int32_t b;
    int32_t c;
} DsEffectOp;
_Static_assert(sizeof(DsEffectOp) == 16, "DsEffectOp must be 16 bytes");

/* =========================================================================
 * Coursetome Ruleset Records (core.bin)
 * ========================================================================= */

typedef struct {
    DsStrRef name;
    DsStrRef abbrev;
    uint8_t  attr_id;
    uint8_t  vital_link;
    uint16_t reserved0;
    uint32_t reserved1;
} DsAttrDef;
_Static_assert(sizeof(DsAttrDef) == 24, "DsAttrDef must be 24 bytes");

typedef struct {
    DsStrRef name;
    uint8_t  skill_id;
    uint8_t  default_attr;
    uint8_t  pillar_mask;    /* 0x01=Combat, 0x02=Space/Mech, 0x04=Lore/Social, 0x08=Survival */
    uint8_t  flags;
    uint32_t reserved;
} DsSkillDef;
_Static_assert(sizeof(DsSkillDef) == 16, "DsSkillDef must be 16 bytes");

typedef struct {
    DsStrRef name;
    DsStrRef trait_text;
    uint8_t  origin_id;
    int8_t   attr_mod[DS_ATTR_COUNT];
    uint8_t  tech_fam_bonus;
    uint8_t  lexicon_affinity;
    uint16_t innate_tech_id;
    uint16_t sense_mask;
    uint16_t resist_mask;
    uint16_t flags;
} DsOriginDef;
_Static_assert(sizeof(DsOriginDef) == 32, "DsOriginDef must be 32 bytes");

typedef struct {
    DsStrRef name;
    uint8_t  calling_id;
    uint8_t  default_band;
    uint8_t  base_attrs[DS_ATTR_COUNT];
    uint8_t  reserved0;
    uint8_t  base_skills[DS_SKILL_COUNT];
    uint16_t start_disc[2];
    uint16_t start_tech[3];
    uint16_t kit_items[5];
} DsCallingDef;
_Static_assert(sizeof(DsCallingDef) == 48, "DsCallingDef must be 48 bytes");

typedef struct {
    DsStrRef name;
    uint16_t disc_id;
    uint8_t  channel;
    uint8_t  min_tech_tier;
    uint8_t  prereq_attr;
    uint8_t  reserved;
    uint16_t flags;
} DsDisciplineDef;
_Static_assert(sizeof(DsDisciplineDef) == 16, "DsDisciplineDef must be 16 bytes");

typedef struct {
    DsStrRef name;
    DsStrRef summary;
    uint16_t tech_id;
    uint16_t disc_id;
    uint8_t  tier;
    uint8_t  trigger;
    uint8_t  ap_cost;
    uint8_t  focus_cost;
    uint8_t  range_band;
    uint8_t  channel;
    uint16_t op_count;
    uint32_t op_offset;
} DsTechniqueDef;
_Static_assert(sizeof(DsTechniqueDef) == 32, "DsTechniqueDef must be 32 bytes");

enum { DS_TECH_TRIAGE = 8, DS_TECH_SPARK = 24, DS_TECH_WISPLIGHT, DS_TECH_FIRST_AID,
       DS_SEED_TECH_COUNT, DS_SEED_OP_COUNT = 84 };

typedef struct {
    DsStrRef name;
    uint32_t material_bits;
    int32_t  dmg_dice;
    uint16_t item_def_id;
    uint16_t use_tech_id;    /* DS_NONE_U16 if passive/gear */
    uint16_t base_value;
    uint8_t  slot_kind;      /* 0=Hand, 1=Offhand, 2=Armour, 3=Tool, 4=Charm, 5=Consumable */
    uint8_t  tech_tier;
    uint8_t  channel;
    uint8_t  load_slots;
    int8_t   guard_mod;
    int8_t   soak_mod;
    uint8_t  dmg_type;
    uint8_t  max_charges;
    uint8_t  recharge_rule;  /* 0=None, 1=ShortRest, 2=LongRest, 3=SpacePower */
    uint8_t  range_band;
    uint32_t flags;
    uint32_t reserved;
} DsItemDef;
_Static_assert(sizeof(DsItemDef) == 40, "DsItemDef must be 40 bytes");

/* =========================================================================
 * Star System Records (system-<id>.bin)
 * ========================================================================= */

typedef struct {
    uint64_t body_seed;
    DsStrRef name;
    DsStrRef bin_filename;
    uint32_t primary_hub_site;
    uint32_t expected_hash32;
    uint16_t body_id;
    uint16_t orbit_au_x100;
    uint16_t flags;
    uint8_t  body_kind;      /* 0=Terrestrial, 1=Moon, 2=Belt, 3=Station, 4=Void */
    uint8_t  tech_ceiling;
} DsBodyManifest;
_Static_assert(sizeof(DsBodyManifest) == 40, "DsBodyManifest must be 40 bytes");

typedef struct {
    uint32_t edge_id;
    uint16_t from_body;
    uint16_t to_body;
    uint16_t fuel_cost;
    uint16_t travel_ticks;
    uint16_t gate_var_id;
    uint8_t  hazard_kind;
    uint8_t  flags;
} DsOrbitalEdge;
_Static_assert(sizeof(DsOrbitalEdge) == 16, "DsOrbitalEdge must be 16 bytes");

/* =========================================================================
 * Planet Hierarchy, Societies, Mechanisms (planet-<id>.bin)
 * ========================================================================= */

typedef struct {
    uint64_t seed;
    DsStrRef name;
    uint32_t first_zone;
    uint32_t zone_count;
    uint16_t domain_id;
    uint8_t  domain_kind;    /* 0=Continent, 1=Ocean, 2=InnerOcean, 3=InnerEarth, 4=Orbit */
    uint8_t  traversal_mode; /* 0=Delve, 1=Voyage, 2=Expedition, 3=Facility, 4=Void */
    int8_t   stratum_z;
    uint8_t  climate_id;
    uint8_t  base_hazard;
    uint8_t  flags;
} DsDomainRec;
_Static_assert(sizeof(DsDomainRec) == 32, "DsDomainRec must be 32 bytes");

typedef struct {
    uint64_t seed;
    DsStrRef name;
    uint32_t zone_id;
    uint32_t first_region;
    uint32_t region_count;
    uint16_t domain_id;
    uint16_t society_id;
} DsZoneRec;
_Static_assert(sizeof(DsZoneRec) == 32, "DsZoneRec must be 32 bytes");

typedef struct {
    uint64_t seed;
    DsStrRef name;
    uint32_t region_id;
    uint32_t zone_id;
    uint16_t biome_id;
    uint16_t dominant_faction;
    uint8_t  tech_tier;
    uint8_t  danger_tier;
    uint8_t  traversal_override;
    uint8_t  flags;
} DsRegionRec;
_Static_assert(sizeof(DsRegionRec) == 32, "DsRegionRec must be 32 bytes");

typedef struct {
    uint64_t seed;
    DsStrRef name;
    uint32_t site_id;
    uint32_t region_id;
    uint32_t first_level;
    uint16_t level_count;    /* 0 = deterministic on-demand expansion */
    uint16_t society_id;
    uint16_t faction_id;
    uint16_t economy_id;
    int16_t  map_x;
    int16_t  map_y;
    uint16_t flags;
    uint8_t  site_kind;
    uint8_t  tech_tier;
    uint8_t  traversal_mode;
    uint8_t  era_id;
    uint8_t  danger_tier;
    uint8_t  lexicon_id;
} DsSiteRec;
_Static_assert(sizeof(DsSiteRec) == 48, "DsSiteRec must be 48 bytes");

typedef struct {
    uint64_t seed;
    DsStrRef name;
    uint32_t site_id;
    uint32_t first_space;
    uint16_t level_id;
    int16_t  depth_index;
    uint16_t space_count;
    uint16_t flags;
} DsLevelRec;
_Static_assert(sizeof(DsLevelRec) == 32, "DsLevelRec must be 32 bytes");

typedef struct {
    uint64_t seed;
    DsStrRef name;
    uint32_t site_id;
    uint16_t level_id;
    uint16_t space_id;
    int8_t   grid_x;
    int8_t   grid_y;
    uint8_t  width;
    uint8_t  depth;
    uint8_t  space_kind;
    uint8_t  district_idx;
    uint8_t  tech_tier;
    uint8_t  channel_rule;
    uint8_t  ch[DS_SPACE_CHANNELS]; /* Water, Light, Air, Power, Heat, Integrity */
    uint16_t flags;
} DsSpaceRec;
_Static_assert(sizeof(DsSpaceRec) == 40, "DsSpaceRec must be 40 bytes");

typedef struct {
    uint32_t link_id;
    uint32_t from_site;
    uint32_t to_site;
    uint32_t gate_id;
    uint16_t from_level;
    uint16_t from_space;
    uint16_t to_level;
    uint16_t to_space;
    uint16_t to_body_id;     /* DS_NONE_U16 = same planet.bin */
    uint8_t  way;
    uint8_t  back_way;
    uint8_t  link_kind;
    uint8_t  squares;
    uint8_t  init_state;
    uint8_t  flags;
} DsLinkRec;
_Static_assert(sizeof(DsLinkRec) == 32, "DsLinkRec must be 32 bytes");

typedef struct {
    DsStrRef name;
    uint32_t law_op_slice;
    uint32_t population;
    uint16_t society_id;
    uint16_t flags;
    uint16_t export_good;
    uint16_t import_good;
    uint8_t  polity_kind;
    uint8_t  tech_tier;
    uint8_t  currency_id;
    uint8_t  primary_lexicon;
    int8_t   val_order;      /* -3 .. +3 */
    int8_t   val_secrecy;
    int8_t   val_tradition;
    int8_t   val_mercantile;
} DsSocietyRec;
_Static_assert(sizeof(DsSocietyRec) == 32, "DsSocietyRec must be 32 bytes");

typedef struct {
    DsStrRef name;
    uint32_t hq_site;
    uint16_t faction_id;
    uint16_t home_society_id;
    uint16_t ally_faction_id;
    uint16_t rival_faction_id;
    uint16_t resource_score;
    uint8_t  role_kind;
    uint8_t  flags;
} DsFactionRec;
_Static_assert(sizeof(DsFactionRec) == 24, "DsFactionRec must be 24 bytes");

typedef struct {
    uint32_t mech_id;
    uint32_t site_id;
    uint32_t first_conduit;
    uint16_t level_id;
    uint16_t space_id;
    uint16_t conduit_count;
    uint16_t material_bits;
    uint8_t  mech_kind;
    uint8_t  state_count;
    uint8_t  init_state;
    uint8_t  difficulty;
} DsMechanismRec;
_Static_assert(sizeof(DsMechanismRec) == 24, "DsMechanismRec must be 24 bytes");

typedef struct {
    uint32_t mech_id;
    uint32_t target_link_id;
    uint16_t target_level;
    uint16_t target_space;
    uint8_t  trigger_state;
    uint8_t  channel_id;
    int8_t   delta;
    uint8_t  flags;
} DsConduitEdgeRec;
_Static_assert(sizeof(DsConduitEdgeRec) == 16, "DsConduitEdgeRec must be 16 bytes");

/* =========================================================================
 * Stratified Datalog, Ledger Terms, Scoped Laws & Sentence Locks
 * ========================================================================= */

typedef struct {
    DsStrRef name;
    uint32_t term_id;
    uint16_t scope_id;
    uint8_t  term_kind;      /* enum DsTermKind (0..7) */
    uint8_t  flags;
} DsTermRec;
_Static_assert(sizeof(DsTermRec) == 16, "DsTermRec must be 16 bytes");

typedef struct {
    DsStrRef name;
    DsStrRef prose;
    uint32_t law_id;
    uint32_t scope_id;
    uint32_t first_rule;     /* Index into RULE */
    uint16_t rule_count;
    uint8_t  domain;         /* enum DsLawDomain (0..6) */
    uint8_t  scope_kind;     /* enum DsLawScope (0..4) */
} DsLawRec;
_Static_assert(sizeof(DsLawRec) == 32, "DsLawRec must be 32 bytes");

/* Compiled Datalog body item or ground fact atom.
 * arg_types packs 2 bits per arg: 0=TermId, 1=IntLiteral, 2=VarSlot(?0..?7). */
typedef struct {
    uint16_t pred_id;
    uint8_t  arity;          /* 1..3 */
    uint8_t  arg_types;
    int32_t  arg[3];
    uint8_t  item_kind;      /* 0=Atom, 1=NotAtom, 2=Arith, 3=Cmp, 4=SumAgg */
    uint8_t  op_code;        /* Arith/Cmp op for item_kind 2..3 */
    uint8_t  epistemic_tag;  /* 0=Rumour, 1=Claim, 2=Proof */
    uint8_t  flags;
} DsAtomRec;
_Static_assert(sizeof(DsAtomRec) == 20, "DsAtomRec must be 20 bytes");

typedef struct {
    uint32_t rule_id;
    uint32_t scope_id;       /* Site/Polity scope for local rules; 0 if law-owned */
    uint32_t head_atom_idx;  /* Index into ATOM */
    uint32_t first_body_idx; /* Index into ATOM */
    uint16_t body_count;
    uint8_t  stratum;        /* Precomputed stratification layer (0..N) */
    uint8_t  flags;          /* 0x01=LocalRoomRule, 0x02=HasWitnessBagSum */
    uint32_t owner_id;       /* law_id or space_id */
} DsRuleRec;
_Static_assert(sizeof(DsRuleRec) == 24, "DsRuleRec must be 24 bytes");

typedef struct {
    uint8_t  kind;           /* DsTermKind (0..7) or DS_BLANK_NUMBER (8) */
    uint8_t  var_slot;       /* Bound variable slot in lock query */
    uint16_t flags;
    int32_t  expected_val;   /* Verified term_id or int32 literal */
} DsLockBlank;
_Static_assert(sizeof(DsLockBlank) == 8, "DsLockBlank must be 8 bytes");

typedef struct {
    DsStrRef    ask_template;
    uint32_t    lock_id;
    uint32_t    site_id;
    uint32_t    first_query_atom;
    uint32_t    reward_value;
    uint16_t    level_id;
    uint16_t    space_id;
    uint16_t    query_atom_count;
    uint8_t     blank_count; /* 1..4 */
    uint8_t     flags;
    DsLockBlank blanks[4];
} DsLockQueryRec;
_Static_assert(sizeof(DsLockQueryRec) == 64, "DsLockQueryRec must be 64 bytes");

typedef struct {
    DsStrRef title;
    DsStrRef body;
    uint32_t site_id;
    uint32_t first_choice;
    uint16_t level_id;
    uint16_t space_id;
    uint16_t choice_count;
    uint16_t flags;
} DsOverrideRec;
_Static_assert(sizeof(DsOverrideRec) == 32, "DsOverrideRec must be 32 bytes");

typedef struct {
    DsStrRef label;
    DsStrRef hint;
    uint32_t op_offset;
    uint16_t op_count;
    uint16_t flags;
} DsChoiceRec;
_Static_assert(sizeof(DsChoiceRec) == 24, "DsChoiceRec must be 24 bytes");

/* =========================================================================
 * Sparse Save Records (journey.delta)
 * ========================================================================= */

typedef struct {
    char     name[24];
    uint32_t xp;
    uint32_t tech_bits[4];   /* Up to 128 learned techniques */
    uint32_t cond_mask;
    uint16_t equip_item[6];  /* Main, Off, Armour, Tool, Charm1, Charm2 */
    uint16_t flags;
    uint8_t  origin_id;
    uint8_t  calling_id;
    uint8_t  level;
    uint8_t  band;
    uint8_t  tech_fam_tier;
    uint8_t  strain;
    int16_t  hp;
    int16_t  hp_max;
    int16_t  focus;
    int16_t  focus_max;
    uint8_t  guard;
    uint8_t  soak;
    uint8_t  ap;
    uint8_t  reflex;
    uint8_t  attrs[DS_ATTR_COUNT];
    uint8_t  skills[DS_SKILL_COUNT];
    uint8_t  station_role;
    uint8_t  reserved[30];
} DsHeroState;
_Static_assert(sizeof(DsHeroState) == 128, "DsHeroState must be 128 bytes");

typedef struct {
    uint32_t site_id;
    uint16_t body_id;
    uint16_t level_id;
    uint16_t space_id;
    uint8_t  ch[DS_SPACE_CHANNELS];
} DsDeltaSpace;
_Static_assert(sizeof(DsDeltaSpace) == 16, "DsDeltaSpace must be 16 bytes");

typedef struct {
    DsWorldCoord learned_at;
    uint32_t     law_id;
    uint16_t     origin_body;
    uint8_t      status;     /* 0=Observed, 1=Hypothesized, 2=Confirmed */
    uint8_t      flags;
} DsDeltaLaw;
_Static_assert(sizeof(DsDeltaLaw) == 24, "DsDeltaLaw must be 24 bytes");

typedef struct {
    DsWorldCoord first_seen;
    uint32_t     term_id;
    uint16_t     origin_body;
    uint8_t      term_kind;
    uint8_t      flags;
} DsDeltaTerm;
_Static_assert(sizeof(DsDeltaTerm) == 24, "DsDeltaTerm must be 24 bytes");

#ifdef __cplusplus
}
#endif
#endif /* DEEPSKY_V3_H */

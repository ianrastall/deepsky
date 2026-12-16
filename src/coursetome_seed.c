/* coursetome_seed.c — Coursetome v3 Starter Ruleset & Bytecode Seed (C17)
 *
 * Compile check on Win11 x64:
 *   cl /nologo /std:c17 /W4 /WX /c coursetome_seed.c
 *   clang-cl /std:c17 /W4 /WX /c coursetome_seed.c
 */
#include "deepsky_v3.h"

/* Convenience seed wrappers (forge interns const char* -> DsStrRef into STRP) */
typedef struct { const char *name; const char *abbrev; uint8_t id, vital; } SeedAttr;
typedef struct { const char *name; uint8_t id, attr, pillar_mask; } SeedSkill;
typedef struct {
    const char *name; const char *trait;
    uint8_t id; int8_t mod[5]; uint8_t fam_bonus, lex_aff;
    uint16_t innate_tech, sense_mask, resist_mask;
} SeedOrigin;
typedef struct {
    const char *name; uint8_t id, band;
    uint8_t attrs[5]; uint8_t skills[12];
    uint16_t disc[2]; uint16_t tech[3]; uint16_t kit[5];
} SeedCalling;
typedef struct { const char *name; uint16_t id; uint8_t channel, min_tier, attr; } SeedDisc;
typedef struct {
    const char *name; const char *summary;
    uint16_t id, disc_id; uint8_t tier, trigger, ap, foc, band, ch;
    uint32_t op_off; uint16_t op_cnt;
} SeedTech;
typedef struct {
    const char *name; uint16_t id, use_tech, val; uint32_t mat; int32_t dice;
    uint8_t slot, tier, ch, load; int8_t grd, sok; uint8_t dmg_t, chg, rech, band;
} SeedItem;

/* =========================================================================
 * 1. Five Attributes & Twelve Skills
 * ========================================================================= */

const SeedAttr g_seed_attrs[DS_ATTR_COUNT] = {
    { "Vigor",    "VIG", DS_ATTR_VIG, DS_POOL_HEALTH },
    { "Poise",    "POI", DS_ATTR_POI, DS_POOL_AP     },
    { "Acumen",   "ACU", DS_ATTR_ACU, DS_POOL_FOCUS  },
    { "Sense",    "SEN", DS_ATTR_SEN, DS_POOL_FOCUS  },
    { "Presence", "PRE", DS_ATTR_PRE, DS_POOL_FOCUS  }
};

const SeedSkill g_seed_skills[DS_SKILL_COUNT] = {
    { "Close",      DS_SK_CLOSE,      DS_ATTR_VIG, 0x01 },
    { "Traverse",   DS_SK_TRAVERSE,   DS_ATTR_VIG, 0x0A },
    { "Ranged",     DS_SK_RANGED,     DS_ATTR_POI, 0x01 },
    { "Stealth",    DS_SK_STEALTH,    DS_ATTR_POI, 0x03 },
    { "Pilot",      DS_SK_PILOT,      DS_ATTR_POI, 0x02 },
    { "Mechanisms", DS_SK_MECHANISMS, DS_ATTR_ACU, 0x02 },
    { "Lore",       DS_SK_LORE,       DS_ATTR_ACU, 0x04 },
    { "Physick",    DS_SK_PHYSICK,    DS_ATTR_ACU, 0x09 },
    { "Survey",     DS_SK_SURVEY,     DS_ATTR_SEN, 0x06 },
    { "Channel",    DS_SK_CHANNEL,    DS_ATTR_SEN, 0x05 },
    { "Broker",     DS_SK_BROKER,     DS_ATTR_PRE, 0x04 },
    { "Command",    DS_SK_COMMAND,    DS_ATTR_PRE, 0x05 }
};

/* =========================================================================
 * 2. Twelve Disciplines
 * ========================================================================= */

enum {
    DISC_BLADEWORK = 0, DISC_BULWARK, DISC_MARKSMANSHIP, DISC_FIELDCRAFT,
    DISC_PHYSICK, DISC_SEAMANSHIP, DISC_STATECRAFT,
    DISC_ABJURATION, DISC_RESONANCE, DISC_CIPHERCRAFT,
    DISC_CLOCKCRAFT, DISC_TELEMETRY
};

const SeedDisc g_seed_disciplines[12] = {
    { "Bladework",    DISC_BLADEWORK,    DS_CH_MUNDANE, 0, DS_ATTR_VIG },
    { "Bulwark",      DISC_BULWARK,      DS_CH_MUNDANE, 0, DS_ATTR_VIG },
    { "Marksmanship", DISC_MARKSMANSHIP, DS_CH_MUNDANE, 0, DS_ATTR_POI },
    { "Fieldcraft",   DISC_FIELDCRAFT,   DS_CH_MUNDANE, 0, DS_ATTR_POI },
    { "Physick",      DISC_PHYSICK,      DS_CH_MUNDANE, 0, DS_ATTR_ACU },
    { "Seamanship",   DISC_SEAMANSHIP,   DS_CH_MUNDANE, 1, DS_ATTR_POI },
    { "Statecraft",   DISC_STATECRAFT,   DS_CH_MUNDANE, 0, DS_ATTR_PRE },
    { "Abjuration",   DISC_ABJURATION,   DS_CH_ARCANE,  0, DS_ATTR_SEN },
    { "Resonance",    DISC_RESONANCE,    DS_CH_ARCANE,  0, DS_ATTR_SEN },
    { "Ciphercraft",  DISC_CIPHERCRAFT,  DS_CH_ARCANE,  0, DS_ATTR_ACU },
    { "Clockcraft",   DISC_CLOCKCRAFT,   DS_CH_TECH,    3, DS_ATTR_ACU },
    { "Telemetry",    DISC_TELEMETRY,    DS_CH_TECH,    5, DS_ATTR_ACU }
};

/* =========================================================================
 * 3. Compiled Technique Bytecode Pool
 * ========================================================================= */

#define OP(code, tgt, flg, sub, A, B, C) \
    { (uint8_t)(code), (uint8_t)(tgt), (uint8_t)(flg), (uint8_t)(sub), \
      (int32_t)(A), (int32_t)(B), (int32_t)(C) }

const DsEffectOp g_seed_ops[DS_SEED_OP_COUNT] = {
    /* [0..2] Tech 0: Sweeping Cut */
    OP(DS_OP_ROLL_TEST,   DS_TGT_CHOSEN, 0, DS_ATTR_VIG, DS_SK_CLOSE, 0, 0),
    OP(DS_OP_SKIP_IF_NOT, DS_TGT_SELF,   0, DS_OUT_ANY_PASS, 1, 0, 0),
    OP(DS_OP_DEAL_DAMAGE, DS_TGT_CHOSEN, 0, DS_DMG_SLASH, DS_DICE(1,8,2), 0, DS_ATTR_VIG),

    /* [3..7] Tech 1: Pommel Check */
    OP(DS_OP_ROLL_TEST,   DS_TGT_CHOSEN, 0, DS_ATTR_VIG, DS_SK_CLOSE, 0, 0),
    OP(DS_OP_SKIP_IF_NOT, DS_TGT_SELF,   0, DS_OUT_ANY_PASS, 3, 0, 0),
    OP(DS_OP_DEAL_DAMAGE, DS_TGT_CHOSEN, 0, DS_DMG_BLUNT, DS_DICE(1,6,0), 0, DS_ATTR_VIG),
    OP(DS_OP_APPLY_COND,  DS_TGT_CHOSEN, 0, 9, 1, 0, 0), /* Staggered, 1 turn */
    OP(DS_OP_SHIFT_BAND,  DS_TGT_CHOSEN, 0, 0, -1, 0, 0),

    /* [8..9] Tech 2: Interpose (Reflex) */
    OP(DS_OP_INTERCEPT,   DS_TGT_CHOSEN, 0, 0, 4, 50, 0),
    OP(DS_OP_EMIT_LOG,    DS_TGT_SELF,   0, 1, 1001, 0, 0),

    /* [10..11] Tech 3: Brace Line */
    OP(DS_OP_MOD_POOL,    DS_TGT_BAND_ALLIES, 0, DS_POOL_TEMP_WARD, 4, 0, 0),
    OP(DS_OP_MOD_ROLL,    DS_TGT_SELF,        0, 0, 1, 0, 0),

    /* [12..15] Tech 4: Pinning Shot */
    OP(DS_OP_ROLL_TEST,   DS_TGT_CHOSEN, 0, DS_ATTR_POI, DS_SK_RANGED, 0, 0),
    OP(DS_OP_SKIP_IF_NOT, DS_TGT_SELF,   0, DS_OUT_ANY_PASS, 2, 0, 0),
    OP(DS_OP_DEAL_DAMAGE, DS_TGT_CHOSEN, 0, DS_DMG_PIERCE, DS_DICE(1,8,1), 0, DS_ATTR_POI),
    OP(DS_OP_APPLY_COND,  DS_TGT_CHOSEN, 0, 6, 1, 0, 0), /* Pinned */

    /* [16..19] Tech 5: Piercing Sight */
    OP(DS_OP_MOD_ROLL,    DS_TGT_SELF,   0, 0, 1, 0, 0),
    OP(DS_OP_ROLL_TEST,   DS_TGT_CHOSEN, 0, DS_ATTR_POI, DS_SK_RANGED, 0, 0),
    OP(DS_OP_SKIP_IF_NOT, DS_TGT_SELF,   0, DS_OUT_ANY_PASS, 1, 0, 0),
    OP(DS_OP_DEAL_DAMAGE, DS_TGT_CHOSEN, 0, DS_DMG_PIERCE, DS_DICE(2,6,2), 1, DS_ATTR_POI),

    /* [20..22] Tech 6: Fade Into Shadow */
    OP(DS_OP_ROLL_TEST,   DS_TGT_SELF,   0, DS_ATTR_POI, DS_SK_STEALTH, 14, 0),
    OP(DS_OP_SKIP_IF_NOT, DS_TGT_SELF,   0, DS_OUT_ANY_PASS, 1, 0, 0),
    OP(DS_OP_APPLY_COND,  DS_TGT_SELF,   0, 11, 2, 0, 0), /* Unseen, 2 turns */

    /* [23..24] Tech 7: Lay Caltrops */
    OP(DS_OP_SPAWN_HAZARD, DS_TGT_SPACE, 0, 1, 3, 4, 1u << DS_BAND_FRONT),
    OP(DS_OP_EMIT_LOG,     DS_TGT_SELF,  0, 1, 1002, 0, 0),

    /* [25..27] Tech 8: Field Triage */
    OP(DS_OP_CLEAR_COND,  DS_TGT_CHOSEN, 0, 0, DS_COND_DOWNED | DS_COND_POISONED, 1, 0),
    OP(DS_OP_HEAL_VITAL,  DS_TGT_CHOSEN, 0, DS_POOL_HEALTH, DS_DICE(1,8,2), 0, 0),
    OP(DS_OP_MOD_POOL,    DS_TGT_CHOSEN, 0, DS_POOL_STRAIN, -1, 0, 0),

    /* [28..29] Tech 9: Smelling Salts */
    OP(DS_OP_CLEAR_COND,  DS_TGT_BAND_ALLIES, 0, 0, DS_COND_SHAKEN | DS_COND_STAGGERED | DS_COND_BLINDED, 2, 0),
    OP(DS_OP_HEAL_VITAL,  DS_TGT_BAND_ALLIES, 0, DS_POOL_FOCUS, DS_DICE(0,0,2), 0, 0),

    /* [30..32] Tech 10: Hard Helm (Vessel Station) */
    OP(DS_OP_ROLL_TEST,      DS_TGT_SELF,   0, DS_ATTR_POI, DS_SK_PILOT, 14, 0),
    OP(DS_OP_SKIP_IF_NOT,    DS_TGT_SELF,   0, DS_OUT_ANY_PASS, 1, 0, 0),
    OP(DS_OP_MOD_VESSEL_SYS, DS_TGT_VESSEL, 0, 1, 10, 0, 0), /* Drive/Rigging +10 */

    /* [33..35] Tech 11: Grapple & Board */
    OP(DS_OP_SHIFT_BAND,  DS_TGT_SELF,   0, 0, 1, 0, 0),
    OP(DS_OP_MOD_ROLL,    DS_TGT_SELF,   0, 0, 1, 0, 0),
    OP(DS_OP_DEAL_DAMAGE, DS_TGT_CHOSEN, 0, DS_DMG_SLASH, DS_DICE(1,6,2), 0, DS_ATTR_POI),

    /* [36..39] Tech 12: Press Leverage */
    OP(DS_OP_GATE_WORLD,  DS_TGT_FACTION, 0, 2, 0, 0, 0), /* Has Contradiction */
    OP(DS_OP_SKIP_IF_NOT, DS_TGT_SELF,    0, DS_OUT_SUCCESS, 1, 0, 0),
    OP(DS_OP_MOD_ROLL,    DS_TGT_SELF,    0, 0, 1, 0, 0),
    OP(DS_OP_BROKER_FACT, DS_TGT_FACTION, 0, 1, 0, 0, 0), /* Intent=Blackmail */

    /* [40..41] Tech 13: Rally Company */
    OP(DS_OP_CLEAR_COND,  DS_TGT_ALL_ALLIES, 0, 0, DS_COND_FRIGHTENED | DS_COND_SHAKEN, 1, 0),
    OP(DS_OP_MOD_ROLL,    DS_TGT_ALL_ALLIES, 0, 0, 1, 0, 0),

    /* [42..43] Tech 14: Aegis Ward */
    OP(DS_OP_MOD_POOL,         DS_TGT_CHOSEN, 0, DS_POOL_TEMP_WARD, 8, 0, 0),
    OP(DS_OP_SET_CHANNEL_RULE, DS_TGT_SPACE,  0, DS_CH_ARCANE, 3, 2, 0), /* Arcane Edge 2t */

    /* [44..46] Tech 15: Sever Channel (Reflex) */
    OP(DS_OP_ROLL_TEST,   DS_TGT_TRIGGERING, 0, DS_ATTR_SEN, DS_SK_CHANNEL, 16, 0),
    OP(DS_OP_SKIP_IF_NOT, DS_TGT_SELF,       0, DS_OUT_ANY_PASS, 1, 0, 0),
    OP(DS_OP_APPLY_COND,  DS_TGT_TRIGGERING, 0, 10, 1, 0, 0), /* Suppressed */

    /* [47..51] Tech 16: Cinder Arc */
    OP(DS_OP_ROLL_TEST,      DS_TGT_CHOSEN,    0, DS_ATTR_SEN, DS_SK_CHANNEL, 0, 0),
    OP(DS_OP_SKIP_IF_NOT,    DS_TGT_SELF,      0, DS_OUT_ANY_PASS, 3, 0, 0),
    OP(DS_OP_DEAL_DAMAGE,    DS_TGT_CHOSEN,    0, DS_DMG_HEAT, DS_DICE(2,6,0), 0, DS_ATTR_SEN),
    OP(DS_OP_REACT_MATERIAL, DS_TGT_BAND_FOES, 0, 0, DS_MAT_FLAMMABLE, DS_DICE(1,6,0), DS_DMG_HEAT),
    OP(DS_OP_APPLY_COND,     DS_TGT_CHOSEN,    0, 1, 2, 0, 0), /* Burning */

    /* [52..53] Tech 17: Lantern Pulse */
    OP(DS_OP_MOD_SPACE_STATE, DS_TGT_SPACE,    0, DS_SPCH_LIGHT, 50, 0, 0),
    OP(DS_OP_CLEAR_COND,      DS_TGT_ALL_FOES, 0, 0, DS_COND_UNSEEN, 1, 0),

    /* [54..56] Tech 18: Read the Grain */
    OP(DS_OP_ROLL_TEST,   DS_TGT_SELF, 0, DS_ATTR_ACU, DS_SK_LORE, 14, 0),
    OP(DS_OP_SKIP_IF_NOT, DS_TGT_SELF, 0, DS_OUT_ANY_PASS, 1, 0, 0),
    OP(DS_OP_EMIT_LOG,    DS_TGT_SELF, 0, 2, 2001, 0, 0), /* Journal law/clue hint */

    /* [57..60] Tech 19: Echo Strike */
    OP(DS_OP_ROLL_TEST,   DS_TGT_CHOSEN, 0, DS_ATTR_SEN, DS_SK_CHANNEL, 0, 0),
    OP(DS_OP_SKIP_IF_NOT, DS_TGT_SELF,   0, DS_OUT_ANY_PASS, 2, 0, 0),
    OP(DS_OP_DEAL_DAMAGE, DS_TGT_CHOSEN, 0, DS_DMG_PSYCHIC, DS_DICE(1,8,2), 1, DS_ATTR_ACU),
    OP(DS_OP_APPLY_COND,  DS_TGT_CHOSEN, 0, 5, 2, 0, 0), /* Marked */

    /* [61..64] Tech 20: Sluice Override */
    OP(DS_OP_GATE_ACTOR,  DS_TGT_SELF, 0, 2, DS_MAT_LUBRICANT, 0, 0),
    OP(DS_OP_SKIP_IF_NOT, DS_TGT_SELF, 0, DS_OUT_SUCCESS, 1, 0, 0),
    OP(DS_OP_MOD_ROLL,    DS_TGT_SELF, 0, 0, 1, 0, 0),
    OP(DS_OP_ROLL_TEST,   DS_TGT_SELF, 0, DS_ATTR_ACU, DS_SK_MECHANISMS, 14, 0),

    /* [65..68] Tech 21: Spring-Bolt Snare */
    OP(DS_OP_ROLL_TEST,   DS_TGT_CHOSEN, 0, DS_ATTR_ACU, DS_SK_MECHANISMS, 0, 0),
    OP(DS_OP_SKIP_IF_NOT, DS_TGT_SELF,   0, DS_OUT_ANY_PASS, 2, 0, 0),
    OP(DS_OP_DEAL_DAMAGE, DS_TGT_CHOSEN, 0, DS_DMG_PIERCE, DS_DICE(1,8,1), 0, DS_ATTR_ACU),
    OP(DS_OP_APPLY_COND,  DS_TGT_CHOSEN, 0, 6, 2, 0, 0), /* Pinned */

    /* [69..74] Tech 22: Arc Discharge */
    OP(DS_OP_ROLL_TEST,      DS_TGT_CHOSEN,    0, DS_ATTR_ACU, DS_SK_RANGED, 0, 0),
    OP(DS_OP_SKIP_IF_NOT,    DS_TGT_SELF,      0, DS_OUT_ANY_PASS, 4, 0, 0),
    OP(DS_OP_DEAL_DAMAGE,    DS_TGT_CHOSEN,    0, DS_DMG_ELECTRIC, DS_DICE(2,6,0), 0, DS_ATTR_ACU),
    OP(DS_OP_REACT_MATERIAL, DS_TGT_BAND_FOES, 0, 0, DS_MAT_WET | DS_MAT_CONDUCTIVE, DS_DICE(1,6,0), DS_DMG_ELECTRIC),
    OP(DS_OP_SKIP_IF_NOT,    DS_TGT_SELF,      0, DS_OUT_BREAKTHROUGH, 1, 0, 0),
    OP(DS_OP_APPLY_COND,     DS_TGT_CHOSEN,    0, 9, 1, 0, 0), /* Staggered on Breakthrough */

    /* [75..77] Tech 23: Patch Conduit */
    OP(DS_OP_MOD_SPACE_STATE, DS_TGT_SPACE,  0x01, DS_SPCH_POWER, 25, 0, 0), /* Propagate */
    OP(DS_OP_MOD_VESSEL_SYS,  DS_TGT_VESSEL, 0,    0, 12, 0, 0),             /* Hull +12 */
    OP(DS_OP_DECODE_TECH,     DS_TGT_SELF,   0,    1, 15, 0, 0),

    /* [78..80] Spark, [81..82] Wisp Light, [83] First Aid */
    OP(DS_OP_ROLL_TEST,      DS_TGT_CHOSEN,   0, DS_ATTR_SEN, DS_SK_CHANNEL, 0, 0),
    OP(DS_OP_SKIP_IF_NOT,    DS_TGT_SELF,     0, DS_OUT_ANY_PASS, 1, 0, 0),
    OP(DS_OP_DEAL_DAMAGE,    DS_TGT_CHOSEN,   0, DS_DMG_HEAT, DS_DICE(1,4,1), 0, -1),
    OP(DS_OP_MOD_SPACE_STATE,DS_TGT_SPACE,   0, DS_SPCH_LIGHT, 15, 0, 0),
    OP(DS_OP_CLEAR_COND,     DS_TGT_ALL_FOES,0, 0, DS_COND_UNSEEN, 1, 0),
    OP(DS_OP_HEAL_VITAL,     DS_TGT_CHOSEN,   0, DS_POOL_HEALTH, DS_DICE(1,4,1), 0, 0)
};

/* =========================================================================
 * 4. Techniques by discipline
 * ========================================================================= */

const SeedTech g_seed_techs[DS_SEED_TECH_COUNT] = {
    { "Sweeping Cut",     "1d8+2 Slash in Front band.",             0, DISC_BLADEWORK,    1, DS_TRG_ON_USE,      1, 1, DS_BAND_FRONT, DS_CH_MUNDANE,  0, 3 },
    { "Pommel Check",     "1d6 Blunt, Stagger and push 1 band.",    1, DISC_BLADEWORK,    2, DS_TRG_ON_USE,      1, 2, DS_BAND_FRONT, DS_CH_MUNDANE,  3, 5 },
    { "Interpose",        "Reflex: cut 4 dmg and absorb half.",     2, DISC_BULWARK,      1, DS_TRG_ON_ALLY_HIT, 0, 1, DS_BAND_FRONT, DS_CH_MUNDANE,  8, 2 },
    { "Brace Line",       "+4 Temp Ward to band, +1 Edge next.",    3, DISC_BULWARK,      1, DS_TRG_ON_USE,      1, 1, DS_BAND_FRONT, DS_CH_MUNDANE, 10, 2 },
    { "Pinning Shot",     "1d8+1 Pierce and Pin target.",           4, DISC_MARKSMANSHIP, 1, DS_TRG_ON_USE,      1, 2, DS_BAND_MID,   DS_CH_MUNDANE, 12, 4 },
    { "Piercing Sight",   "2d6+2 Pierce with Edge, ignores Soak.",  5, DISC_MARKSMANSHIP, 2, DS_TRG_ON_USE,      2, 2, DS_BAND_BACK,  DS_CH_MUNDANE, 16, 4 },
    { "Fade Into Shadow", "Stealth 14 to become Unseen 2 turns.",   6, DISC_FIELDCRAFT,   1, DS_TRG_ON_USE,      1, 1, DS_BAND_MID,   DS_CH_MUNDANE, 20, 3 },
    { "Lay Caltrops",     "Hazard in Front band for 3 turns.",      7, DISC_FIELDCRAFT,   1, DS_TRG_ON_USE,      1, 1, DS_BAND_MID,   DS_CH_MUNDANE, 23, 2 },
    { "Field Triage",     "Clear Downed/Poison, heal 1d8+2, -1 Str",8, DISC_PHYSICK,      1, DS_TRG_ON_USE,      1, 1, DS_BAND_MID,   DS_CH_MUNDANE, 25, 3 },
    { "Smelling Salts",   "Clear mental/sight conds, +2 Focus.",    9, DISC_PHYSICK,      2, DS_TRG_ON_USE,      1, 2, DS_BAND_MID,   DS_CH_MUNDANE, 28, 2 },
    { "Hard Helm",        "Station: Pilot 14 for +10 vessel drive.",10,DISC_SEAMANSHIP,   1, DS_TRG_ON_STATION,  0, 1, DS_BAND_MID,   DS_CH_MUNDANE, 30, 3 },
    { "Grapple & Board",  "Advance 1 band with Edge, 1d6+2 Slash.", 11,DISC_SEAMANSHIP,   1, DS_TRG_ON_USE,      1, 1, DS_BAND_FRONT, DS_CH_MUNDANE, 33, 3 },
    { "Press Leverage",   "Broker contradiction for faction pull.", 12,DISC_STATECRAFT,   1, DS_TRG_ON_USE,      0, 1, DS_BAND_MID,   DS_CH_MUNDANE, 36, 4 },
    { "Rally Company",    "Clear Fear/Shaken, +1 Edge to party.",   13,DISC_STATECRAFT,   2, DS_TRG_ON_USE,      1, 2, DS_BAND_MID,   DS_CH_MUNDANE, 40, 2 },
    { "Aegis Ward",       "+8 Temp Ward and 2t Arcane Edge.",       14,DISC_ABJURATION,   1, DS_TRG_ON_USE,      1, 2, DS_BAND_BACK,  DS_CH_ARCANE,  42, 2 },
    { "Sever Channel",    "Reflex: Channel 16 to Suppress caster.", 15,DISC_ABJURATION,   2, DS_TRG_ON_ATTACKED, 0, 2, DS_BAND_BACK,  DS_CH_ARCANE,  44, 3 },
    { "Cinder Arc",       "2d6 Heat, ignites Flammable in band.",   16,DISC_RESONANCE,    1, DS_TRG_ON_USE,      1, 2, DS_BAND_BACK,  DS_CH_ARCANE,  47, 5 },
    { "Lantern Pulse",    "+50 Space Light, strips Unseen.",        17,DISC_RESONANCE,    1, DS_TRG_ON_USE,      1, 1, DS_BAND_MID,   DS_CH_ARCANE,  52, 2 },
    { "Read the Grain",   "Lore 14 to surface law/clue hint.",      18,DISC_CIPHERCRAFT,  1, DS_TRG_ON_USE,      0, 1, DS_BAND_BACK,  DS_CH_ARCANE,  54, 3 },
    { "Echo Strike",      "1d8+2 Psychic ignoring Soak + Mark.",    19,DISC_CIPHERCRAFT,  1, DS_TRG_ON_USE,      1, 2, DS_BAND_BACK,  DS_CH_ARCANE,  57, 4 },
    { "Sluice Override",  "Mechanisms 14 (+1 Edge w/ Lubricant).",  20,DISC_CLOCKCRAFT,   1, DS_TRG_ON_USE,      1, 1, DS_BAND_MID,   DS_CH_TECH,    61, 4 },
    { "Spring-Bolt Snare","1d8+1 Pierce and Pin for 2 turns.",      21,DISC_CLOCKCRAFT,   1, DS_TRG_ON_USE,      1, 1, DS_BAND_MID,   DS_CH_TECH,    65, 4 },
    { "Arc Discharge",    "2d6 Electric, chains Wet/Conductive.",   22,DISC_TELEMETRY,    2, DS_TRG_ON_USE,      1, 2, DS_BAND_MID,   DS_CH_TECH,    69, 6 },
    { "Patch Conduit",    "+25% Power cascade, +12 Hull, decode.",  23,DISC_TELEMETRY,    2, DS_TRG_ON_USE,      2, 2, DS_BAND_MID,   DS_CH_TECH,    75, 3 },
    { "Spark",           "Cantrip. 1d4+1 heat.", DS_TECH_SPARK, DISC_RESONANCE, 0, DS_TRG_ON_USE, 1, 0, DS_BAND_BACK, DS_CH_ARCANE, 78, 3 },
    { "Wisp Light",      "Cantrip. Adds light and reveals foes.", DS_TECH_WISPLIGHT, DISC_RESONANCE, 0, DS_TRG_ON_USE, 1, 0, DS_BAND_MID, DS_CH_ARCANE, 81, 2 },
    { "First Aid",       "Restore 1d4+1 HP to a standing ally.", DS_TECH_FIRST_AID, DISC_PHYSICK, 0, DS_TRG_ON_USE, 1, 1, DS_BAND_MID, DS_CH_MUNDANE, 83, 1 }
};

/* =========================================================================
 * 5. Eighteen Cross-Genre Starter Items (Tier 2 Keep -> Tier 5 Inner Earth)
 * ========================================================================= */

const SeedItem g_seed_items[18] = {
    /* Weapons */
    { "Guard Shortsword",   0,  DS_NONE_U16, 15, DS_MAT_CONDUCTIVE|DS_MAT_SHARP,       DS_DICE(1,6,1), 0, 2, DS_CH_MUNDANE, 1, 0, 0, DS_DMG_SLASH,    0, 0, DS_BAND_FRONT },
    { "Boarding Cutlass",   1,  DS_NONE_U16, 22, DS_MAT_CONDUCTIVE|DS_MAT_SHARP,       DS_DICE(1,8,0), 0, 3, DS_CH_MUNDANE, 1, 1, 0, DS_DMG_SLASH,    0, 0, DS_BAND_FRONT },
    { "Iron Wrench",        2,  20,          12, DS_MAT_CONDUCTIVE|DS_MAT_HEAVY,       DS_DICE(1,6,0), 0, 3, DS_CH_MUNDANE, 1, 0, 0, DS_DMG_BLUNT,    0, 0, DS_BAND_FRONT },
    { "Recurve Shortbow",   3,  DS_NONE_U16, 25, DS_MAT_FLAMMABLE,                     DS_DICE(1,6,1), 0, 2, DS_CH_MUNDANE, 2, 0, 0, DS_DMG_PIERCE,   0, 0, DS_BAND_BACK  },
    { "Clockwork Repeater", 4,  21,          65, DS_MAT_CLOCKWORK|DS_MAT_CONDUCTIVE,   DS_DICE(1,8,1), 0, 4, DS_CH_TECH,    2, 0, 0, DS_DMG_PIERCE,   6, 1, DS_BAND_MID   },
    { "Arc Prod (Salvage)", 5,  22,         140, DS_MAT_POWERED|DS_MAT_CONDUCTIVE,     DS_DICE(2,6,0), 0, 5, DS_CH_TECH,    2, 0, 0, DS_DMG_ELECTRIC, 4, 3, DS_BAND_MID   },
    /* Shields & Armour */
    { "Iron Buckler",       6,  2,           18, DS_MAT_CONDUCTIVE|DS_MAT_HEAVY,       0,              1, 2, DS_CH_MUNDANE, 1, 2, 0, DS_DMG_BLUNT,    0, 0, DS_BAND_FRONT },
    { "Oiled Watch Coat",   7,  DS_NONE_U16, 20, DS_MAT_INSULATED,                     0,              2, 2, DS_CH_MUNDANE, 2, 1, 1, DS_DMG_BLUNT,    0, 0, DS_BAND_FRONT },
    { "Riveted Brigandine", 8,  DS_NONE_U16, 45, DS_MAT_CONDUCTIVE|DS_MAT_HEAVY,       0,              2, 2, DS_CH_MUNDANE, 3, 1, 3, DS_DMG_BLUNT,    0, 0, DS_BAND_FRONT },
    { "Seal-Cloth Suit",    9,  DS_NONE_U16,120, DS_MAT_AIRTIGHT|DS_MAT_INSULATED,     0,              2, 5, DS_CH_TECH,    2, 2, 2, DS_DMG_BLUNT,    0, 0, DS_BAND_FRONT },
    /* Tools, Foci & Consumables */
    { "Tin of Tallow",     10,  DS_NONE_U16,  4, DS_MAT_LUBRICANT|DS_MAT_FLAMMABLE,    0,              5, 1, DS_CH_MUNDANE, 1, 0, 0, DS_DMG_BLUNT,    3, 0, DS_BAND_FRONT },
    { "Salt-Glass Lantern",11,  17,          14, DS_MAT_LUMINOUS|DS_MAT_BRITTLE,       0,              3, 2, DS_CH_MUNDANE, 1, 0, 0, DS_DMG_HEAT,     4, 2, DS_BAND_MID   },
    { "Physick Satchel",   12,  8,           24, DS_MAT_INSULATED,                     0,              3, 2, DS_CH_MUNDANE, 1, 0, 0, DS_DMG_BLUNT,    4, 2, DS_BAND_MID   },
    { "Surveyor Alidade",  13,  18,          35, DS_MAT_CONDUCTIVE|DS_MAT_CLOCKWORK,   0,              3, 3, DS_CH_MUNDANE, 1, 0, 0, DS_DMG_BLUNT,    0, 0, DS_BAND_BACK  },
    { "Tuning Fork",       14,  14,          30, DS_MAT_CONDUCTIVE,                    0,              3, 2, DS_CH_ARCANE,  1, 0, 0, DS_DMG_FORCE,    0, 0, DS_BAND_BACK  },
    { "Lead Sounding Line",15,  DS_NONE_U16, 10, DS_MAT_HEAVY,                         0,              3, 2, DS_CH_MUNDANE, 1, 0, 0, DS_DMG_BLUNT,    0, 0, DS_BAND_MID   },
    { "Tonic Flask",       16,  8,            8, DS_MAT_BRITTLE,                       0,              5, 2, DS_CH_MUNDANE, 1, 0, 0, DS_DMG_BLUNT,    1, 0, DS_BAND_MID   },
    { "Conduit Splice Kit",17,  23,          95, DS_MAT_POWERED|DS_MAT_INSULATED,      0,              3, 5, DS_CH_TECH,    1, 0, 0, DS_DMG_ELECTRIC, 3, 3, DS_BAND_MID   }
};

/* =========================================================================
 * 6. Eight Origins & Six Starter Callings
 * ========================================================================= */

const SeedOrigin g_seed_origins[8] = {
    { "Keep-Born",     "+1 PRE; Edge on Broker in guild/feudal polities.", 0, {0,0,0,0,1}, 0, DS_LAW_CUSTOM,    12, 0x00, 0x00 },
    { "Deep-Folk",     "+1 SEN; Darkvision; immune to tight-space Strain.",1, {0,0,0,1,0}, 0, DS_LAW_MEASURE,   17, 0x01, 0x00 },
    { "Coast-Kin",     "+1 POI; no water penalty; Edge on Voyage Pilot.",  2, {0,1,0,0,0}, 0, DS_LAW_MEASURE,   10, 0x00, 0x00 },
    { "Forge-Bred",    "+1 VIG; +1 Soak vs Heat; craft law affinity.",     3, {1,0,0,0,0}, 0, DS_LAW_CRAFT,      3, 0x00, 1u<<DS_DMG_HEAT },
    { "Steppe-Runner", "+1 VIG; ignores first daily march Strain.",        4, {1,0,0,0,0}, 0, DS_LAW_ERA,        6, 0x00, 0x00 },
    { "Vault-Touched", "+1 ACU; +1 Tech Familiarity; senses live Power.",  5, {0,0,1,0,0}, 1, DS_LAW_MECHANISM, 23, 0x02, 0x00 },
    { "Tide-Scholar",  "+1 ACU; Edge when confirming Law-Book tongues.",   6, {0,0,1,0,0}, 0, DS_LAW_TONGUE,    18, 0x00, 0x00 },
    { "Void-Born",     "+1 POI; no low-g Drag; halves air-loss Strain.",   7, {0,1,0,0,0}, 1, DS_LAW_MECHANISM, 10, 0x04, 0x00 }
};

const SeedCalling g_seed_callings[6] = {
    /*                         V P A S Pr    Cl Tr Rn St Pi Me Lo Ph Su Ch Br Co */
    { "Warden",    0, DS_BAND_FRONT, {5,3,2,3,4}, {2,1,0,0,0,0,0,0,0,0,1,2}, {DISC_BLADEWORK,   DISC_BULWARK},    {0, 2, 3},   {0, 6, 8, 16, DS_NONE_U16} },
    { "Scout",     1, DS_BAND_MID,   {3,5,3,4,2}, {0,1,2,1,0,0,0,0,2,0,0,0}, {DISC_MARKSMANSHIP,DISC_FIELDCRAFT}, {4, 6, 7},   {3, 0, 7, 11, 16}          },
    { "Artificer", 2, DS_BAND_MID,   {3,3,5,3,3}, {0,0,1,0,0,2,1,2,0,0,0,0}, {DISC_CLOCKCRAFT,  DISC_TELEMETRY},  {20, 21, 8}, {2, 7, 10, 12, 17}         },
    { "Scholar",   3, DS_BAND_BACK,  {2,3,5,4,3}, {0,0,0,0,0,0,2,1,2,0,1,0}, {DISC_CIPHERCRAFT, DISC_PHYSICK},    {18, 8, 9},  {13, 12, 11, 16, DS_NONE_U16} },
    { "Cantor",    4, DS_BAND_BACK,  {2,3,3,5,4}, {0,0,0,0,0,0,2,0,1,2,0,1}, {DISC_ABJURATION,  DISC_RESONANCE},  {14, 16, 17},{14, 7, 11, 16, DS_NONE_U16} },
    { "Broker",    5, DS_BAND_MID,   {3,4,3,2,5}, {1,0,0,1,2,0,0,0,0,0,2,0}, {DISC_STATECRAFT,  DISC_SEAMANSHIP}, {12, 13, 10},{1, 7, 15, 10, 16}         }
};

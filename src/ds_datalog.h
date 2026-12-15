/* ds_datalog.h — Stratified Datalog Engine & Floor Verifier (C17, Win11 x64) */
#ifndef DS_DATALOG_H
#define DS_DATALOG_H

#include "deepsky_v3.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DS_DL_MAX_VARS       16u
#define DS_DL_MAX_PREDS      512u
#define DS_DL_MAX_LOCK_HITS  16u

/* DsAtomRec.arg_types 2-bit slot encoding */
enum DsArgType {
    DS_ARG_TERM = 0u,
    DS_ARG_INT  = 1u,
    DS_ARG_VAR  = 2u
};

#define DS_ARG_PACK(t0, t1, t2) \
    ((uint8_t)(((t0) & 3u) | (((t1) & 3u) << 2) | (((t2) & 3u) << 4)))
#define DS_ARG_GET(mask, i) ((uint8_t)(((mask) >> ((i) * 2u)) & 3u))

/* DsAtomRec.item_kind */
enum DsItemKind {
    DS_ITEM_ATOM     = 0u,
    DS_ITEM_NOT_ATOM = 1u,
    DS_ITEM_ARITH    = 2u, /* arg[0]=dst_var, arg[1]=lhs, arg[2]=rhs */
    DS_ITEM_CMP      = 3u, /* arg[0]=lhs,     arg[1]=rhs */
    DS_ITEM_SUM_AGG  = 4u  /* arg[0]=dst_var, arg[1]=sum_var, arg[2]=body_len */
};

/* DsAtomRec.op_code for DS_ITEM_ARITH */
enum DsArithOp {
    DS_ARITH_ADD = 0u,
    DS_ARITH_SUB = 1u,
    DS_ARITH_MUL = 2u,
    DS_ARITH_DIV = 3u
};

/* DsAtomRec.op_code for DS_ITEM_CMP */
enum DsCmpOp {
    DS_CMP_EQ  = 0u,
    DS_CMP_NEQ = 1u,
    DS_CMP_LT  = 2u,
    DS_CMP_LE  = 3u,
    DS_CMP_GT  = 4u,
    DS_CMP_GE  = 5u
};

/* Ground fact stored in engine memory (20 bytes) */
typedef struct {
    uint16_t pred_id;
    uint8_t  arity;
    uint8_t  arg_types;
    int32_t  arg[3];
    uint8_t  epistemic_tag; /* 0=Rumour, 1=Claim, 2=Proof */
    uint8_t  reserved[3];
} DsGroundFact;

/* Contradiction pair (Claim vs Proof on same pred_id + subject arg[0]) */
typedef struct {
    uint32_t claim_fact_idx;
    uint32_t proof_fact_idx;
} DsContradiction;

/* Runtime / forge Datalog store */
typedef struct {
    DsGroundFact *facts;
    uint32_t     *fact_next;     /* Intrusive next index per predicate */
    uint32_t      fact_count;
    uint32_t      fact_cap;

    uint32_t     *hash_slots;    /* 1-based fact index; 0 = empty */
    uint32_t      hash_cap;

    uint32_t      pred_head[DS_DL_MAX_PREDS]; /* 1-based index; 0 = empty */
} DsDatalog;

/* Projected answers returned by querying a DsLockQueryRec */
typedef struct {
    uint32_t count;
    int32_t  vals[DS_DL_MAX_LOCK_HITS][4];
    uint8_t  types[DS_DL_MAX_LOCK_HITS][4];
} DsLockResults;

/* Verifier input structures (7-rule floor/site audit) */
typedef struct {
    uint32_t room_id;
    int8_t   district_idx;       /* -1=Hub, 0..5=District */
    uint8_t  is_clue;
    uint32_t first_fact;
    uint16_t fact_count;
    uint32_t first_local_rule;
    uint16_t local_rule_count;
} DsCheckRoom;

typedef struct {
    uint32_t law_id;
    uint8_t  is_carried;         /* 1 if also taught on an earlier floor */
    uint32_t first_rule;
    uint16_t rule_count;
    uint32_t first_taught;       /* Indices into DsFloorCheckInput.taught_rooms */
    uint16_t taught_count;
} DsCheckLaw;

typedef struct {
    const DsAtomRec      *atoms;
    uint32_t              atom_count;
    const DsRuleRec      *rules;
    uint32_t              rule_count;
    const DsCheckRoom    *rooms;
    uint32_t              room_count;
    const DsCheckLaw     *laws;
    uint32_t              law_count;
    const uint32_t       *taught_rooms; /* Room indices referenced by laws */
    const DsLockQueryRec *locks;
    uint32_t              lock_count;
    const int8_t         *lock_districts; /* district_idx per lock */
    const DsTermRec      *terms;
    uint32_t              term_count;
} DsFloorCheckInput;

enum DsVerifyCode {
    DS_VFY_OK                     = 0,
    DS_VFY_ERR_UNSTRATIFIABLE     = 1,
    DS_VFY_ERR_LOCK_NOT_UNIQUE    = 2,
    DS_VFY_ERR_LOCK_WRONG_ANSWER  = 3,
    DS_VFY_ERR_CLUE_REDUNDANT     = 4,
    DS_VFY_ERR_LAW_NOT_TAUGHT     = 5,
    DS_VFY_ERR_CARRIED_ON_PATH    = 6,
    DS_VFY_ERR_FEW_CANDIDATES     = 7,
    DS_VFY_ERR_INTERLOCK_CYCLE    = 8
};

typedef struct {
    int      code;
    uint32_t lock_idx;
    uint32_t culprit_id; /* room_id, law_id, or blank_idx depending on code */
    uint32_t found_count;
    uint32_t interlock_mask[16]; /* bit d set in [k] if lock k needs district d */
} DsVerifyReport;

/* Core API */
bool     ds_dl_init(DsDatalog *dl, uint32_t initial_cap);
void     ds_dl_free(DsDatalog *dl);
void     ds_dl_clear(DsDatalog *dl);

bool     ds_dl_add_fact(DsDatalog *dl, const DsAtomRec *atom);
bool     ds_dl_stratify(const DsAtomRec *atoms, DsRuleRec *rules, uint32_t rule_count, uint8_t *out_max_stratum);
bool     ds_dl_eval(DsDatalog *dl, const DsAtomRec *atoms, const DsRuleRec *rules, uint32_t rule_count, uint8_t max_stratum);
bool     ds_dl_query_lock(const DsDatalog *dl, const DsAtomRec *atoms, const DsLockQueryRec *lock, DsLockResults *out);
uint32_t ds_dl_find_contradictions(const DsDatalog *dl, DsContradiction *out, uint32_t max_out);

/* 7-Rule Floor/Site Verifier */
DsVerifyReport ds_dl_verify_floor(const DsFloorCheckInput *in);

#ifdef __cplusplus
}
#endif
#endif /* DS_DATALOG_H */

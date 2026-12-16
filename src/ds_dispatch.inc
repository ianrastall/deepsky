/* Local floor dispatches, astrometric bearing logs, and next-step routing. */

#define DS_TAG_ASTR DS_FOURCC('A','S','T','R')

typedef struct {
    uint64_t sys_hash;
    uint32_t site_id;
    uint16_t body_id;
    uint16_t level_id;
} DsVoidBearing;
_Static_assert(sizeof(DsVoidBearing) == 16, "DsVoidBearing must be 16 bytes");

static const struct {
    const char *title, *situation, *request, *seal_source, *thread_source;
    const char *first_note, *second_note, *decision;
    const char *published, *sold, *contact, *testimony, *bearing_note;
} dispatch_stories[] = {
    {"The Uncounted Cargo",
     "Mara the tallykeeper is being framed for missing clinic crates while the broker who shorted the shipment walks free.",
     "Mara hid the original manifest before the broker could burn it. Compare her two notes to find the locker.",
     "Mara's carbon copy", "A runner's note",
     "The manifest was signed before docking, pointing to a private locker off the hub.",
     "The runner's note shows Mara stamped the count early under threat to keep the clinic's credit line open.",
     "At R1, clear Mara publicly and expose the forced signature, or sell the manifest back to the broker.",
     "The original count clears Mara of theft. She tells the assembly why she signed early. The clinic opens its stores and posts a watch.",
     "The broker buys back the only original. Mara's name stays on the charge sheet and the clinic still owes him for the missing crates.",
     "Mara, the tallykeeper",
     "I stamped the count before the crates came in. The broker said the clinic would lose its credit if I made him wait. Put that in the record too.",
     "Clinic relay logs an unindexed carrier pulse drifting between outer systems."},

    {"Names in the Water",
     "Whole residential blocks are about to lose their water ration while connected households stay quietly exempt.",
     "Iven, the pump keeper, copied the cutback list and hid it in a dispatch locker before the official rolls seal.",
     "The pump keeper's log", "A maintenance docket",
     "The valve schedule was altered two shifts ago, leaving a paper copy in one of the hub lockers.",
     "The maintenance docket shows Iven's own mother's block was placed on the exempt list to buy his silence.",
     "At R1, publish the list so every tap shares the ration equally, or sell it to the water factor.",
     "The families bring the order to the assembly. Iven gives up his exemption. The blocks keep their water and organize a floor watch.",
     "The water factor buys the order. Iven's own block keeps its exemption. He leaves the pumps before the cuts begin.",
     "Iven, the pump keeper",
     "They put my mother's block on the exempt list. I let myself call that fair. Her tap can take its turn with the others.",
     "Deep-well hydrophone catches a low-frequency navigational echo outside this system's chart."},

    {"The Quiet Shift",
     "Sella's brother vanished after taking overtime, and the contractor refuses to tell the families where the crew was sent.",
     "A guard hid a signed transfer order in one of the hub lockers. Cross-check the two marks to recover it.",
     "A guard's deposit stub", "The night clerk's note",
     "The crew was moved off-manifest through a sealed bay, and the locker holds their destination.",
     "The night clerk's note shows the guard hid the order because his own son was on the same roster.",
     "At R1, hand the transfer order to the families, or sell it to the contractor to bury the roster.",
     "Sella takes the transfer order to the families of the missing workers. They set out together and leave a watch at the gate.",
     "The contractor buys the order and burns it. Sella keeps setting her brother's bowl out after the shift bell.",
     "Sella, sister of a missing worker",
     "I told him to take the overtime. Rent was due. If you find where they sent him, tell me where. The other families are waiting on the same bell.",
     "A stowaway's chalked bearing on the transfer stub points into the dark gap between systems."},

    {"The Cold Berth",
     "A salvage crew is being locked out of their own airlock berth so a syndicate factor can seize their hull for scrap.",
     "Harbor clerk Tovin stashed the notarized berth deed in a hub locker before the lien notice posted.",
     "Tovin's berth ledger", "A dockhand's tally",
     "The lien was backdated by two shifts, voiding the seizure if the original deed surfaces.",
     "The dockhand's tally shows the salvage crew missed their prior mooring fee to pay for an emergency rescue.",
     "At R1, file the deed publicly to save the crew's hull, or sell it to the syndicate factor.",
     "The assembly voids the backdated lien and posts a dock watch. The salvage crew keeps their hull and shares spare rations.",
     "The factor buys the deed and torches it. By nightfall the salvage crew is stranded on the concourse without a berth.",
     "Tovin, harbor clerk",
     "They skipped berth dues to buy oxygen canisters for a pinned welder. If the law can't tell theft from rescue, the law needs a witness.",
     "The crew's salvaged star-compass holds a faint interstitial drift vector."},

    {"The Dimming Line",
     "Power is being siphoned from the infirmary wing to run an unlicensed smelter three bays over.",
     "Line tech Orla locked the metered load-sheet away before the overseer could wipe the breaker logs.",
     "Orla's breaker strip", "A shift foreman's chit",
     "The unlicensed tap draws through the floor's main bus, and the load-sheet names the account behind it.",
     "The foreman's chit shows the smelter is forging hull plates for an overdue refugee barge rather than private profit.",
     "At R1, publish the load-sheet to restore infirmary power, or sell it to the smelter's backer.",
     "The infirmary bus is restored and the assembly negotiates scheduled power sharing under a floor watch.",
     "The backer buys the load-sheet. The smelter keeps running at full draw while the infirmary runs on failing batteries.",
     "Orla, line technician",
     "Nobody asked the infirmary patients if they volunteered to freeze in the dark. Put both halves of the truth on the board.",
     "The breaker strip carries a stamped astrometric checksum from an uncharted void transit."},

    {"The Sealed Ballot",
     "A district safety vote was declared invalid overnight, leaving a cracked bulkhead unpatched above occupied quarters.",
     "Archivist Nera hid the certified tally sheet in a dispatch locker before the committee sealed the vault.",
     "Nera's vault receipt", "A courier's slip",
     "The vote passed by a clear margin, and the locker holds the signed count.",
     "The courier's slip shows Nera held the filing back one shift hoping to add repairs for her own block first.",
     "At R1, post the certified tally so bulkhead repairs begin now, or sell it to the committee chair.",
     "The certified tally forces immediate bulkhead repairs and installs a floor watch. Nera steps down from the archive.",
     "The committee chair buys and destroys the tally. The bulkhead groans overhead while the quarters stay unpatched.",
     "Nera, floor archivist",
     "I held the sheet back one shift to tack on my own block's repairs. That gave them the excuse to void it. Fix the wall anyway.",
     "An old survey stamp on the ballot margin marks a bearing between the outer systems."}
};

const char *ds_dispatch_seal(unsigned label) { return label & 1 ? "Moon" : "Sun"; }
const char *ds_dispatch_thread(unsigned label) { return label & 2 ? "Copper" : "Blue"; }

static bool astrometry_path(bool create_dir, char *out, size_t cap, bool *missing) {
    wchar_t dir[512];
    if (!local_app_dir_wide(dir, create_dir, missing)) return false;
    char utf8[960];
    if (!wide_to_utf8(dir, utf8, sizeof(utf8))) return false;
    snprintf(out, cap, "%s\\astrometry.delta", utf8);
    return true;
}

static uint32_t load_void_bearings_count(bool use_local_save) {
    if (!use_local_save) return 0u;
    char path[1024];
    bool missing = false;
    if (!astrometry_path(false, path, sizeof(path), &missing) || missing) return 0u;
    DsBinFile bin;
    if (ds_bin_open(&bin, path) != DS_BIN_OK) return 0u;
    uint32_t cnt = 0u;
    (void)ds_bin_section(&bin, DS_TAG_ASTR, sizeof(DsVoidBearing), &cnt);
    ds_bin_close(&bin);
    return cnt;
}

static void record_void_bearing(DsWorld *w, uint32_t site_id, uint16_t level_id) {
    if (!w || !w->use_local_save || !w->sys.bin.header) return;
    char path[1024];
    if (!astrometry_path(true, path, sizeof(path), NULL)) return;

    DsVoidBearing entry = {
        .sys_hash = w->sys.bin.header->content_hash,
        .site_id  = site_id,
        .body_id  = w->planet.body_id,
        .level_id = level_id
    };

    DsVoidBearing *list = NULL;
    uint32_t count = 0u;
    DsBinFile bin;
    if (ds_bin_open(&bin, path) == DS_BIN_OK) {
        uint32_t n = 0u;
        const DsVoidBearing *existing = (const DsVoidBearing *)ds_bin_section(&bin, DS_TAG_ASTR, sizeof(DsVoidBearing), &n);
        if (existing && n > 0u) {
            for (uint32_t i = 0u; i < n; ++i) {
                if (existing[i].sys_hash == entry.sys_hash &&
                    existing[i].body_id  == entry.body_id &&
                    existing[i].site_id  == entry.site_id &&
                    existing[i].level_id == entry.level_id) {
                    w->void_bearings = n;
                    ds_bin_close(&bin);
                    return;
                }
            }
            list = malloc((size_t)(n + 1u) * sizeof(*list));
            if (list) {
                memcpy(list, existing, (size_t)n * sizeof(*list));
                count = n;
            }
        }
        ds_bin_close(&bin);
    }

    if (!list) {
        list = malloc(sizeof(*list));
        if (!list) return;
        count = 0u;
    }
    list[count++] = entry;

    DsBinWriter wr;
    ds_bin_writer_init(&wr);
    ds_bin_writer_add(&wr, DS_TAG_ASTR, sizeof(DsVoidBearing), count, list, 0u);
    if (ds_bin_writer_commit(&wr, path, DS_FILE_DELTA, 0x484F4D45564F4944ULL, 0u, 0u, 0u) == DS_BIN_OK) {
        w->void_bearings = count;
    }
    free(list);
}

static bool ds_dispatch_complete_entry(const DsDispatch *d) {
    if (!d) return false;
    if (!d->title || !d->title[0] || !d->situation || !d->situation[0] || !d->contact || !d->contact[0]) return false;
    if (!d->first_note || !d->first_note[0] || !d->second_note || !d->second_note[0]) return false;
    if (d->seal_room == d->thread_room || !d->decision || !d->decision[0]) return false;
    if (!d->published || !d->published[0] || !d->sold || !d->sold[0]) return false;
    return true;
}

static uint64_t dispatch_key(DsDispatchRecord record) {
    return survey_key((DsSurvey){.site = record.site, .body = record.body, .level = record.level});
}

static uint32_t dispatch_slot(const DsWorld *w, uint64_t key) {
    uint32_t lo = 0, hi = w->dispatch_count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (dispatch_key(w->dispatches[mid]) < key) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}

static enum DsDispatchState dispatch_state(const DsWorld *w, uint32_t site, uint16_t level) {
    uint64_t key = dispatch_key((DsDispatchRecord){.site = site, .body = w->planet.body_id, .level = level});
    uint32_t pos = dispatch_slot(w, key);
    return pos < w->dispatch_count && dispatch_key(w->dispatches[pos]) == key
               ? w->dispatches[pos].state : DS_DISPATCH_OPEN;
}

bool ds_world_dispatch_published(const DsWorld *w, uint32_t site, uint16_t level) {
    return dispatch_state(w, site, level) == DS_DISPATCH_PUBLISHED;
}

static bool put_dispatch(DsWorld *w, DsDispatchRecord value) {
    uint64_t key = dispatch_key(value);
    uint32_t at = dispatch_slot(w, key);
    if (at < w->dispatch_count && dispatch_key(w->dispatches[at]) == key) {
        w->dispatches[at] = value;
        return true;
    }
    if (w->dispatch_count == w->dispatch_capacity) {
        uint32_t cap = w->dispatch_capacity ? w->dispatch_capacity * 2 : 16;
        if (cap <= w->dispatch_capacity) return false;
        DsDispatchRecord *records = realloc(w->dispatches, (size_t)cap * sizeof(*records));
        if (!records) return false;
        w->dispatches = records;
        w->dispatch_capacity = cap;
    }
    memmove(w->dispatches + at + 1, w->dispatches + at, (w->dispatch_count - at) * sizeof(value));
    w->dispatches[at] = value;
    ++w->dispatch_count;
    return true;
}

bool ds_world_dispatch(const DsWorld *w, DsDispatch *lead) {
    *lead = (DsDispatch){0};
    if (!w->cur_level || !w->planet.index) return false;
    uint32_t site = w->cur_site->site_id;
    uint16_t level = w->cur_level->level_id;
    const DsSiteIndex *index = w->planet.index;
    for (uint32_t ref = index[site].links; ref < index[site].mechs; ++ref) {
        const DsLinkRec *link = &w->planet.links[w->planet.refs[ref]];
        if (link->to_body_id != DS_NONE_U16 || link->from_site != site || link->to_site != site ||
            link->from_level != level || link->to_level != level) continue;
        if (!link->from_space && link->way < 4) lead->rooms[link->way] = link->to_space;
        if (!link->to_space && link->back_way < 4) lead->rooms[link->back_way] = link->from_space;
    }
    uint64_t seen = ds_world_visited(w, level);
    uint64_t seed = wmix64(w->cur_level->seed ^ UINT64_C(0x44535041544348));
    for (unsigned i = 0; i < 4; ++i) {
        if (!lead->rooms[i] || lead->rooms[i] >= w->cur_level->space_count || lead->rooms[i] >= 64) return false;
        for (unsigned j = 0; j < i; ++j)
            if (lead->rooms[i] == lead->rooms[j]) return false;
        lead->label[i] = (uint8_t)((i + (seed & 3)) & 3);
    }
    unsigned variant = (unsigned)((seed >> 10) % _countof(dispatch_stories));
    lead->title         = dispatch_stories[variant].title;
    lead->situation     = dispatch_stories[variant].situation;
    lead->request       = dispatch_stories[variant].request;
    lead->seal_source   = dispatch_stories[variant].seal_source;
    lead->thread_source = dispatch_stories[variant].thread_source;
    lead->first_note    = dispatch_stories[variant].first_note;
    lead->second_note   = dispatch_stories[variant].second_note;
    lead->decision      = dispatch_stories[variant].decision;
    lead->published     = dispatch_stories[variant].published;
    lead->sold          = dispatch_stories[variant].sold;
    lead->contact       = dispatch_stories[variant].contact;
    lead->bearing_note  = dispatch_stories[variant].bearing_note;
    lead->target        = (uint8_t)((seed >> 2) & 3);
    lead->seal_room     = (uint8_t)((seed >> 4) & 3);
    lead->thread_room   = (uint8_t)((lead->seal_room + 1 + (seed >> 6) % 3) & 3);
    lead->seal_read     = (seen & (UINT64_C(1) << lead->rooms[lead->seal_room])) != 0;
    lead->thread_read   = (seen & (UINT64_C(1) << lead->rooms[lead->thread_room])) != 0;
    lead->state         = dispatch_state(w, site, level);
    if (lead->state != DS_DISPATCH_OPEN) lead->testimony = dispatch_stories[variant].testimony;
    lead->bounty        = 55 + 10 * w->cur_site->danger_tier;
    lead->sale          = lead->bounty * 4;
    return ds_dispatch_complete_entry(lead);
}

bool ds_world_dispatch_act(DsWorld *w, enum DsDispatchAction action, char *report, size_t cap) {
    DsDispatch lead;
    if (!ds_world_dispatch(w, &lead)) return false;
    uint16_t room = w->cur_space->space_id;
    enum DsDispatchState next;
    if (action == DS_DISPATCH_SEARCH) {
        if (lead.state != DS_DISPATCH_OPEN || !lead.seal_read || !lead.thread_read) return false;
        bool locker = false;
        for (unsigned i = 0; i < 4; ++i) locker |= room == lead.rooms[i];
        if (!locker) return false;
        if (room != lead.rooms[lead.target]) {
            w->vm.world_ticks += 2;
            snprintf(report, cap, "The locker holds a routine waybill. Checking it cost 2 ticks.");
            return false;
        }
        next = DS_DISPATCH_FOUND;
    } else {
        if (lead.state != DS_DISPATCH_FOUND || room != 0 ||
            (action != DS_DISPATCH_PUBLISH && action != DS_DISPATCH_SELL)) return false;
        next = action == DS_DISPATCH_PUBLISH ? DS_DISPATCH_PUBLISHED : DS_DISPATCH_SOLD;
    }
    DsDispatchRecord record = {.site = w->cur_site->site_id, .body = w->planet.body_id,
                               .level = w->cur_level->level_id, .state = (uint8_t)next};
    if (!put_dispatch(w, record)) {
        snprintf(report, cap, "The party could not record the dispatch.");
        return false;
    }
    ++w->vm.world_ticks;
    if (next == DS_DISPATCH_FOUND) {
        snprintf(report, cap, "The original dispatch is intact. Bring it to F%u / R1 to decide who receives it.",
                 (unsigned)w->cur_level->level_id + 1u);
    } else {
        record_void_bearing(w, w->cur_site->site_id, w->cur_level->level_id);
        unsigned coins = next == DS_DISPATCH_SOLD ? lead.sale : lead.bounty;
        int32_t *wallet = &w->vm.currency[0];
        *wallet = *wallet > INT32_MAX - (int32_t)coins ? INT32_MAX : *wallet + (int32_t)coins;
        if (next == DS_DISPATCH_PUBLISHED) {
            int supply = w->vm.vessel.supply;
            int max = w->vm.vessel.supply_max;
            int added = max - supply < 4 ? max - supply : 4;
            if (added < 0) added = 0;
            w->vm.vessel.supply += (int16_t)added;
            snprintf(report, cap, "%s  +%u coin, +%d supplies. Bearing logged.", lead.published, coins, added);
        } else {
            snprintf(report, cap, "%s  +%u coin. Bearing logged.", lead.sold, coins);
        }
    }
    return true;
}

/* Floor BFS: find the immediate outbound exit index leading from current room to target_room */
static int next_exit_toward_room(const DsWorld *w, uint16_t target_room) {
    if (!w->cur_level || !w->cur_space || !w->planet.index) return -1;
    uint16_t n = w->cur_level->space_count;
    uint16_t start = w->cur_space->space_id;
    if (start >= n || target_room >= n || n > 64u || start == target_room) return -1;

    uint32_t site = w->cur_site->site_id;
    uint16_t level = w->cur_level->level_id;
    int16_t first_hop[64];
    uint16_t queue[64];
    for (unsigned i = 0u; i < 64u; ++i) first_hop[i] = -1;

    uint32_t head = 0u, tail = 0u;
    first_hop[start] = -2;
    queue[tail++] = start;

    const DsSiteIndex *idx = &w->planet.index[site];
    while (head < tail) {
        uint16_t u = queue[head++];
        for (uint32_t ref = idx->links; ref < idx->mechs; ++ref) {
            const DsLinkRec *lk = &w->planet.links[w->planet.refs[ref]];
            if (lk->to_body_id != DS_NONE_U16 || lk->from_site != site || lk->to_site != site ||
                lk->from_level != level || lk->to_level != level) continue;
            uint8_t st = ds_world_link_state(w, lk);
            if (st == 1u || st == 2u) continue;
            uint16_t v = UINT16_MAX;
            if (lk->from_space == u) v = lk->to_space;
            else if (lk->back_way != 0xFFu && lk->to_space == u) v = lk->from_space;
            if (v >= n || first_hop[v] != -1) continue;
            first_hop[v] = (u == start) ? (int16_t)v : first_hop[u];
            if (v == target_room) {
                uint16_t hop = (uint16_t)first_hop[v];
                for (uint32_t e = 0u; e < w->exit_count; ++e) {
                    const DsExitView *ev = &w->exits[e];
                    if (ev->to_body_id == DS_NONE_U16 && ev->to_site == site &&
                        ev->to_level == level && ev->to_space == hop &&
                        ev->state != 1u && ev->state != 2u) {
                        return (int)e;
                    }
                }
                return -1;
            }
            queue[tail++] = v;
        }
    }
    return -1;
}

bool ds_world_next_step(const DsWorld *w, DsNextStep *out) {
    if (!w || !out) return false;
    memset(out, 0, sizeof(*out));
    out->target_room = UINT16_MAX;
    unsigned fl = w->cur_level ? (unsigned)w->cur_level->level_id + 1u : 1u;

    /* Priority 1: Active encounter threat */
    for (uint32_t i = DS_PARTY_SIZE; i < w->vm.actor_count; ++i) {
        if (w->vm.actors[i].base.hp > 0) {
            out->kind = DS_NEXT_COMBAT;
            snprintf(out->label, sizeof(out->label), "Resolve Encounter [E]");
            snprintf(out->detail, sizeof(out->detail), "Hostile contact in %s blocks further investigation.",
                     w->space_name);
            return true;
        }
    }

    /* Priority 2 & 3: Open or recovered floor dispatch */
    DsDispatch lead;
    if (ds_world_dispatch(w, &lead)) {
        uint16_t cur = w->cur_space->space_id;
        if (lead.state == DS_DISPATCH_OPEN) {
            if (!lead.seal_read) {
                uint16_t goal = lead.rooms[lead.seal_room];
                int ex = next_exit_toward_room(w, goal);
                out->target_room = goal;
                if (ex >= 0) {
                    out->kind = DS_NEXT_EXIT;
                    out->param0 = (uint8_t)ex;
                    snprintf(out->label, sizeof(out->label), "Go to F%u / R%u", fl, (unsigned)w->exits[ex].to_space + 1u);
                    snprintf(out->detail, sizeof(out->detail), "Head toward F%u / R%u to read %s.",
                             fl, (unsigned)goal + 1u, lead.seal_source);
                    return true;
                }
            } else if (!lead.thread_read) {
                uint16_t goal = lead.rooms[lead.thread_room];
                int ex = next_exit_toward_room(w, goal);
                out->target_room = goal;
                if (ex >= 0) {
                    out->kind = DS_NEXT_EXIT;
                    out->param0 = (uint8_t)ex;
                    snprintf(out->label, sizeof(out->label), "Go to F%u / R%u", fl, (unsigned)w->exits[ex].to_space + 1u);
                    snprintf(out->detail, sizeof(out->detail), "Head toward F%u / R%u to check %s.",
                             fl, (unsigned)goal + 1u, lead.thread_source);
                    return true;
                }
            } else {
                uint16_t goal = lead.rooms[lead.target];
                out->target_room = goal;
                if (cur == goal) {
                    out->kind = DS_NEXT_DISPATCH_ACT;
                    out->param0 = (uint8_t)DS_DISPATCH_SEARCH;
                    snprintf(out->label, sizeof(out->label), "Check Locker [Y]");
                    snprintf(out->detail, sizeof(out->detail), "Both clues match F%u / R%u. Recover the original dispatch.",
                             fl, (unsigned)goal + 1u);
                    return true;
                }
                int ex = next_exit_toward_room(w, goal);
                if (ex >= 0) {
                    out->kind = DS_NEXT_EXIT;
                    out->param0 = (uint8_t)ex;
                    snprintf(out->label, sizeof(out->label), "Go to F%u / R%u", fl, (unsigned)w->exits[ex].to_space + 1u);
                    snprintf(out->detail, sizeof(out->detail), "Both clues point to the locker in F%u / R%u.",
                             fl, (unsigned)goal + 1u);
                    return true;
                }
            }
        } else if (lead.state == DS_DISPATCH_FOUND) {
            out->target_room = 0u;
            if (cur == 0u) {
                out->kind = DS_NEXT_DISPATCH_ACT;
                out->param0 = (uint8_t)DS_DISPATCH_PUBLISH;
                snprintf(out->label, sizeof(out->label), "Publish [Y] or Sell [U]");
                snprintf(out->detail, sizeof(out->detail), "Settle the dispatch at F%u / R1 to log an astrometric bearing.", fl);
                return true;
            }
            int ex = next_exit_toward_room(w, 0u);
            if (ex >= 0) {
                out->kind = DS_NEXT_EXIT;
                out->param0 = (uint8_t)ex;
                snprintf(out->label, sizeof(out->label), "Return via F%u / R%u", fl, (unsigned)w->exits[ex].to_space + 1u);
                snprintf(out->detail, sizeof(out->detail), "Carry the recovered dispatch back to F%u / R1.", fl);
                return true;
            }
        }
    }

    /* Priority 4: Low fuel while docked at port */
    if (ds_world_at_port(w) && w->vm.vessel.fuel < w->vm.vessel.fuel_max && w->vm.currency[0] > 0) {
        out->kind = DS_NEXT_REFUEL;
        snprintf(out->label, sizeof(out->label), "Refuel Vessel [F]");
        snprintf(out->detail, sizeof(out->detail), "Top off tanks at %s before departing.", w->space_name);
        return true;
    }

    /* Priority 5: Floor dispatch settled */
    out->kind = DS_NEXT_WORLDS;
    snprintf(out->label, sizeof(out->label), "Chart Next System [F8]");
    snprintf(out->detail, sizeof(out->detail),
             "Floor dispatch settled. Explore another floor or jump systems (%u/%u void bearings).",
             (unsigned)w->void_bearings, (unsigned)DS_VOID_BEARINGS_GOAL);
    return true;
}

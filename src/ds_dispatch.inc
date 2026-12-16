/* A floor's dispatch is reconstructed from its map. Only custody and the
 * final disposition are saved. Read evidence is already in the survey. */
static const struct {
    const char *title, *request, *seal_source, *thread_source, *published, *sold, *contact, *testimony;
} dispatch_stories[] = {
    {"The Uncounted Cargo",
     "Mara the tallykeeper has been blamed for missing medical crates. She hid the original manifest before "
     "the broker could burn it. Compare her two notes to find the locker.",
     "Mara's carbon copy", "A runner's note",
     "The original count clears Mara of theft. She tells the assembly why she signed early. The clinic opens its stores and posts a watch.",
     "The broker buys back the only original. Mara's name stays on the charge sheet and the clinic still owes him for the missing crates.",
     "Mara, the tallykeeper",
     "I stamped the count before the crates came in. The broker said the clinic would lose its credit if I made him wait. "
     "Put that in the record too."},
    {"Names in the Water",
     "Iven, the pump keeper, copied a list of households slated to lose water. He hid it in a dispatch locker. "
     "Find the copy before the official lists are sealed.",
     "The pump keeper's log", "A maintenance docket",
     "The families bring the order to the assembly. Iven gives up his exemption. The blocks keep their water and organize a floor watch.",
     "The water factor buys the order. Iven's own block keeps its exemption. He leaves the pumps before the cuts begin.",
     "Iven, the pump keeper",
     "They put my mother's block on the exempt list. I let myself call that fair. Her tap can take its turn with the others."},
    {"The Quiet Shift",
     "Sella is still waiting for her brother's shift to clock out. A guard hid a signed transfer order. "
     "The locker marks can lead the party to the only copy.",
     "A guard's deposit stub", "The night clerk's note",
     "Sella takes the transfer order to the families of the missing workers. They set out together and leave a watch at the gate.",
     "The contractor buys the order and burns it. Sella keeps setting her brother's bowl out after the shift bell.",
     "Sella, sister of a missing worker",
     "I told him to take the overtime. Rent was due. If you find where they sent him, tell me where. "
     "The other families are waiting on the same bell."}
};

const char *ds_dispatch_seal(unsigned label) { return label & 1 ? "Moon" : "Sun"; }
const char *ds_dispatch_thread(unsigned label) { return label & 2 ? "Copper" : "Blue"; }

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
    lead->title = dispatch_stories[variant].title;
    lead->request = dispatch_stories[variant].request;
    lead->seal_source = dispatch_stories[variant].seal_source;
    lead->thread_source = dispatch_stories[variant].thread_source;
    lead->published = dispatch_stories[variant].published;
    lead->sold = dispatch_stories[variant].sold;
    lead->contact = dispatch_stories[variant].contact;
    lead->target = (uint8_t)((seed >> 2) & 3);
    lead->seal_room = (uint8_t)((seed >> 4) & 3);
    lead->thread_room = (uint8_t)((lead->seal_room + 1 + (seed >> 6) % 3) & 3);
    lead->seal_read = (seen & (UINT64_C(1) << lead->rooms[lead->seal_room])) != 0;
    lead->thread_read = (seen & (UINT64_C(1) << lead->rooms[lead->thread_room])) != 0;
    lead->state = dispatch_state(w, site, level);
    if (lead->state != DS_DISPATCH_OPEN) lead->testimony = dispatch_stories[variant].testimony;
    lead->bounty = 55 + 10 * w->cur_site->danger_tier;
    lead->sale = lead->bounty * 4;
    return true;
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
        snprintf(report, cap, "The original dispatch is intact. Bring it to the hub to decide who receives it.");
    } else {
        unsigned coins = next == DS_DISPATCH_SOLD ? lead.sale : lead.bounty;
        int32_t *wallet = &w->vm.currency[0];
        *wallet = *wallet > INT32_MAX - (int32_t)coins ? INT32_MAX : *wallet + (int32_t)coins;
        if (next == DS_DISPATCH_PUBLISHED) {
            int supply = w->vm.vessel.supply;
            int max = w->vm.vessel.supply_max;
            int added = max - supply < 4 ? max - supply : 4;
            if (added < 0) added = 0;
            w->vm.vessel.supply += (int16_t)added;
            snprintf(report, cap, "%s  +%u coin, +%d supplies.", lead.published, coins, added);
        } else snprintf(report, cap, "%s  +%u coin.", lead.sold, coins);
    }
    return true;
}

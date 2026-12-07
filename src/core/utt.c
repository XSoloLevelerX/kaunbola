/* Utterance table: ids are single use and expire after 8 s. The agent only
 * ever holds an id; where the voice came from stays inside the authority. */
#include <string.h>

#include "kaunbola/core.h"

uint64_t kb_utt_add(struct kb_utt_table *t, uint64_t id, int origin, int echo, uint64_t now_ns)
{
    int victim = 0;
    for (int i = 0; i < KB_UTT_SLOTS; i++) {
        struct kb_utt *u = &t->slot[i];
        if (!u->id || now_ns - u->created_ns > KB_UTT_TTL_NS) { victim = i; break; }
        if (u->created_ns < t->slot[victim].created_ns) victim = i;   /* else evict oldest */
    }
    struct kb_utt *u = &t->slot[victim];
    memset(u, 0, sizeof *u);
    u->id = id; u->created_ns = now_ns; u->origin = origin; u->echo = echo; u->pending_action = -1;
    return id;
}

struct kb_utt *kb_utt_take(struct kb_utt_table *t, uint64_t id, uint64_t now_ns)
{
    for (int i = 0; id && i < KB_UTT_SLOTS; i++) {
        struct kb_utt *u = &t->slot[i];
        if (u->id != id) continue;
        if (u->used || now_ns - u->created_ns > KB_UTT_TTL_NS) return NULL;
        u->used = 1;
        return u;
    }
    return NULL;
}

struct kb_utt *kb_utt_pending(struct kb_utt_table *t, uint64_t id, uint64_t now_ns)
{
    for (int i = 0; id && i < KB_UTT_SLOTS; i++) {
        struct kb_utt *u = &t->slot[i];
        if (u->id != id || u->pending_action < 0) continue;
        if (now_ns - u->pending_since_ns > KB_CONFIRM_WINDOW_NS) return NULL;
        return u;
    }
    return NULL;
}

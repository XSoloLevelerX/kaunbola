/* C port of host/kaunbola/policy.py. The authority resource manager calls
 * kb_decide(); the rules must stay identical to the Python. */
#include <stdio.h>
#include <string.h>

#include "kaunbola/core.h"

#define SEAT(o) (1u << (o))
#define ALL_SEATS (SEAT(VA_O_DRIVER) | SEAT(VA_O_CO_DRIVER) | SEAT(VA_O_REAR_RIGHT) | SEAT(VA_O_REAR_LEFT))

static const struct { const char *name; unsigned seats; int max_speed; int confirm; } ACTIONS[VA_A_COUNT] = {
    [VA_A_OPEN_BOOT]    = {"open_boot", SEAT(VA_O_DRIVER), 0, 0},
    [VA_A_UNLOCK_DOORS] = {"unlock_doors", SEAT(VA_O_DRIVER), 0, 1},
    [VA_A_OPEN_WINDOW]  = {"open_window", ALL_SEATS, 20, 0},
    [VA_A_SET_TEMP]     = {"set_temp", ALL_SEATS, 200, 0},
};
static const char *ORIGIN[VA_O_COUNT] = {"DRIVER", "CO_DRIVER", "REAR_RIGHT", "REAR_LEFT",
                                         "CABIN_SPK", "AMBIGUOUS", "OVERLAP"};
static const char *ECHO[] = {"HUMAN", "UNSURE", "SELF_HEARD"};
static const char *VERDICT[] = {"ALLOW", "ASK_BUTTON", "DENY", "DENY_FAULT", "EXPIRED"};

const char *kb_origin_name(int o) { return (o >= 0 && o < VA_O_COUNT) ? ORIGIN[o] : "?"; }
const char *kb_echo_name(int e) { return (e >= 0 && e <= VA_E_SELF_HEARD) ? ECHO[e] : "?"; }
const char *kb_action_name(int a) { return (a >= 0 && a < VA_A_COUNT) ? ACTIONS[a].name : "?"; }
const char *kb_verdict_name(int v) { return (v >= 0 && v <= VA_V_EXPIRED) ? VERDICT[v] : "?"; }

int kb_action_from_name(const char *s)
{
    for (int a = 0; a < VA_A_COUNT; a++) if (!strcmp(s, ACTIONS[a].name)) return a;
    return -1;
}

void kb_decide(int action, int origin, int echo, int speed_kmh, struct kb_decision *d)
{
    d->reason[0] = 0;
    if (action < 0 || action >= VA_A_COUNT || origin < 0 || origin >= VA_O_COUNT) {
        d->verdict = VA_V_DENY;
        snprintf(d->reason, sizeof d->reason, "bad request");
    } else if (origin == VA_O_CABIN_SPK || echo == VA_E_SELF_HEARD) {
        d->verdict = VA_V_DENY;
        snprintf(d->reason, sizeof d->reason, "car heard its own speakers");
    } else if (speed_kmh < 0) {                      /* vehsim timed out: fail closed */
        d->verdict = VA_V_DENY_FAULT;
        snprintf(d->reason, sizeof d->reason, "speed unknown, failing closed");
    } else if (speed_kmh > ACTIONS[action].max_speed) {
        d->verdict = VA_V_DENY;
        snprintf(d->reason, sizeof d->reason, "not allowed above %d km/h", ACTIONS[action].max_speed);
    } else if (origin == VA_O_AMBIGUOUS || origin == VA_O_OVERLAP || echo == VA_E_UNSURE) {
        d->verdict = VA_V_ASK_BUTTON;
        snprintf(d->reason, sizeof d->reason, "origin %s, echo %s", ORIGIN[origin], kb_echo_name(echo));
    } else if (ACTIONS[action].seats & SEAT(origin)) {
        d->verdict = ACTIONS[action].confirm ? VA_V_ASK_BUTTON : VA_V_ALLOW;
        snprintf(d->reason, sizeof d->reason, ACTIONS[action].confirm ? "high-risk action, wheel confirm"
                 : "%s may %s", ORIGIN[origin], ACTIONS[action].name);
    } else {
        d->verdict = VA_V_DENY;
        snprintf(d->reason, sizeof d->reason, "%s may not %s", ORIGIN[origin], ACTIONS[action].name);
    }
}

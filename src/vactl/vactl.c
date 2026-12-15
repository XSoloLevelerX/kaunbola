/*
 * vactl: the "agent" and the "wheel button" as one command-line tool.
 *
 *   vactl request <utt_id> <action> [arg]   agent asks (needs request_action)
 *   vactl confirm <utt_id>                  wheel button (needs confirm)
 *   vactl stats                             counters (needs read_stats)
 *   vactl forge <origin>                    try to assert an origin (should be refused)
 *
 * Run it under different secpol types to show who may do what.
 */
#include <devctl.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "kaunbola/core.h"

static int usage(void)
{
    fprintf(stderr, "usage: vactl request <utt_id> <action> [arg] | confirm <utt_id> | stats | forge <origin>\n");
    return 2;
}

int main(int argc, char **argv)
{
    if (argc < 2) return usage();
    int fd = open(VA_PATH, O_RDWR);
    if (fd < 0) { perror(VA_PATH); return 1; }
    int r;
    if (!strcmp(argv[1], "request") && argc >= 4) {
        struct va_request q = { .utt_id = strtoull(argv[2], NULL, 16), .action = kb_action_from_name(argv[3]),
                                .arg = argc > 4 ? atoi(argv[4]) : 0 };
        if (q.action < 0) { fprintf(stderr, "unknown action %s\n", argv[3]); return 2; }
        if ((r = devctl(fd, VA_DCMD_REQUEST, &q, sizeof q, NULL)) != EOK) { fprintf(stderr, "refused: %s\n", strerror(r)); return 1; }
        printf("%s: %s (speed %d)\n", kb_verdict_name(q.verdict), q.reason, q.speed_kmh);
        return q.verdict == VA_V_ALLOW ? 0 : 3;
    }
    if (!strcmp(argv[1], "confirm") && argc == 3) {
        struct va_confirm c = { .utt_id = strtoull(argv[2], NULL, 16) };
        if ((r = devctl(fd, VA_DCMD_CONFIRM, &c, sizeof c, NULL)) != EOK) { fprintf(stderr, "refused: %s\n", strerror(r)); return 1; }
        printf("%s\n", kb_verdict_name(c.verdict));
        return c.verdict == VA_V_ALLOW ? 0 : 3;
    }
    if (!strcmp(argv[1], "stats")) {
        struct va_stats s;
        if ((r = devctl(fd, VA_DCMD_GET_STATS, &s, sizeof s, NULL)) != EOK) { fprintf(stderr, "refused: %s\n", strerror(r)); return 1; }
        printf("asserts=%u requests=%u allow=%u ask=%u deny=%u deny_fault=%u expired=%u confirms=%u rejected_sender=%u\n",
               s.asserts, s.requests, s.allow, s.ask, s.deny, s.deny_fault, s.expired, s.confirms, s.rejected_sender);
        return 0;
    }
    if (!strcmp(argv[1], "forge") && argc == 3) {
        struct va_assert a = { .origin = VA_O_DRIVER, .echo = VA_E_HUMAN };
        (void)argv[2];
        r = devctl(fd, VA_DCMD_ASSERT_ORIGIN, &a, sizeof a, NULL);
        printf("forged assert_origin: %s\n", r == EOK ? "ACCEPTED (bad!)" : strerror(r));
        return r == EOK ? 1 : 0;
    }
    return usage();
}

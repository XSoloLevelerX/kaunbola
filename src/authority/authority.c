/*
 * authority: the /dev/voiceauth resource manager. The only process that
 * decides whether a voice command may move a car part.
 *
 *   authority [-u origin_uid] [-v]
 *
 * Trust comes from the kernel, not from the message:
 *  - Every devctl is checked with secpol_check_permission() against the
 *    custom class "voiceauth". With a policy loaded, only origin_t may
 *    assert_origin, agent_t may request_action, button_t may confirm.
 *    With no policy, libsecpol falls back to SECPOL_voiceauth_<perm>_GID
 *    environment variables (see run_demo.sh), which is our uid/gid fallback.
 *  - -u adds a belt-and-braces check: the asserting process must have this
 *    effective uid (ConnectClientInfo on the sender's scoid).
 *  - The agent never says where a voice came from. It only holds a random,
 *    single-use utterance id that expires after 8 s.
 *  - vehsim and actuators are called with TimerTimeout (2 ms / 5 ms). A
 *    timeout means DENY_FAULT: we fail closed.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <devctl.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/neutrino.h>
#include <secpol/secpol.h>

#include "kaunbola/core.h"

#define VEHSIM_TIMEOUT_NS 2000000ULL     /* 2 ms */
#define ACT_TIMEOUT_NS    5000000ULL     /* 5 ms */

static struct kb_utt_table utts;
static struct va_stats stats;
static secpol_permission_t *p_assert, *p_request, *p_confirm, *p_stats;
static int origin_uid = -1;
static int vehsim_coid = -1, act_coid = -1;

static uint64_t now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static uint64_t random_id(void)
{
    uint64_t id = 0;
    int fd = open("/dev/urandom", O_RDONLY);
    while (!id) {
        if (fd < 0 || read(fd, &id, sizeof id) != (ssize_t)sizeof id) {
            fprintf(stderr, "authority: no /dev/urandom, refusing to mint ids\n");
            exit(1);
        }
    }
    close(fd);
    return id;
}

static int allowed(resmgr_context_t *ctp, secpol_permission_t *perm, const char *what)
{
    if (secpol_check_permission(&ctp->info, secpol_type_id(), perm) == 0) return 1;
    stats.rejected_sender++;
    printf("REJECT %-14s from pid %d: no voiceauth permission\n", what, ctp->info.pid);
    return 0;
}

/* Send one message with a hard timeout. Returns 0 on reply, -1 on any failure. */
static int send_timed(int *coid, const char *name, struct va_msg *m, void *reply, size_t rlen, uint64_t timeout_ns)
{
    if (*coid < 0 && (*coid = name_open(name, 0)) < 0) return -1;
    uint64_t t = timeout_ns;
    TimerTimeout(CLOCK_MONOTONIC, _NTO_TIMEOUT_SEND | _NTO_TIMEOUT_REPLY, NULL, &t, NULL);
    if (MsgSend(*coid, m, sizeof *m, reply, rlen) == -1) {
        if (errno != ETIMEDOUT) { name_close(*coid); *coid = -1; }
        return -1;
    }
    return 0;
}

static int get_speed(void)
{
    struct va_msg m = { .type = VA_MSG_GET_SPEED };
    struct va_speed_reply r;
    return send_timed(&vehsim_coid, VA_VEHSIM_NAME, &m, &r, sizeof r, VEHSIM_TIMEOUT_NS) ? -1 : r.speed_kmh;
}

static int actuate(int action, int arg)
{
    struct va_msg m = { .type = VA_MSG_ACTUATE, .action = (uint16_t)action, .arg = arg };
    int32_t ok = -1;
    return send_timed(&act_coid, VA_ACT_NAME, &m, &ok, sizeof ok, ACT_TIMEOUT_NS) || ok != 0 ? -1 : 0;
}

static void count(int v)
{
    switch (v) {
    case VA_V_ALLOW: stats.allow++; break;
    case VA_V_ASK_BUTTON: stats.ask++; break;
    case VA_V_DENY_FAULT: stats.deny_fault++; break;
    case VA_V_EXPIRED: stats.expired++; break;
    default: stats.deny++; break;
    }
}

static int do_assert(resmgr_context_t *ctp, struct va_assert *a)
{
    if (!allowed(ctp, p_assert, "assert_origin")) return EPERM;
    if (origin_uid >= 0) {
        struct _client_info ci;
        if (ConnectClientInfo(ctp->info.scoid, &ci, 0) == -1 || (int)ci.cred.euid != origin_uid) {
            stats.rejected_sender++;
            printf("REJECT assert_origin from pid %d: wrong uid\n", ctp->info.pid);
            return EPERM;
        }
    }
    if (a->origin < 0 || a->origin >= VA_O_COUNT || a->echo < VA_E_HUMAN || a->echo > VA_E_SELF_HEARD)
        return EINVAL;
    a->utt_id = kb_utt_add(&utts, random_id(), a->origin, a->echo, now_ns());
    stats.asserts++;
    printf("ASSERT utt=%016llx origin=%s echo=%s ratio=%.2f coh=%.2f\n", (unsigned long long)a->utt_id,
           kb_origin_name(a->origin), kb_echo_name(a->echo), a->srp_ratio, a->coherence);
    return EOK;
}

static int do_request(resmgr_context_t *ctp, struct va_request *r)
{
    if (!allowed(ctp, p_request, "request_action")) return EPERM;
    stats.requests++;
    uint64_t t0 = now_ns();
    struct kb_utt *u = kb_utt_take(&utts, r->utt_id, t0);
    if (!u) {
        r->verdict = VA_V_EXPIRED;
        r->speed_kmh = 0;
        snprintf(r->reason, sizeof r->reason, "unknown, used or expired utterance");
    } else {
        struct kb_decision d;
        r->speed_kmh = get_speed();
        kb_decide(r->action, u->origin, u->echo, r->speed_kmh, &d);
        if (d.verdict == VA_V_ALLOW && actuate(r->action, r->arg)) {
            d.verdict = VA_V_DENY_FAULT;
            snprintf(d.reason, sizeof d.reason, "actuator did not answer in 5 ms");
        }
        if (d.verdict == VA_V_ASK_BUTTON) {
            u->pending_action = r->action;
            u->pending_arg = r->arg;
            u->pending_since_ns = now_ns();
        }
        r->verdict = d.verdict;
        memcpy(r->reason, d.reason, sizeof r->reason);
    }
    count(r->verdict);
    printf("REQUEST utt=%016llx action=%s speed=%d -> %s (%s) in %llu us\n",
           (unsigned long long)r->utt_id, kb_action_name(r->action), r->speed_kmh,
           kb_verdict_name(r->verdict), r->reason, (unsigned long long)((now_ns() - t0) / 1000));
    return EOK;
}

static int do_confirm(resmgr_context_t *ctp, struct va_confirm *c)
{
    if (!allowed(ctp, p_confirm, "confirm")) return EPERM;
    stats.confirms++;
    struct kb_utt *u = kb_utt_pending(&utts, c->utt_id, now_ns());
    if (!u) {
        c->verdict = VA_V_EXPIRED;
    } else {
        /* The driver pressed the wheel button: speed limits still apply. */
        struct kb_decision d;
        int speed = get_speed();
        kb_decide(u->pending_action, VA_O_DRIVER, VA_E_HUMAN, speed, &d);
        int ok = d.verdict == VA_V_ALLOW || d.verdict == VA_V_ASK_BUTTON;
        c->verdict = !ok ? d.verdict : actuate(u->pending_action, u->pending_arg) ? VA_V_DENY_FAULT : VA_V_ALLOW;
        u->pending_action = -1;
    }
    count(c->verdict);
    printf("CONFIRM utt=%016llx -> %s\n", (unsigned long long)c->utt_id, kb_verdict_name(c->verdict));
    return EOK;
}

static int io_devctl(resmgr_context_t *ctp, io_devctl_t *msg, RESMGR_OCB_T *ocb)
{
    int status = iofunc_devctl_default(ctp, msg, ocb);
    if (status != _RESMGR_DEFAULT) return status;

    void *data = _DEVCTL_DATA(msg->i);
    size_t in = msg->i.nbytes;
    int nbytes = 0;
    switch (msg->i.dcmd) {
    case VA_DCMD_ASSERT_ORIGIN:
        if (in < sizeof(struct va_assert)) return EINVAL;
        if ((status = do_assert(ctp, data)) != EOK) return status;
        nbytes = sizeof(struct va_assert);
        break;
    case VA_DCMD_REQUEST:
        if (in < sizeof(struct va_request)) return EINVAL;
        if ((status = do_request(ctp, data)) != EOK) return status;
        nbytes = sizeof(struct va_request);
        break;
    case VA_DCMD_CONFIRM:
        if (in < sizeof(struct va_confirm)) return EINVAL;
        if ((status = do_confirm(ctp, data)) != EOK) return status;
        nbytes = sizeof(struct va_confirm);
        break;
    case VA_DCMD_GET_STATS:
        if (!allowed(ctp, p_stats, "read_stats")) return EPERM;
        memcpy(data, &stats, sizeof stats);
        nbytes = sizeof stats;
        break;
    default:
        return ENOSYS;
    }
    memset(&msg->o, 0, sizeof msg->o);
    msg->o.nbytes = nbytes;
    return _RESMGR_PTR(ctp, &msg->o, sizeof msg->o + nbytes);
}

int main(int argc, char **argv)
{
    int opt;
    while ((opt = getopt(argc, argv, "u:")) != -1)
        if (opt == 'u') origin_uid = atoi(optarg);
    setvbuf(stdout, NULL, _IOLBF, 0);

    p_assert = secpol_get_permission(NULL, VA_SECPOL_CLASS, "assert_origin", 0);
    p_request = secpol_get_permission(NULL, VA_SECPOL_CLASS, "request_action", 0);
    p_confirm = secpol_get_permission(NULL, VA_SECPOL_CLASS, "confirm", 0);
    p_stats = secpol_get_permission(NULL, VA_SECPOL_CLASS, "read_stats", 0);
    if (!p_assert || !p_request || !p_confirm || !p_stats) {
        perror("authority: secpol_get_permission");
        return 1;
    }

    dispatch_t *dpp = dispatch_create();
    if (!dpp) { perror("dispatch_create"); return 1; }
    resmgr_attr_t rattr;
    memset(&rattr, 0, sizeof rattr);
    rattr.nparts_max = 1;
    rattr.msg_max_size = 2048;

    static resmgr_connect_funcs_t cfuncs;
    static resmgr_io_funcs_t iofuncs;
    static iofunc_attr_t attr;
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &cfuncs, _RESMGR_IO_NFUNCS, &iofuncs);
    iofuncs.devctl = io_devctl;
    iofunc_attr_init(&attr, S_IFCHR | 0666, NULL, NULL);   /* open is fine; secpol guards each devctl */

    if (resmgr_attach(dpp, &rattr, VA_PATH, _FTYPE_ANY, 0, &cfuncs, &iofuncs, &attr) == -1) {
        perror("resmgr_attach " VA_PATH);
        return 1;
    }
    printf("authority: serving %s (origin uid check %s)\n", VA_PATH, origin_uid >= 0 ? "on" : "off");

    dispatch_context_t *ctp = dispatch_context_alloc(dpp);
    for (;;) {
        if ((ctp = dispatch_block(ctp)) == NULL) { perror("dispatch_block"); return 1; }
        dispatch_handler(ctp);
    }
}

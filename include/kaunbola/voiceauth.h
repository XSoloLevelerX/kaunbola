/*
 * /dev/voiceauth protocol: shared by the authority resource manager and its
 * clients (origin, vactl). Plain structs, so the header also builds on the host.
 *
 *   VA_ASSERT_ORIGIN  origin process only (secpol: voiceauth.assert_origin)
 *   VA_REQUEST        agent asks for an action on an utterance id
 *   VA_CONFIRM        steering-wheel button confirms a pending request
 *   VA_GET_STATS      counters, for the dashboard
 */
#ifndef KAUNBOLA_VOICEAUTH_H
#define KAUNBOLA_VOICEAUTH_H

#include <stdint.h>

#define VA_PATH          "/dev/voiceauth"
#define VA_VEHSIM_NAME   "kaunbola_vehsim"
#define VA_ACT_NAME      "kaunbola_act"
#define VA_SECPOL_CLASS  "voiceauth"

#define VA_LABEL_LEN 24

/* Origin labels the DSP can assert. */
enum va_origin {
    VA_O_DRIVER = 0, VA_O_CO_DRIVER, VA_O_REAR_RIGHT, VA_O_REAR_LEFT,
    VA_O_CABIN_SPK, VA_O_AMBIGUOUS, VA_O_OVERLAP, VA_O_COUNT
};

enum va_echo { VA_E_HUMAN = 0, VA_E_UNSURE, VA_E_SELF_HEARD };

enum va_action { VA_A_OPEN_BOOT = 0, VA_A_UNLOCK_DOORS, VA_A_OPEN_WINDOW, VA_A_SET_TEMP, VA_A_COUNT };

enum va_verdict { VA_V_ALLOW = 0, VA_V_ASK_BUTTON, VA_V_DENY, VA_V_DENY_FAULT, VA_V_EXPIRED };

struct va_assert {          /* in: origin result. out: utt_id */
    int32_t  origin;        /* enum va_origin */
    int32_t  echo;          /* enum va_echo */
    float    srp_ratio;
    float    coherence;
    uint64_t utt_id;        /* filled by authority */
};

struct va_request {         /* in: utt_id + action. out: verdict */
    uint64_t utt_id;
    int32_t  action;        /* enum va_action */
    int32_t  arg;
    int32_t  verdict;       /* filled by authority, enum va_verdict */
    int32_t  speed_kmh;     /* speed the decision used (-1 = vehsim timed out) */
    char     reason[64];
};

struct va_confirm {
    uint64_t utt_id;
    int32_t  verdict;       /* filled by authority */
};

struct va_stats {
    uint32_t asserts, requests, allow, ask, deny, deny_fault, expired, confirms, rejected_sender;
};

/* Messages to vehsim and actuators over name_attach channels. */
#define VA_MSG_GET_SPEED 0x4b01
#define VA_MSG_ACTUATE   0x4b02
struct va_msg { uint16_t type; uint16_t action; int32_t arg; };
struct va_speed_reply { int32_t speed_kmh; };

#ifdef __QNX__
#include <devctl.h>
#define VA_DCMD_ASSERT_ORIGIN __DIOTF(_DCMD_MISC, 0x4b1, struct va_assert)
#define VA_DCMD_REQUEST       __DIOTF(_DCMD_MISC, 0x4b2, struct va_request)
#define VA_DCMD_CONFIRM       __DIOTF(_DCMD_MISC, 0x4b3, struct va_confirm)
#define VA_DCMD_GET_STATS     __DIOF(_DCMD_MISC, 0x4b4, struct va_stats)
#endif

#endif

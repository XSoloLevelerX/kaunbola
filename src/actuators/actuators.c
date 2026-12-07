/*
 * actuators: the boot, door and window motors (simulated: they print).
 * Only the authority should hold a channel to this server; with a policy
 * loaded, secpol limits who may connect to it [see policy/kaunbola.pol].
 */
#include <errno.h>
#include <stdio.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>

#include "kaunbola/core.h"

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    name_attach_t *att = name_attach(NULL, VA_ACT_NAME, 0);
    if (!att) { perror("name_attach"); return 1; }
    printf("actuators: ready\n");

    union { struct _pulse pulse; uint16_t type; struct va_msg va; } msg;
    for (;;) {
        int rcvid = MsgReceive(att->chid, &msg, sizeof msg, NULL);
        if (rcvid == -1) continue;
        if (rcvid == 0) {
            if (msg.pulse.code == _PULSE_CODE_DISCONNECT) ConnectDetach(msg.pulse.scoid);
            continue;
        }
        if (msg.type == _IO_CONNECT) { MsgReply(rcvid, EOK, NULL, 0); continue; }
        if (msg.type > _IO_BASE && msg.type <= _IO_MAX) { MsgError(rcvid, ENOSYS); continue; }
        if (msg.type != VA_MSG_ACTUATE || msg.va.action >= VA_A_COUNT) { MsgError(rcvid, EINVAL); continue; }
        printf("ACTUATE %s arg=%d\n", kb_action_name(msg.va.action), msg.va.arg);
        int32_t ok = 0;
        MsgReply(rcvid, EOK, &ok, sizeof ok);
    }
}

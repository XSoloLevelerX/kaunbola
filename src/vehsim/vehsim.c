/*
 * vehsim: answers "what is the speed?" over a named channel.
 *
 *   vehsim [-s speed_kmh] [-d reply_delay_ms]
 *
 * Type a number + Enter on stdin to change the speed while it runs.
 * -d makes every reply late, to show the authority failing closed (its
 * TimerTimeout is 2 ms). `slay -s STOP vehsim` shows the same thing.
 */
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>

#include "kaunbola/voiceauth.h"

static volatile int speed_kmh;

static void *read_stdin(void *arg)
{
    (void)arg;
    char line[32];
    while (fgets(line, sizeof line, stdin)) {
        speed_kmh = atoi(line);
        printf("vehsim: speed now %d km/h\n", speed_kmh);
    }
    return NULL;
}

int main(int argc, char **argv)
{
    int opt, delay_ms = 0;
    while ((opt = getopt(argc, argv, "s:d:")) != -1) {
        if (opt == 's') speed_kmh = atoi(optarg);
        if (opt == 'd') delay_ms = atoi(optarg);
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    name_attach_t *att = name_attach(NULL, VA_VEHSIM_NAME, 0);
    if (!att) { perror("name_attach"); return 1; }
    pthread_t th;
    pthread_create(&th, NULL, read_stdin, NULL);
    printf("vehsim: speed %d km/h, reply delay %d ms\n", speed_kmh, delay_ms);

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
        if (msg.type != VA_MSG_GET_SPEED) { MsgError(rcvid, EINVAL); continue; }
        if (delay_ms) usleep((useconds_t)delay_ms * 1000);
        struct va_speed_reply r = { .speed_kmh = speed_kmh };
        MsgReply(rcvid, EOK, &r, sizeof r);
    }
}

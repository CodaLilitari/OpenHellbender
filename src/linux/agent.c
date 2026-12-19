/* Local replay control. No listener, guest pointers or user-supplied commands. */
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>

#include "win32hle.h"
#include "agent.h"

static int channel = -1;
static uint64_t until_us, until_frame;
static uint32_t held;
static uint64_t spans[2]; /* native, lifted, including fallbacks */
/* left, right, up, down, accelerate, decelerate, fire, enter, escape */
static const uint8_t keys[] = {0x25, 0x27, 0x26, 0x28, 'X', 'Z', 0x20, 0x0d, 0x1b};

int agent_open(const char *value) {
    char *end;
    long fd = strtol(value, &end, 10);
    struct sockaddr_storage peer;
    socklen_t length = sizeof peer;
    int type;
    socklen_t size = sizeof type;
    if (channel != -1 || *end || fd < 3 || fd > INT_MAX ||
        getpeername((int)fd, (struct sockaddr *)&peer, &length) || peer.ss_family != AF_UNIX ||
        getsockopt((int)fd, SOL_SOCKET, SO_TYPE, &type, &size) || type != SOCK_STREAM) return 0;
    channel = (int)fd;
    return 1;
}

int agent_active(void) { return channel >= 0; }

void agent_record_span(int lifted) {
    if (channel >= 0) ++spans[lifted != 0];
}

int agent_write(const void *data, unsigned size) {
    const uint8_t *p = data;
    while (size) {
        ssize_t n = send(channel, p, size, MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return 0;
        p += n;
        size -= (unsigned)n;
    }
    return 1;
}

/* Fixed-size little endian messages on the Linux i386 host. A closed
 * controller ends this private replay. A partial command is an error. */
static int receive(uint32_t request[3]) {
    unsigned done = 0;
    while (done < 12) {
        ssize_t n = recv(channel, (uint8_t *)request + done, 12 - done, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return !done && !n ? 0 : -1;
        done += (unsigned)n;
    }
    return 1;
}

void agent_tick(uint64_t us, uint64_t frames, uint64_t (*picture_hash)(void),
                uint64_t (*data_hash)(void), void (*key)(uint32_t, int)) {
    if (us < until_us && (!until_frame || frames < until_frame)) return;
    uint64_t state[] = {
        1, us, frames, picture_hash(), data_hash(), held, MEM32(0x611C18u),
        MEM32(0x50CC58u), MEM32(0x50CC5Cu), MEM32(0x5112E8u),
        MEM32(0x64FD20u), MEM32(0x6670F4u)
    };
    if (!agent_write(state, sizeof state)) { hle_exit(1); return; }
    for (;;) {
        uint32_t request[3];
        int rc = receive(request);
        if (rc <= 0) { hle_exit(rc < 0); return; }
        uint32_t ms = request[0], count = request[1], mask = request[2];
        if (!ms && !count && mask <= 1) {
            if (!agent_image((int)mask)) { hle_exit(1); return; }
            continue;
        }
        if (!ms && !count && mask == 2) {
            if (!agent_write(spans, sizeof spans)) { hle_exit(1); return; }
            continue;
        }
        if (ms == 0 || ms > 10000 || count > 1000 || mask >= (1u << sizeof keys)) {
            fprintf(stderr, "[agent] invalid step\n");
            hle_exit(1);
            return;
        }
        /* Release before pressing. Repeated holds never send a second
         * key-down, even for a sequence of single-frame steps. */
        for (unsigned i = 0; i < sizeof keys; ++i)
            if ((held & ~mask) & (1u << i)) key(keys[i], 0);
        for (unsigned i = 0; i < sizeof keys; ++i)
            if ((mask & ~held) & (1u << i)) key(keys[i], 1);
        held = mask;
        until_us = us + (uint64_t)ms * 1000;
        until_frame = count ? frames + count : 0;
        return;
    }
}

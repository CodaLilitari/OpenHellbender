#ifndef OHB_AGENT_H
#define OHB_AGENT_H
#include <stdint.h>

/* Internal protocol for tools/ohb_agent.py. Only the main game thread
 * touches the socket, at a replay clock boundary. */
int agent_open(const char *value);
int agent_active(void);
void agent_record_span(int lifted);
void agent_tick(uint64_t us, uint64_t frames, uint64_t (*picture_hash)(void),
                uint64_t (*data_hash)(void), void (*key)(uint32_t, int));
int agent_image(int enhanced);
int agent_write(const void *data, unsigned size);
#endif

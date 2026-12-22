/*
 * agent.h - the game played from another program, step by step (agent.c).
 */
#ifndef OHB_AGENT_H
#define OHB_AGENT_H
#include <stdint.h>

int  agent_open(void);                             /* --agent: take standard input and output; 0 if they are a person's */
int  agent_active(void);
/* The clock has moved (replay.c). Once the step is over the game waits here. */
void agent_tick(uint64_t us, uint64_t frames, uint64_t (*picture_hash)(void),
                uint64_t (*data_hash)(void), void (*key)(uint32_t, int));
int  agent_stick(float *x, float *y, uint32_t *buttons);   /* pad.c: x right, y nose up, -1..1; 1 while an agent flies */
void agent_record_span(int lifted);

/* The picture an agent asks for: enhanced, or the game's own; a part of it
 * (w or h 0: from x, y to its edge), made smaller to out_w (0: as it is). */
typedef struct { uint32_t enhanced, x, y, w, h, out_w; } agent_picture_t;
const char *agent_picture(const agent_picture_t *ask);     /* main.c: sends it; NULL, or why it cannot */
int  agent_menu_bar(int *height);                          /* main.c: 1 when dialogs or the menu bar are in its picture */
void agent_send(uint32_t refused, uint32_t size);          /* an answer's head; agent_write follows with size bytes */
int  agent_write(const void *data, unsigned size);
#endif

/* d3d_log.h - --d3d-log FILE: the Direct3D renderer's batches (d3d_log.c). */
#ifndef OHB_D3D_LOG_H
#define OHB_D3D_LOG_H

int  d3d_log_arg(int argc, char **argv, int *i);   /* 1: argv[*i] was ours (and its argument) */
void d3d_log_start(void);                          /* before the game runs */
void d3d_log_frame(void);                          /* a Flip: the next frame */
void d3d_log_close(void);                          /* the summary, at the end */

#endif

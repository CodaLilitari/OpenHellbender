/* d3d_record.h - --d3d-record F FILE: chosen frames' Direct3D batches,
 * recorded for drawing elsewhere (d3d_record.c). */
#ifndef OHB_D3D_RECORD_H
#define OHB_D3D_RECORD_H

int  d3d_record_arg(int argc, char **argv, int *i);   /* 1: argv[*i] was ours (and its arguments) */
void d3d_record_start(void);                          /* after d3d_log_start: the hooks chain */
void d3d_record_frame(void);                          /* a Flip: the next frame */
void d3d_record_close(void);                          /* footers, at the end */

#endif

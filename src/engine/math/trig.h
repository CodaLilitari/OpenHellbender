/*
 * The FPU instructions the game takes its angles from (fsin, fcos, fpatan),
 * the same to the last bit with every compiler, C library and processor.
 *
 * A C library's sin and cos are its own: glibc's and Microsoft's part in the
 * last bits, and the game cuts angles to whole steps, so one bit can turn a
 * ship by a step. The same script then flew another flight on Windows than
 * on Linux, and two players' games would drift apart.
 *
 * The lifted code is compiled with this header in front (CMakeLists.txt).
 */
#ifndef OHB_TRIG_H
#define OHB_TRIG_H
#include <math.h>

double ohb_fsin(double x);
double ohb_fcos(double x);
double ohb_fpatan(double y, double x);   /* the angle of (x, y), as atan2 */

#ifdef OHB_TRIG_LIFTED
#define sin   ohb_fsin
#define cos   ohb_fcos
#define atan2 ohb_fpatan
#endif
#endif

#ifndef NT3DS_CPP_H
#define NT3DS_CPP_H

#include <3ds.h>
#include <stdbool.h>

/* Circle Pad Pro of the Old 3DS, over the ir:USER service (protocol: 3dbrew "Circle Pad Pro"). */
bool nt3ds_cpp_start(void);              /* starts the thread that looks for the accessory */
void nt3ds_cpp_stop(void);
/* The infrared module crashes if it keeps our shared memory across sleep or the HOME menu:
   release it before (suspend) and reconnect after (resume). Call both from the APT hook. */
void nt3ds_cpp_suspend(void);
void nt3ds_cpp_resume(void);
bool nt3ds_cpp_connected(void);
/* "stage-error E.. B.. M.. C..": stage 1 service, 2 shared memory, 3 initialise, 4 searching, 5 calibration,
   6 reading; connection events, good packets, damaged packets, factory calibration read. */
void nt3ds_cpp_status(char *out, size_t size);
/* Latest sample: stick in the range of hidCircleRead and KEY_R / KEY_ZL / KEY_ZR. Zeros when absent. */
void nt3ds_cpp_read(circlePosition *stick, u32 *keys);
void nt3ds_cpp_calibration_applet(void); /* the system's calibration screen */

#endif

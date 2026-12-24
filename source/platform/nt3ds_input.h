#ifndef NT3DS_INPUT_H
#define NT3DS_INPUT_H

#include <3ds.h>
#include <stdbool.h>

/* Llamar justo después de gfxInitDefault(). */
void nt3ds_input_init(void);
/* Llamar antes de gfxExit(). */
void nt3ds_input_exit(void);

bool   nt3ds_input_ir_ok(void);      /* true si irrstInit() funcionó */
Result nt3ds_input_ir_result(void);
bool   nt3ds_input_is_new3ds(void);  /* false: the second stick is the Circle Pad Pro */  /* código crudo de irrstInit() para el log */

/* Una llamada por frame. Combina HID + IR (Circle Pad Pro / C-Stick / ZL / ZR). */
void nt3ds_input_poll(u32 *down, u32 *held,
                      circlePosition *circle, circlePosition *cstick,
                      touchPosition *touch);

#endif
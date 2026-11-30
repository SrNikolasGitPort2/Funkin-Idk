#ifndef FNF_PS2_CONTROLLER_H
#define FNF_PS2_CONTROLLER_H

#include <stdint.h>

#define FNF_PAD_UP      0x0010
#define FNF_PAD_DOWN    0x0040
#define FNF_PAD_LEFT    0x0080
#define FNF_PAD_RIGHT   0x0020
#define FNF_PAD_CROSS   0x4000
#define FNF_PAD_CIRCLE  0x2000
#define FNF_PAD_START   0x0008
#define FNF_PAD_SELECT  0x0001

int fnf_pad_init(void);
uint16_t fnf_pad_poll(void);
uint8_t fnf_pad_get_held_lanes(void);
int fnf_pad_is_ready(void);

#endif

/*
 * DualShock 2 input adapter using the PS2SDK libpad API.
 * Port 0 / slot 0 is the primary controller.
 */
#include "controller.h"

#include <libpad.h>
#include <loadfile.h>

static unsigned char pad_dma_buffer[256] __attribute__((aligned(64)));
static struct padButtonStatus pad_status;
static uint16_t previous_buttons;
static int pad_ready;

int fnf_pad_init(void)
{
    pad_ready = 0;
    previous_buttons = 0;

    /* Load the ROM pad drivers before binding libpad RPC endpoints. */
    if (SifSearchModuleByName("sio2man") < 0 &&
        SifLoadModule("rom0:SIO2MAN", 0, NULL) < 0) return 0;
    if (SifSearchModuleByName("padman") < 0 &&
        SifLoadModule("rom0:PADMAN", 0, NULL) < 0) return 0;
    if (padInit(0) <= 0) return 0;
    if (!padPortOpen(0, 0, pad_dma_buffer)) return 0;

    pad_ready = 1;
    return 1;
}

uint16_t fnf_pad_poll(void)
{
    uint16_t current_buttons;
    uint16_t newly_pressed;

    if (!pad_ready) return 0;
    if (padGetState(0, 0) != PAD_STATE_STABLE) return 0;
    if (padRead(0, 0, &pad_status) == 0) return 0;

    /* libpad reports buttons active-low; invert to get pressed bits. */
    current_buttons = (uint16_t)(pad_status.btns ^ 0xFFFF);
    newly_pressed = (uint16_t)(current_buttons & (uint16_t)~previous_buttons);
    previous_buttons = current_buttons;

    return newly_pressed;
}

int fnf_pad_is_ready(void)
{
    return pad_ready;
}

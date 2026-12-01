#ifndef FNF_PS2_FILESYSTEM_H
#define FNF_PS2_FILESYSTEM_H

/*
 * Initializes fileXio and, when appropriate, the USB mass-storage filesystem
 * (mass:). boot_path is argv[0] (may be NULL). When the ELF was started from a
 * disc image (cdrom0:, e.g. through Open PS2 Loader) the USB stack is NOT
 * touched: OPL is already reading the ISO through it, and reloading usbd/
 * usbhdfsd would cut off the disc and freeze the game on a black screen.
 */
int fnf_filesystem_init(const char *boot_path);

/* Non-zero when the ELF was launched from a disc image (cdrom0:/OPL). */
int fnf_filesystem_booted_from_disc(void);

#endif

/*
 * Filesystem bring-up for USB mass storage and fileXio-backed stdio.
 * PCSX2 may also use a host: or cdrom0: path when its matching device is
 * provided by the launcher/emulator.
 */
#include "filesystem.h"

#ifndef NEWLIB_PORT_AWARE
#define NEWLIB_PORT_AWARE
#endif
#include <fileXio_rpc.h>
#include <loadfile.h>
#include <sbv_patches.h>
#include <stdint.h>
#include <string.h>

extern unsigned char _binary_build_iomanX_irx_start[] __attribute__((aligned(64)));
extern unsigned char _binary_build_iomanX_irx_end[];
extern unsigned char _binary_build_fileXio_irx_start[] __attribute__((aligned(64)));
extern unsigned char _binary_build_fileXio_irx_end[];
extern unsigned char _binary_build_usbd_irx_start[] __attribute__((aligned(64)));
extern unsigned char _binary_build_usbd_irx_end[];
extern unsigned char _binary_build_usbhdfsd_irx_start[] __attribute__((aligned(64)));
extern unsigned char _binary_build_usbhdfsd_irx_end[];
extern unsigned char _binary_build_bdm_irx_start[] __attribute__((aligned(64)));
extern unsigned char _binary_build_bdm_irx_end[];
extern unsigned char _binary_build_usbmass_bd_irx_start[] __attribute__((aligned(64)));
extern unsigned char _binary_build_usbmass_bd_irx_end[];
extern unsigned char _binary_build_bdmfs_fatfs_irx_start[] __attribute__((aligned(64)));
extern unsigned char _binary_build_bdmfs_fatfs_irx_end[];

static int booted_from_disc;

static int starts_with_nocase(const char *text, const char *prefix)
{
    while (*prefix != '\0') {
        char a = *text++;
        char b = *prefix++;
        if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
        if (a != b) return 0;
    }
    return 1;
}

static int load_module_if_missing(
    const char *module_name,
    unsigned char *start,
    unsigned char *end
)
{
    int module_result = 0;
    int module_id;

    if (SifSearchModuleByName(module_name) >= 0) return 1;

    module_id = SifExecModuleBuffer(
        start,
        (uint32_t)(end - start),
        0,
        NULL,
        &module_result
    );

    return module_id >= 0 && module_result >= 0;
}

/* True when some USB mass-storage stack is already running on the IOP. */
static int usb_stack_already_loaded(void)
{
    static const char *const names[] = {
        "USB_driver", "usbd", "usbhdfsd", "usbmass_bd", "bdm", "bdmfs_fatfs"
    };
    size_t i;
    for (i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
        if (SifSearchModuleByName(names[i]) >= 0) return 1;
    }
    return 0;
}

int fnf_filesystem_booted_from_disc(void)
{
    return booted_from_disc;
}

int fnf_filesystem_init(const char *boot_path)
{
    booted_from_disc = boot_path != NULL &&
        (starts_with_nocase(boot_path, "cdrom") ||
         starts_with_nocase(boot_path, "host"));

    sbv_patch_enable_lmb();

    if (!load_module_if_missing(
        "IOX/File_Manager",
        _binary_build_iomanX_irx_start,
        _binary_build_iomanX_irx_end
    )) return 0;

    if (!load_module_if_missing(
        "IOX/File_Manager_Rpc",
        _binary_build_fileXio_irx_start,
        _binary_build_fileXio_irx_end
    )) return 0;

    if (fileXioInit() != 0) return 0;

    /*
     * Booted from a disc image (OPL/PCSX2): the assets are on cdrom0:. Do not
     * load usbd/usbhdfsd. OPL serves the ISO from USB itself, and a second
     * USB stack resets the bus, so the ISO disappears and boot hangs.
     */
    if (booted_from_disc || usb_stack_already_loaded()) return 1;

    /*
     * Direct USB boot uses the modern BDM stack instead of legacy usbhdfsd.
     * bdmfs_fatfs is built with exFAT support in current PS2SDK releases;
     * it also mounts FAT12/16/32 volumes. OPL/disc boot returns above so
     * its already-running USB stack is never reset.
     */
    if (!load_module_if_missing(
        "USB_driver",
        _binary_build_usbd_irx_start,
        _binary_build_usbd_irx_end
    )) return 0;

    if (!load_module_if_missing(
        "bdm",
        _binary_build_bdm_irx_start,
        _binary_build_bdm_irx_end
    )) return 0;

    if (!load_module_if_missing(
        "usbmass_bd",
        _binary_build_usbmass_bd_irx_start,
        _binary_build_usbmass_bd_irx_end
    )) return 0;

    if (!load_module_if_missing(
        "bdmfs_fatfs",
        _binary_build_bdmfs_fatfs_irx_start,
        _binary_build_bdmfs_fatfs_irx_end
    )) return 0;

    return 1;
}

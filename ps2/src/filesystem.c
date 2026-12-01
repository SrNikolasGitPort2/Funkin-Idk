/*
 * Initialize fileXio-backed stdio without resetting the USB host controller.
 * OPL has already mounted the USB device and exposes the selected ISO as
 * cdrom0:. USB mass-storage drivers are deliberately not reloaded here.
 */
#include "filesystem.h"

#ifndef NEWLIB_PORT_AWARE
#define NEWLIB_PORT_AWARE
#endif
#include <fileXio_rpc.h>
#include <loadfile.h>
#include <sbv_patches.h>
#include <stdint.h>

extern unsigned char _binary_build_iomanX_irx_start[] __attribute__((aligned(64)));
extern unsigned char _binary_build_iomanX_irx_end[];
extern unsigned char _binary_build_fileXio_irx_start[] __attribute__((aligned(64)));
extern unsigned char _binary_build_fileXio_irx_end[];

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

int fnf_filesystem_init(void)
{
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

    return 1;
}

/*
 * Embed IOP IRX modules as opaque data in the EE ELF.
 * Do not convert IRX files into MIPS relocatable objects: IOP and EE use
 * different processor ABIs. This assembly only places their bytes in .rodata.
 */
.section .rodata
.balign 64
.global _binary_build_audsrv_irx_start
_binary_build_audsrv_irx_start:
.incbin "build/audsrv.irx"
.global _binary_build_audsrv_irx_end
_binary_build_audsrv_irx_end:

.balign 64
.global _binary_build_iomanX_irx_start
_binary_build_iomanX_irx_start:
.incbin "build/iomanX.irx"
.global _binary_build_iomanX_irx_end
_binary_build_iomanX_irx_end:

.balign 64
.global _binary_build_fileXio_irx_start
_binary_build_fileXio_irx_start:
.incbin "build/fileXio.irx"
.global _binary_build_fileXio_irx_end
_binary_build_fileXio_irx_end:

.balign 64
.global _binary_build_usbd_irx_start
_binary_build_usbd_irx_start:
.incbin "build/usbd.irx"
.global _binary_build_usbd_irx_end
_binary_build_usbd_irx_end:

.balign 64
.global _binary_build_usbhdfsd_irx_start
_binary_build_usbhdfsd_irx_start:
.incbin "build/usbhdfsd.irx"
.global _binary_build_usbhdfsd_irx_end
_binary_build_usbhdfsd_irx_end:

.balign 64
.global _binary_build_bdm_irx_start
_binary_build_bdm_irx_start:
.incbin "build/bdm.irx"
.global _binary_build_bdm_irx_end
_binary_build_bdm_irx_end:

.balign 64
.global _binary_build_usbmass_bd_irx_start
_binary_build_usbmass_bd_irx_start:
.incbin "build/usbmass_bd.irx"
.global _binary_build_usbmass_bd_irx_end
_binary_build_usbmass_bd_irx_end:

.balign 64
.global _binary_build_bdmfs_fatfs_irx_start
_binary_build_bdmfs_fatfs_irx_start:
.incbin "build/bdmfs_fatfs.irx"
.global _binary_build_bdmfs_fatfs_irx_end
_binary_build_bdmfs_fatfs_irx_end:

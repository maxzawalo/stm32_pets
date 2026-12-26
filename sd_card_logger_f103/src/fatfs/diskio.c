#include "ff.h"
#include "diskio.h"
#include "sd_spi.h"

static DSTATUS stat = STA_NOINIT;

DSTATUS disk_initialize(BYTE pdrv)
{
    if (pdrv != 0) return STA_NOINIT;
    if (sd_init() == 0) {
        stat &= ~STA_NOINIT;
    } else {
        stat = STA_NOINIT;
    }
    return stat;
}

DSTATUS disk_status(BYTE pdrv)
{
    if (pdrv != 0) return STA_NOINIT;
    return stat;
}

DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count)
{
    if (pdrv != 0 || (stat & STA_NOINIT)) return RES_NOTRDY;
    for (UINT i = 0; i < count; i++) {
        if (sd_read_block(buff + i * 512, (uint32_t)(sector + i)) != 0) {
            return RES_ERROR;
        }
    }
    return RES_OK;
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff)
{
    if (pdrv != 0) return RES_PARERR;
    if (cmd == CTRL_SYNC) return RES_OK;
    return RES_PARERR;
}

DRESULT disk_write(BYTE pdrv, const BYTE *buff, LBA_t sector, UINT count)
{
    if (pdrv != 0 || (stat & STA_NOINIT)) return RES_NOTRDY;
    for (UINT i = 0; i < count; i++) {
        if (sd_write_block(buff + i * 512, (uint32_t)(sector + i)) != 0) {
            return RES_ERROR;
        }
    }
    return RES_OK;
}

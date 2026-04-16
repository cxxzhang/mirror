#include "uniremotelite_mirror.h"

#include <string.h>

#pragma warning(disable: 4701 4703 6001 6387)

/*
 * Evidence:
 * - bInitPointer: 0x142A0
 * - vDisablePointer: 0x143F0
 * - SetDrawPointerEnabled: 0x13960
 * - DrvMovePointer: 0x13980
 * - CopyMonoPointerShape: 0x13A10
 * - CopyColorPointerShape: 0x13BD0
 * - bSetHardwarePointerShape: 0x14440
 * - DrvSetPointerShape: 0x14580
 */

static BYTE *UniRemoteLiteMirrorPointerMaskBase(VIDEO_POINTER_ATTRIBUTES *attrs)
{
    return attrs ? attrs->Pixels : NULL;
}

static BYTE *UniRemoteLiteMirrorPointerColorBase(VIDEO_POINTER_ATTRIBUTES *attrs, ULONG width, ULONG height)
{
    BYTE *mask_base;

    mask_base = UniRemoteLiteMirrorPointerMaskBase(attrs);
    if (!mask_base) {
        return NULL;
    }
    return mask_base + (((height * ((width + 7) >> 3)) + 3) & ~3u);
}

/* Initialize pointer capabilities and mirror the capability bits into DEVINFO. */
BOOL bInitPointer(PPDEV ppdev, DEVINFO *pDevInfo)
{
    ULONG pitch;
    ULONG size;

    if (!ppdev) {
        return FALSE;
    }

    ppdev->PointerCapabilities.Flags =
        VIDEO_MODE_ASYNC_POINTER |
        VIDEO_MODE_MONO_POINTER |
        VIDEO_MODE_COLOR_POINTER;
    ppdev->PointerCapabilities.MaxHeight = UNIREMOTELITE_MIRROR_POINTER_DEFAULT_DIMENSION;
    ppdev->pPointerAttributes = NULL;
    ppdev->cjPointerAttributes = 0;
    ppdev->PointerCapabilities.MaxWidth = UNIREMOTELITE_MIRROR_POINTER_DEFAULT_DIMENSION;
    ppdev->PointerCapabilities.HWPtrBitmapStart = 0xFFFFFFFFu;
    ppdev->PointerCapabilities.HWPtrBitmapEnd = 0xFFFFFFFFu;
    ppdev->DrawPointerEnabled = FALSE;

    pDevInfo->flGraphicsCaps |= GCAPS_ASYNCMOVE;
    pDevInfo->flGraphicsCaps2 |= GCAPS2_ALPHACURSOR;

    if (ppdev->PointerCapabilities.Flags & VIDEO_MODE_COLOR_POINTER) {
        pitch = 4 * ppdev->PointerCapabilities.MaxWidth;
    } else {
        pitch = (ppdev->PointerCapabilities.MaxWidth + 7) >> 3;
    }

    size = (2 * ppdev->PointerCapabilities.MaxHeight * pitch) + sizeof(VIDEO_POINTER_ATTRIBUTES);
    ppdev->cjPointerAttributes = size;
    ppdev->pPointerAttributes = (PVIDEO_POINTER_ATTRIBUTES)EngAllocMem(0, size, ALLOC_TAG);
    if (!ppdev->pPointerAttributes) {
        DispDebugPrint(0, "bInitPointer EngAllocMem failed\n");
        return FALSE;
    }

    ppdev->pPointerAttributes->Flags = ppdev->PointerCapabilities.Flags;
    ppdev->pPointerAttributes->Width = ppdev->PointerCapabilities.MaxWidth;
    ppdev->pPointerAttributes->Height = ppdev->PointerCapabilities.MaxHeight;
    ppdev->pPointerAttributes->WidthInBytes = pitch;
    ppdev->pPointerAttributes->Enable = 0;
    ppdev->pPointerAttributes->Column = 0;
    ppdev->pPointerAttributes->Row = 0;
    return TRUE;
}

void vDisablePointer(PPDEV ppdev)
{
    DispDebugPrint(0, "DISP vDisablePointer()\n");
    if (!ppdev) {
        return;
    }
    ppdev->PointerCapabilities.Flags = 0;
    if (ppdev->pPointerAttributes) {
        EngFreeMem(ppdev->pPointerAttributes);
        ppdev->pPointerAttributes = NULL;
    }
}

BOOL SetDrawPointerEnabled(PPDEV ppdev, BOOL enabled)
{
    ppdev->DrawPointerEnabled = enabled;
    return TRUE;
}

void __stdcall DrvMovePointer(SURFOBJ *pso, LONG x, LONG y, RECTL *prcl)
{
    PPDEV ppdev;

    ppdev = (PPDEV)pso->dhpdev;
    DispDebugPrint(2, "DISP DrvMovePointer \n %d,%d", x, y);
    if (ppdev->DrawPointerEnabled) {
        EngMovePointer(pso, x, y, prcl);
    }
}

BOOL CopyMonoPointerShape(PPDEV ppdev, SURFOBJ *psoMask)
{
    VIDEO_POINTER_ATTRIBUTES *attrs;
    ULONG cx;
    ULONG cy;
    ULONG rgb_pitch;
    BYTE *and_mask;
    BYTE *xor_mask;
    BYTE *src;
    size_t row_bytes;
    ULONG y;
    ULONG x;
    BYTE bit;

    attrs = ppdev->pPointerAttributes;
    cx = (ULONG)psoMask->sizlBitmap.cx;
    if (cx > ppdev->PointerCapabilities.MaxWidth) {
        cx = ppdev->PointerCapabilities.MaxWidth;
    }

    cy = (ULONG)psoMask->sizlBitmap.cy / 2;
    if (cy > ppdev->PointerCapabilities.MaxHeight) {
        cy = ppdev->PointerCapabilities.MaxHeight;
    }

    rgb_pitch = 4 * cx;
    attrs->Width = cx;
    attrs->Height = cy;
    attrs->WidthInBytes = rgb_pitch;

    and_mask = UniRemoteLiteMirrorPointerMaskBase(attrs);
    xor_mask = and_mask + (((cy * ((cx + 7) >> 3)) + 3) & ~3u);
    memset(and_mask, 0xFF, cy * ((cx + 7) >> 3));

    DispDebugPrint(1, "DISP bCopyMonoPointer going to copy AND mask\n");
    src = (BYTE *)psoMask->pvScan0;
    row_bytes = (cx + 7) >> 3;
    for (y = 0; y < cy; ++y) {
        memmove(and_mask, src, row_bytes);
        and_mask += row_bytes;
        src += psoMask->lDelta;
    }

    DispDebugPrint(1, "DISP bCopyMonoPointer AND mask copied\n");
    DispDebugPrint(1, "DISP bCopyMonoPointer going to create RGB0 XOR mask\n");

    for (y = 0; y < cy; ++y) {
        bit = 0x80;
        for (x = 0; x < cx; ++x) {
            BYTE mask = bit ? bit : 0x80;
            BYTE on = (BYTE)-(src[x >> 3] & mask);
            ((ULONG *)xor_mask)[x] = on ? 0x00FFFFFF : 0;
            bit = mask >> 1;
            if (!bit) {
                bit = 0x80;
            }
        }
        xor_mask += rgb_pitch;
        src += psoMask->lDelta;
    }

    DispDebugPrint(0, "DISP bCopyMonoPointer created RGB0 XOR mask\n");
    return TRUE;
}

static BOOL UniRemoteLiteMirrorConvertSurfaceToBitmap(SURFOBJ *psoScreen, SURFOBJ *psoColor, XLATEOBJ *pxlo, HBITMAP *out_bitmap, SURFOBJ **out_locked)
{
    HBITMAP bitmap;
    SURFOBJ *locked;
    RECTL dest;
    POINTL src;

    bitmap = EngCreateBitmap(psoColor->sizlBitmap, 0, psoScreen->iBitmapFormat, 1, NULL);
    if (!bitmap) {
        return FALSE;
    }

    locked = EngLockSurface((HSURF)bitmap);
    if (!locked) {
        EngDeleteSurface((HSURF)bitmap);
        return FALSE;
    }

    dest.left = 0;
    dest.top = 0;
    dest.right = psoColor->sizlBitmap.cx;
    dest.bottom = psoColor->sizlBitmap.cy;
    src.x = 0;
    src.y = 0;
    if (!EngCopyBits(locked, psoColor, NULL, pxlo, &dest, &src)) {
        EngUnlockSurface(locked);
        EngDeleteSurface((HSURF)bitmap);
        return FALSE;
    }

    *out_bitmap = bitmap;
    *out_locked = locked;
    return TRUE;
}

BOOL CopyColorPointerShape(
    PPDEV ppdev,
    SURFOBJ *psoScreen,
    SURFOBJ *psoMask,
    SURFOBJ *psoColor,
    XLATEOBJ *pxlo,
    FLONG fl)
{
    VIDEO_POINTER_ATTRIBUTES *attrs;
    ULONG cx;
    ULONG cy;
    ULONG rgb_pitch;
    BYTE *and_mask;
    BYTE *dst32;
    SURFOBJ *source32;
    SURFOBJ *bitmap_surface;
    SURFOBJ *locked_bitmap_surface;
    HBITMAP temp_bitmap;
    HBITMAP temp_32;
    SURFOBJ *locked32;
    ULONG x;
    ULONG y;

    attrs = ppdev->pPointerAttributes;
    cx = (ULONG)psoColor->sizlBitmap.cx;
    cy = (ULONG)psoColor->sizlBitmap.cy;
    if (cx > ppdev->PointerCapabilities.MaxWidth) {
        cx = ppdev->PointerCapabilities.MaxWidth;
    }
    if (cy > ppdev->PointerCapabilities.MaxHeight) {
        cy = ppdev->PointerCapabilities.MaxHeight;
    }

    attrs->Width = cx;
    attrs->Height = cy;
    attrs->WidthInBytes = 4 * cx;
    rgb_pitch = attrs->WidthInBytes;

    and_mask = UniRemoteLiteMirrorPointerMaskBase(attrs);
    dst32 = UniRemoteLiteMirrorPointerColorBase(ppdev->pPointerAttributes, cx, cy);
    memset(and_mask, 0xFF, cy * ((cx + 7) >> 3));

    if (fl & SPS_ALPHA) {
        BYTE *scan = (BYTE *)psoColor->pvScan0;
        ULONG row;

        DispDebugPrint(1, "DISP bCopyColorPointer SPS_ALPHA\n");
        DispDebugPrint(1, "DISP bCopyColorPointer going to emulate AND mask\n");
        for (row = 0; row < cy; ++row) {
            BYTE bit = 0x80;
            for (x = 0; x < cx; ++x) {
                BYTE mask = bit ? bit : 0x80;
                if (scan[x * 4 + 3] > 0x7F) {
                    and_mask[x >> 3] &= (BYTE)~mask;
                }
                bit = mask >> 1;
                if (!bit) {
                    bit = 0x80;
                }
            }
            and_mask += (cx + 7) >> 3;
            scan += psoColor->lDelta;
        }
        DispDebugPrint(1, "DISP bCopyColorPointer AND mask emulated\n");
        source32 = psoColor;
        goto copy_pixels;
    }

    if (!psoMask) {
        return FALSE;
    }

    DispDebugPrint(1, "DISP bCopyColorPointer going to copy AND mask\n");
    {
        BYTE *src = (BYTE *)psoMask->pvScan0;
        size_t row_bytes = (cx + 7) >> 3;
        for (y = 0; y < cy; ++y) {
            memmove(and_mask, src, row_bytes);
            and_mask += row_bytes;
            src += psoMask->lDelta;
        }
    }
    DispDebugPrint(1, "DISP bCopyColorPointer AND mask copied\n");
    DispDebugPrint(1, "DISP bCopyColorPointer psoScreen t = %d, f = %d, psoColor t = %d, f = %d, pxlo = %p, psoColor->lDelta = %d, ->cx = %d\n",
        psoScreen->iType, psoScreen->iBitmapFormat, psoColor->iType, psoColor->iBitmapFormat, pxlo, psoColor->lDelta, psoColor->sizlBitmap.cx);

    source32 = NULL;
    bitmap_surface = NULL;
    locked_bitmap_surface = NULL;
    temp_bitmap = NULL;
    temp_32 = NULL;
    locked32 = NULL;

    if (!psoColor->iType && psoColor->iBitmapFormat == BMF_32BPP) {
        DispDebugPrint(1, "DISP bCopyColorPointer XOR mask already in 32 bpp\n");
        source32 = psoColor;
        goto copy_pixels;
    }

    if ((!pxlo || pxlo->flXlate == XO_TRIVIAL) && !psoColor->iType) {
        DispDebugPrint(1, "DISP bCopyColorPointer XOR mask is already a bitmap\n");
        bitmap_surface = psoColor;
    } else {
        DispDebugPrint(1, "DISP bCopyColorPointer going to convert XOR mask to bitmap\n");
        if (!UniRemoteLiteMirrorConvertSurfaceToBitmap(psoScreen, psoColor, pxlo, &temp_bitmap, &bitmap_surface)) {
            return FALSE;
        }
        locked_bitmap_surface = bitmap_surface;
        DispDebugPrint(1, "DISP bCopyColorPointer XOR mask converted to bitmap\n");
    }

    temp_32 = EngCreateBitmap(psoColor->sizlBitmap, 0, BMF_32BPP, 1, NULL);
    if (!temp_32) {
        if (temp_bitmap) {
            EngUnlockSurface(locked_bitmap_surface);
            EngDeleteSurface((HSURF)temp_bitmap);
        }
        return FALSE;
    }

    locked32 = EngLockSurface((HSURF)temp_32);
    if (!locked32) {
        if (temp_bitmap) {
            EngUnlockSurface(locked_bitmap_surface);
            EngDeleteSurface((HSURF)temp_bitmap);
        }
        EngDeleteSurface((HSURF)temp_32);
        return FALSE;
    }

    switch (bitmap_surface->iBitmapFormat) {
    case BMF_8BPP:
        if (!ppdev->pPal) {
            EngUnlockSurface(locked32);
            EngDeleteSurface((HSURF)temp_32);
            if (temp_bitmap) {
                EngUnlockSurface(locked_bitmap_surface);
                EngDeleteSurface((HSURF)temp_bitmap);
            }
            return FALSE;
        }
        DispDebugPrint(1, "DISP bCopyColorPointer XOR mask conv 8 bpp to 32 bpp palette: %d entries\n", 256);
        for (y = 0; y < (ULONG)psoColor->sizlBitmap.cy; ++y) {
            BYTE *src8 = (BYTE *)bitmap_surface->pvScan0 + y * bitmap_surface->lDelta;
            BYTE *dst = (BYTE *)locked32->pvScan0 + y * locked32->lDelta;
            for (x = 0; x < (ULONG)psoColor->sizlBitmap.cx; ++x) {
                ULONG index = src8[x];
                dst[x * 4 + 0] = ppdev->pPal[index * 4 + 2];
                dst[x * 4 + 1] = ppdev->pPal[index * 4 + 1];
                dst[x * 4 + 2] = ppdev->pPal[index * 4 + 0];
                dst[x * 4 + 3] = 0;
            }
        }
        DispDebugPrint(1, "DISP bCopyColorPointer XOR mask conv 8 bpp to 32 bpp completed\n");
        break;

    case BMF_16BPP:
        DispDebugPrint(1, "DISP bCopyColorPointer XOR mask conv 16 bpp to 32 bpp\n");
        for (y = 0; y < (ULONG)psoColor->sizlBitmap.cy; ++y) {
            uint16_t *src16 = (uint16_t *)((BYTE *)bitmap_surface->pvScan0 + y * bitmap_surface->lDelta);
            BYTE *dst = (BYTE *)locked32->pvScan0 + y * locked32->lDelta;
            for (x = 0; x < (ULONG)psoColor->sizlBitmap.cx; ++x) {
                uint16_t pixel = src16[x];
                dst[x * 4 + 0] = (BYTE)(8 * pixel);
                dst[x * 4 + 1] = (BYTE)((pixel >> 3) & 0xFC);
                dst[x * 4 + 2] = (BYTE)((pixel >> 8) & 0xF8);
                dst[x * 4 + 3] = 0;
            }
        }
        DispDebugPrint(1, "DISP bCopyColorPointer XOR mask conv 16 bpp to 32 bpp completed\n");
        break;

    case BMF_24BPP:
        DispDebugPrint(1, "DISP bCopyColorPointer XOR mask conv 24 bpp to 32 bpp\n");
        for (y = 0; y < (ULONG)psoColor->sizlBitmap.cy; ++y) {
            BYTE *src24 = (BYTE *)bitmap_surface->pvScan0 + y * bitmap_surface->lDelta;
            BYTE *dst = (BYTE *)locked32->pvScan0 + y * locked32->lDelta;
            for (x = 0; x < (ULONG)psoColor->sizlBitmap.cx; ++x) {
                dst[x * 4 + 0] = src24[x * 3 + 0];
                dst[x * 4 + 1] = src24[x * 3 + 1];
                dst[x * 4 + 2] = src24[x * 3 + 2];
                dst[x * 4 + 3] = 0;
            }
        }
        DispDebugPrint(1, "DISP bCopyColorPointer XOR mask conv 24 bpp to 32 bpp completed\n");
        break;

    case BMF_32BPP:
        DispDebugPrint(0, "DISP bCopyColorPointer XOR mask conv 32 bpp to 32 bpp, pso32bpp->cjBits = %d, psoBitmap->cjBits = %d\n",
            locked32->cjBits, bitmap_surface->cjBits);
        memmove(locked32->pvBits, bitmap_surface->pvBits,
            locked32->cjBits < bitmap_surface->cjBits ? locked32->cjBits : bitmap_surface->cjBits);
        DispDebugPrint(1, "DISP bCopyColorPointer XOR mask conv 32 bpp to 32 bpp completed\n");
        break;

    default:
        DispDebugPrint(1, "DISP bCopyColorPointer XOR mask unsupported bpp\n");
        EngUnlockSurface(locked32);
        EngDeleteSurface((HSURF)temp_32);
        if (temp_bitmap) {
            EngUnlockSurface(locked_bitmap_surface);
            EngDeleteSurface((HSURF)temp_bitmap);
        }
        return FALSE;
    }

    source32 = locked32;

copy_pixels:
    if (!source32) {
        return FALSE;
    }

    for (y = 0; y < cy; ++y) {
        memmove(dst32, (BYTE *)source32->pvScan0 + y * source32->lDelta, rgb_pitch);
        dst32 += rgb_pitch;
    }

    if (source32 != psoColor) {
        EngUnlockSurface(source32);
        EngDeleteSurface((HSURF)temp_32);
    }
    if (temp_bitmap && locked_bitmap_surface) {
        EngUnlockSurface(locked_bitmap_surface);
        EngDeleteSurface((HSURF)temp_bitmap);
    }

    return TRUE;
}

BOOL bSetHardwarePointerShape(
    SURFOBJ *pso,
    SURFOBJ *psoMask,
    SURFOBJ *psoColor,
    XLATEOBJ *pxlo,
    LONG x,
    LONG y,
    FLONG fl)
{
    PPDEV ppdev;
    VIDEO_POINTER_ATTRIBUTES *attrs;
    ULONG shape_info;

    (void)y;

    ppdev = (PPDEV )pso->dhpdev;
    attrs = ppdev->pPointerAttributes;

    if (!psoColor) {
        if ((ppdev->PointerCapabilities.Flags & VIDEO_MODE_MONO_POINTER) == 0 ||
            !CopyMonoPointerShape(ppdev, psoMask)) {
            return FALSE;
        }
        attrs->Flags = VIDEO_MODE_MONO_POINTER;
    } else {
        if ((ppdev->PointerCapabilities.Flags & VIDEO_MODE_COLOR_POINTER) == 0 ||
            !CopyColorPointerShape(ppdev, pso, psoMask, psoColor, pxlo, fl)) {
            return FALSE;
        }
        attrs->Flags = VIDEO_MODE_COLOR_POINTER;
    }

    if (x == -1) {
        attrs->Column = -1;
        attrs->Row = -1;
        attrs->Enable = SPS_ACCEPT_SYNCHRONOUS;
    } else {
        attrs->Column = (int16_t)ppdev->ptlHotSpot.x;
        attrs->Row = (int16_t)ppdev->ptlHotSpot.y;
        attrs->Enable = SPS_ACCEPT_SYNCHRONOUS | SPS_CHANGE;
    }

    shape_info = attrs->Enable | (ppdev->ptlHotSpot.y << 24) | ((ppdev->ptlHotSpot.x & 0xFF) << 16);
    if (fl & SPS_ALPHA) {
        shape_info |= SPS_ASYNCCHANGE;
    }
    attrs->Enable = shape_info;

    if (fl & SPS_ANIMATESTART) {
        attrs->Flags |= VIDEO_MODE_ANIMATE_START;
    } else if (fl & SPS_ANIMATEUPDATE) {
        attrs->Flags |= VIDEO_MODE_ANIMATE_UPDATE;
    }

    if (ppdev->fnSignalEvent && ppdev->MappedPointerEvent) {
        ppdev->fnSignalEvent(ppdev->MappedPointerEvent);
    }
    return TRUE;
}

ULONG __stdcall DrvSetPointerShape(
    SURFOBJ *pso,
    SURFOBJ *psoMask,
    SURFOBJ *psoColor,
    XLATEOBJ *pxlo,
    LONG xHot,
    LONG yHot,
    LONG x,
    LONG y,
    RECTL *prcl,
    FLONG fl)
{
    PPDEV ppdev;

    ppdev = (PPDEV )pso->dhpdev;
    if (ppdev->DrawPointerEnabled) {
        return EngSetPointerShape(pso, psoMask, psoColor, pxlo, xHot, yHot, x, y, prcl, fl);
    }

    EngSetPointerShape(pso, NULL, NULL, NULL, 0, 0, 0, 0, NULL, 0);
    DispDebugPrint(1, "DISP bSetHardwarePointerShape SPS_ALPHA = %d\n", fl & SPS_ALPHA);
    if (!ppdev->pPointerAttributes) {
        return 0;
    }

    ppdev->ptlHotSpot.x = xHot;
    ppdev->ptlHotSpot.y = yHot;
    if (bSetHardwarePointerShape(pso, psoMask, psoColor, pxlo, x, y, fl)) {
        ppdev->fHwCursorActive = 1;
        return SPS_ACCEPT_NOEXCLUDE;
    }

    if (ppdev->fHwCursorActive) {
        ppdev->fHwCursorActive = 0;
    }
    return SPS_DECLINE;
}

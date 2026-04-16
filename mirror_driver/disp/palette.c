#include "uniremotelite_mirror.h"

#include <string.h>

/*
 * Evidence:
 * - vDisablePalette:     0x13440
 * - bInitDefaultPalette: 0x134A0
 * - bInit256ColorPalette: 0x137B0
 * - DrvSetPalette:       0x13860
 */

#define NUMPALCOLORS 256

void vDisablePalette(PPDEV ppdev)
{
    DispDebugPrint(0, "DISP vDisablePalette()\n");
    if (!ppdev) {
        return;
    }
    if (ppdev->hpalDefault) {
        EngDeletePalette(ppdev->hpalDefault);
        ppdev->hpalDefault = NULL;
    }
    if (ppdev->pPal) {
        EngFreeMem(ppdev->pPal);
        ppdev->pPal = NULL;
    }
}

/* 中文注释：按当前位宽初始化调色板，并把生成的 HPALETTE 写回对应的 DEVINFO 布局。 */
BOOL bInitDefaultPalette(PPDEV ppdev, DEVINFO *pDevInfo)
{
    HPALETTE hpal;
    BYTE red;
    BYTE green;
    BYTE blue;
    ULONG i;

    if (!ppdev) {
        return FALSE;
    }

    if (ppdev->ulBitCount == 8) {
        ppdev->pPal = (PBYTE)EngAllocMem(0, sizeof(ULONG) * NUMPALCOLORS, ALLOC_TAG);
        if (!ppdev->pPal) {
            DispDebugPrint(0, "DISP bInitDefaultPalette() failed EngAllocMem\n");
            return FALSE;
        }

        red = 0;
        green = 0;
        blue = 0;
        for (i = 0; i < NUMPALCOLORS; ++i) {
            ppdev->pPal[i * 4 + 0] = blue;
            ppdev->pPal[i * 4 + 1] = green;
            ppdev->pPal[i * 4 + 2] = red;
            ppdev->pPal[i * 4 + 3] = 0;
            blue = (BYTE)(blue + 32);
            if (blue == 0xE0) {
                green = (BYTE)(green + 32);
                if (!green) {
                    red = (BYTE)(red + 64);
                }
            }
        }

        ((ULONG *)ppdev->pPal)[0] = 0;
        ((ULONG *)ppdev->pPal)[1] = 128;
        ((ULONG *)ppdev->pPal)[2] = 0x8000;
        ((ULONG *)ppdev->pPal)[3] = 32896;
        ((ULONG *)ppdev->pPal)[4] = 0x800000;
        ((ULONG *)ppdev->pPal)[5] = 8388736;
        ((ULONG *)ppdev->pPal)[6] = 8421376;
        ((ULONG *)ppdev->pPal)[7] = 12632256;
        ((ULONG *)ppdev->pPal)[8] = 12639424;
        ((ULONG *)ppdev->pPal)[9] = 15780518;
        ((ULONG *)ppdev->pPal)[246] = 15793151;
        ((ULONG *)ppdev->pPal)[247] = 10789024;
        ((ULONG *)ppdev->pPal)[248] = 8421504;
        ((ULONG *)ppdev->pPal)[249] = 255;
        ((ULONG *)ppdev->pPal)[250] = 65280;
        ((ULONG *)ppdev->pPal)[251] = 0xFFFF;
        ((ULONG *)ppdev->pPal)[252] = 16711680;
        ((ULONG *)ppdev->pPal)[253] = 16711935;
        ((ULONG *)ppdev->pPal)[254] = 16776960;
        ((ULONG *)ppdev->pPal)[255] = 0xFFFFFF;

        hpal = EngCreatePalette(PAL_INDEXED, NUMPALCOLORS, (ULONG *)ppdev->pPal, 0, 0, 0);
        pDevInfo->hpalDefault = hpal;
        ppdev->hpalDefault = hpal;
        if (!hpal) {
            DispDebugPrint(0, "DISP bInitDefaultPalette failed EngCreatePalette\n");
            EngFreeMem(ppdev->pPal);
            ppdev->pPal = NULL;
            return FALSE;
        }
        DispDebugPrint(0, "DISP bInitDefaultPalette() PAL_INDEXED success\n");
        return TRUE;
    }

    hpal = EngCreatePalette(PAL_BITFIELDS, 0, NULL, ppdev->flRed, ppdev->flGreen, ppdev->flBlue);
    pDevInfo->hpalDefault = hpal;
    ppdev->hpalDefault = hpal;
    if (!hpal) {
        DispDebugPrint(0, "DISP bInitDefaultPalette failed EngCreatePalette\n");
        return FALSE;
    }

    DispDebugPrint(0, "DISP bInitDefaultPalette() PAL_BITFIELDS success\n");
    return TRUE;
}

BOOL bInit256ColorPalette(PPDEV ppdev)
{
    BYTE scratch[NUMPALCOLORS * sizeof(ULONG)];
    BYTE *cursor;
    ULONG remaining;

    if (!ppdev) {
        return FALSE;
    }

    if (ppdev->ulBitCount == 8) {
        cursor = scratch + sizeof(scratch) - 2;
        remaining = NUMPALCOLORS;
        do {
            cursor[1] = 0;
            cursor -= sizeof(ULONG);
        } while (--remaining);
        DispDebugPrint(0, "DISP bInit256ColorPalette() success\n");
    }
    DispDebugPrint(5, "Passed bEnablePalette");
    return TRUE;
}

BOOL __stdcall DrvSetPalette(DHPDEV dhpdev, PALOBJ *ppalo, FLONG fl, ULONG iStart, ULONG cColors)
{
    ULONG colors[259];
    ULONG remaining;
    CHAR *cursor;
    BYTE *zero_alpha;
    PPDEV ppdev;

    (void)fl;
    ppdev = (PPDEV)dhpdev;

    if (PALOBJ_cGetColors(ppalo, iStart, cColors, colors) != cColors) {
        DispDebugPrint(0, "DrvSetPalette failed PALOBJ_cGetColors\n");
        return FALSE;
    }

    remaining = cColors;
    if (ppdev->cPaletteShift) {
        cursor = (CHAR *)&colors[cColors] + 2;
        while (remaining--) {
            *(cursor - 6) = (BYTE)*(cursor - 6) >> ppdev->cPaletteShift;
            *(cursor - 5) = (BYTE)*(cursor - 5) >> ppdev->cPaletteShift;
            *(cursor - 4) = (BYTE)*(cursor - 4) >> ppdev->cPaletteShift;
            cursor[1] = 0;
            cursor -= 4;
        }
    } else {
        zero_alpha = (BYTE *)&colors[cColors] + 3;
        while (remaining--) {
            *(zero_alpha -= 4) = 0;
        }
    }

    return TRUE;
}

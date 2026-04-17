#include "uniremotelite_mirror.h"

#include <string.h>

/*
 * Evidence:
 * - DrvEnablePDEV:  0x110C0
 * - DrvCompletePDEV: 0x116A0
 * - DrvDisablePDEV: 0x116E0
 * - DrvEnableSurface: 0x117C0
 * - DrvDisableSurface: 0x11AC0
 * - bInitPDEVCapsAndDevInfo: 0x12D70
 * - MultiStr_Includes: 0x13940
 */

#define flGlobalHooks (HOOK_BITBLT           | \
                       HOOK_TEXTOUT          | \
                       HOOK_COPYBITS         | \
                       HOOK_STROKEPATH       | \
                       HOOK_LINETO           | \
                       HOOK_FILLPATH         | \
                       HOOK_STROKEANDFILLPATH| \
                       HOOK_STRETCHBLT       | \
                       HOOK_ALPHABLEND       | \
                       HOOK_TRANSPARENTBLT   | \
                       HOOK_GRADIENTFILL     | \
                       HOOK_PLGBLT           | \
                       HOOK_STRETCHBLTROP)

static VOID UniRemoteLiteMirrorUnloadHelper(PPDEV ppdev)
{
    if (!ppdev) {
        return;
    }

    ppdev->fnCreateMemMap = NULL;
    ppdev->fnMapMem = NULL;
    ppdev->fnUmMapMem = NULL;
    ppdev->fnDeleteMemMap = NULL;
    ppdev->fnGetKernelMen = NULL;
    ppdev->fnSignalEvent = NULL;
    ppdev->fnUnsignalEvent = NULL;
    ppdev->fnMapEvent = NULL;
    ppdev->fnUnmapEvent = NULL;
    ppdev->fnGetInterruptTime = NULL;

    if (ppdev->hHelperModule) {
        EngUnloadImage(ppdev->hHelperModule);
        ppdev->hHelperModule = NULL;
    }
}

/* x86 fre treats data-pointer to function-pointer casts from EngFindImageProcAddress as C4055. */
#pragma warning(push)
#pragma warning(disable: 4055 4127)
static BOOL UniRemoteLiteMirrorLoadHelper(PPDEV ppdev)
{
    PVOID proc;
    HANDLE hDataModule;
    PVOID mappedBase;
    ULONG mappedSize;

    if (!ppdev) {
        return FALSE;
    }

    hDataModule = EngLoadModule((LPWSTR)UNIREMOTELITE_MIRROR_HELPER_DLL_NAME);
    if (!hDataModule) {
        DispDebugPrint(0, "DISP EngLoadModule failed for %ws\n", UNIREMOTELITE_MIRROR_HELPER_DLL_NAME);
    } else {
        mappedSize = 0;
        mappedBase = EngMapModule(hDataModule, &mappedSize);
        DispDebugPrint(0,
                       "DISP EngLoadModule ok for %ws, base=%p size=%lu\n",
                       UNIREMOTELITE_MIRROR_HELPER_DLL_NAME,
                       mappedBase,
                       mappedSize);
        EngFreeModule(hDataModule);
    }

    ppdev->hHelperModule = EngLoadImage((LPWSTR)UNIREMOTELITE_MIRROR_HELPER_DLL_NAME);
    if (!ppdev->hHelperModule) {
        DispDebugPrint(0, "DISP EngLoadImage failed for %ws\n", UNIREMOTELITE_MIRROR_HELPER_DLL_NAME);
        return FALSE;
    }

#define LOAD_HELPER_PROC(field, type, name)                                   \
    do {                                                                      \
        proc = EngFindImageProcAddress(ppdev->hHelperModule, (LPSTR)(name));  \
        if (!proc) {                                                          \
            DispDebugPrint(0, "DISP missing helper export %s\n", (name));     \
            goto failure;                                                     \
        }                                                                     \
        ppdev->field = (type)proc;                                            \
    } while (0)

    LOAD_HELPER_PROC(fnCreateMemMap, UNIREMOTELITE_MIRROR_CREATE_MEMMAP_FN, "CreateMemMap");
    LOAD_HELPER_PROC(fnMapMem, UNIREMOTELITE_MIRROR_MAPMEM_FN, "MapMem");
    LOAD_HELPER_PROC(fnUmMapMem, UNIREMOTELITE_MIRROR_UNMAPMEM_FN, "UmMapMem");
    LOAD_HELPER_PROC(fnDeleteMemMap, UNIREMOTELITE_MIRROR_DELETE_MEMMAP_FN, "DeleteMemMap");
    LOAD_HELPER_PROC(fnGetKernelMen, UNIREMOTELITE_MIRROR_GET_KERNELMEM_FN, "GetKernelMen");
    LOAD_HELPER_PROC(fnSignalEvent, UNIREMOTELITE_MIRROR_SIGNAL_EVENT_FN, "SignalEvent");
    LOAD_HELPER_PROC(fnUnsignalEvent, UNIREMOTELITE_MIRROR_UNSIGNAL_EVENT_FN, "UnsignalEvent");
    LOAD_HELPER_PROC(fnMapEvent, UNIREMOTELITE_MIRROR_MAP_EVENT_FN, "MapEvent");
    LOAD_HELPER_PROC(fnUnmapEvent, UNIREMOTELITE_MIRROR_UNMAP_EVENT_FN, "UnmapEvent");
    LOAD_HELPER_PROC(fnGetInterruptTime, UNIREMOTELITE_MIRROR_GET_INTERRUPT_TIME_FN, "GetInterruptTime");

#undef LOAD_HELPER_PROC
    DispDebugPrint(0, "DISP helper loaded: %ws\n", UNIREMOTELITE_MIRROR_HELPER_DLL_NAME);
    return TRUE;

failure:
    UniRemoteLiteMirrorUnloadHelper(ppdev);
    return FALSE;
}
#pragma warning(pop)

static ULONG UniRemoteLiteMirrorSelectBitmapFormat(ULONG bit_count)
{
    switch (bit_count) {
    case 8:
        return BMF_8BPP;
    case 16:
        return BMF_16BPP;
    case 24:
        return BMF_24BPP;
    case 32:
        return BMF_32BPP;
    default:
        return 0;
    }
}

BOOL MultiStr_Includes(PPDEV ppdev, DEVINFO *pDevInfo)
{
    return bInitDefaultPalette(ppdev, pDevInfo);
}

/* 中文注释：根据显示模式初始化 PDEV 的像素格式、掩码和 GDI/DEVINFO 基础能力，兼容 x86 与 x64 的保留字段布局。 */
BOOL bInitPDEVCapsAndDevInfo(PPDEV ppdev, DEVMODEW *pdevmode, GDIINFO *pGdiInfo, DEVINFO *pDevInfo)
{
    ULONG bit_count;

    if (pdevmode->dmBitsPerPel == 8 || pdevmode->dmBitsPerPel == 16 ||
        pdevmode->dmBitsPerPel == 24 || pdevmode->dmBitsPerPel == 32) {
        ppdev->ulBitCount = pdevmode->dmBitsPerPel;
    } else {
        ppdev->ulBitCount = 32;
    }

    ppdev->ulMode = 0;
    ppdev->cxScreen = (LONG)pdevmode->dmPelsWidth;
    ppdev->lDeltaScreen = 0;
    ppdev->cyScreen = (LONG)pdevmode->dmPelsHeight;
    ppdev->flRed = 0;
    ppdev->flGreen = 0;
    ppdev->flBlue = 0;

    switch (ppdev->ulBitCount) {
    case 16:
        ppdev->flRed = 0x00007C00;
        ppdev->flGreen = 0x000003E0;
        ppdev->flBlue = 0x0000001F;
        break;
    case 24:
    case 32:
        ppdev->flRed = 0x00FF0000;
        ppdev->flGreen = 0x0000FF00;
        ppdev->flBlue = 0x000000FF;
        break;
    default:
        break;
    }

    memset(pGdiInfo, 0, sizeof(*pGdiInfo));
    pGdiInfo->ulVersion = GDI_DRIVER_VERSION;
    pGdiInfo->ulTechnology = DT_RASDISPLAY;
    pGdiInfo->ulHorzRes = (ULONG)ppdev->cxScreen;
    pGdiInfo->ulVertRes = (ULONG)ppdev->cyScreen;
    pGdiInfo->cBitsPixel = 8;
    pGdiInfo->cPlanes = 1;
    pGdiInfo->ulLogPixelsX = pdevmode->dmLogPixels;
    pGdiInfo->ulLogPixelsY = pdevmode->dmLogPixels;
    pGdiInfo->flTextCaps = TC_RA_ABLE;
    pGdiInfo->ulDACRed = 8;
    pGdiInfo->ulDACGreen = 8;
    pGdiInfo->ulDACBlue = 8;
    pGdiInfo->ulAspectX = 36;
    pGdiInfo->ulAspectY = 36;
    pGdiInfo->ulAspectXY = 51;
    pGdiInfo->xStyleStep = 1;
    pGdiInfo->yStyleStep = 1;
    pGdiInfo->denStyleStep = 3;
    pGdiInfo->ciDevice.Red.x = 6700;
    pGdiInfo->ciDevice.Red.y = 3300;
    pGdiInfo->ciDevice.Green.x = 2100;
    pGdiInfo->ciDevice.Green.y = 7100;
    pGdiInfo->ciDevice.Blue.x = 1400;
    pGdiInfo->ciDevice.Blue.y = 800;
    pGdiInfo->ciDevice.AlignmentWhite.x = 3127;
    pGdiInfo->ciDevice.AlignmentWhite.y = 3290;
    pGdiInfo->ciDevice.RedGamma = 20000;
    pGdiInfo->ciDevice.GreenGamma = 20000;
    pGdiInfo->ciDevice.BlueGamma = 20000;
    pGdiInfo->ulPrimaryOrder = PRIMARY_ORDER_CBA;
    pGdiInfo->ulHTPatternSize = HT_PATSIZE_4x4_M;
    pGdiInfo->flHTFlags = HT_FLAG_ADDITIVE_PRIMS;
    pGdiInfo->ulVRefresh = 1;
    pGdiInfo->ulBltAlignment = 1;

    *pDevInfo = g_DefaultDevInfoTemplate;

    bit_count = ppdev->ulBitCount;
    if (bit_count == 8) {
        pGdiInfo->ulNumColors = 20;
        pGdiInfo->ulNumPalReg = 1u << bit_count;
        pDevInfo->flGraphicsCaps |= GCAPS_PALMANAGED | GCAPS_COLOR_DITHER;
        pGdiInfo->ulHTOutputFormat = HT_FORMAT_8BPP;
        pDevInfo->iDitherFormat = BMF_8BPP;
        ppdev->cPaletteShift = 8 - (LONG)pGdiInfo->ulDACRed;
    } else {
        pGdiInfo->ulNumColors = (ULONG)-1;
        pGdiInfo->ulNumPalReg = 0;
        if (bit_count == 16) {
            pGdiInfo->ulHTOutputFormat = HT_FORMAT_16BPP;
            pDevInfo->iDitherFormat = BMF_16BPP;
        } else if (bit_count == 24) {
            pGdiInfo->ulHTOutputFormat = HT_FORMAT_24BPP;
            pDevInfo->iDitherFormat = BMF_24BPP;
        } else {
            pGdiInfo->ulHTOutputFormat = HT_FORMAT_32BPP;
            pDevInfo->iDitherFormat = BMF_32BPP;
        }
    }

    pDevInfo->flGraphicsCaps |= GCAPS_WINDINGFILL | GCAPS_GEOMETRICWIDE;
    return TRUE;
}

void __stdcall DrvCompletePDEV(DHPDEV dhpdev, HDEV hdev)
{
    PPDEV ppdev;

    ppdev = (PPDEV)dhpdev;
    DispDebugPrint(0, "DrvCompletePDEV:\n");
    if (ppdev) {
        ppdev->hdevEng = hdev;
    }
}

void __stdcall DrvDisablePDEV(DHPDEV dhpdev)
{
    PPDEV ppdev;

    ppdev = (PPDEV)dhpdev;
    DispDebugPrint(0, "DrvDisablePDEV:\n");
    if (!ppdev) {
        return;
    }

    vDisablePalette(ppdev);
    vDisablePointer(ppdev);

    if (ppdev->ScreenChangeMapHandle && ppdev->fnDeleteMemMap) {
        ppdev->fnDeleteMemMap(ppdev->ScreenChangeMapHandle);
        ppdev->ScreenChangeMapHandle = NULL;
    }
    if (ppdev->MappedScreenChangeEvent && ppdev->fnUnmapEvent) {
        ppdev->fnUnmapEvent(ppdev->MappedScreenChangeEvent);
        ppdev->MappedScreenChangeEvent = NULL;
    }
    if (ppdev->MappedPointerEvent && ppdev->fnUnmapEvent) {
        ppdev->fnUnmapEvent(ppdev->MappedPointerEvent);
        ppdev->MappedPointerEvent = NULL;
    }
    UniRemoteLiteMirrorUnloadHelper(ppdev);
    EngFreeMem(ppdev);
}

DHPDEV __stdcall DrvEnablePDEV(
    DEVMODEW *pdm,
    wchar_t *pwszLogAddress,
    ULONG cPat,
    HSURF *phsurfPatterns,
    ULONG cjCaps,
    ULONG *pdevcaps,
    ULONG cjDevInfo,
    DEVINFO *pdi,
    HDEV hdev,
    wchar_t *pwszDeviceName,
    HANDLE hDriver)
{
    PPDEV ppdev;
    GDIINFO gdi_info;
    DEVINFO dev_info;
    BOOL success;

    (void)pwszLogAddress;
    (void)cPat;
    (void)phsurfPatterns;
    (void)hdev;
    (void)pwszDeviceName;

    success = FALSE;
    DispDebugPrint(0, "DrvEnablePDEV:\n");

    ppdev = (PPDEV)EngAllocMem(FL_ZERO_MEMORY, sizeof(*ppdev), ALLOC_TAG);
    if (!ppdev) {
        DispDebugPrint(0, "DISP DrvEnablePDEV failed EngAllocMem\n");
        return NULL;
    }

    ppdev->ulPDevSignature = UNIREMOTELITE_MIRROR_PDEV_SIGNATURE;
    ppdev->hDriver = hDriver;

    if (!bInitPDEVCapsAndDevInfo(ppdev, pdm, &gdi_info, &dev_info)) {
        DispDebugPrint(0, "DISP DrvEnablePDEV failed\n");
        goto failure;
    }
    if (!bInitPointer(ppdev, &dev_info)) {
        DispDebugPrint(0, "DISP DrvEnablePDEV failed bInitPointer\n");
    }
    if (!MultiStr_Includes(ppdev, &dev_info)) {
        DispDebugPrint(0, "DISP DrvEnablePDEV failed bInitPalette\n");
        goto failure;
    }

    if (!UniRemoteLiteMirrorLoadHelper(ppdev)) {
        DispDebugPrint(0, "DISP helper load failed\n");
        goto failure;
    }
    if (cjDevInfo < sizeof(DEVINFO) || cjCaps < sizeof(GDIINFO)) {
        DispDebugPrint(0, "DISP DrvEnablePDEV failed: insufficient pDevInfo memory\n");
        goto failure;
    }

    memmove(pdi, &dev_info, sizeof(dev_info));
    memmove(pdevcaps, &gdi_info, sizeof(gdi_info));

    ppdev->ScreenChangeMapHandle = ppdev->fnCreateMemMap(
        UNIREMOTELITE_MIRROR_SCREEN_CHANGE_MAPPING_BYTES,
        UNIREMOTELITE_MIRROR_MEMMAP_TAG);
    if (!ppdev->ScreenChangeMapHandle) {
        DispDebugPrint(0, "DISP DrvEnablePDEV failed: create SCREENCHANGELIST memory\n");
        goto failure;
    }

    ppdev->pvTmpBuffer = (UNIREMOTELITE_MIRROR_SCREENCHANGELIST *)ppdev->fnGetKernelMen(ppdev->ScreenChangeMapHandle);
    if (!ppdev->pvTmpBuffer) {
        DispDebugPrint(0, "DISP DrvEnablePDEV failed: Get SCREENCHANGELIST pointer\n");
        goto failure;
    }

    memset(ppdev->pvTmpBuffer, 0, UNIREMOTELITE_MIRROR_SCREEN_CHANGE_MAPPING_BYTES);
    ppdev->pvTmpBuffer->max_records = UNIREMOTELITE_MIRROR_SCREEN_CHANGE_MAX_RECORDS;
    ppdev->pvTmpBuffer->record_size = UNIREMOTELITE_MIRROR_SCREEN_CHANGE_RECORD_SIZE;
    success = TRUE;

failure:
    if (success) {
        return (DHPDEV)ppdev;
    }

    DispDebugPrint(0, "DISP DrvEnablePDEV failed: except\n");
    vDisablePalette(ppdev);
    vDisablePointer(ppdev);
    if (ppdev->ScreenChangeMapHandle && ppdev->fnDeleteMemMap) {
        ppdev->fnDeleteMemMap(ppdev->ScreenChangeMapHandle);
        ppdev->ScreenChangeMapHandle = NULL;
    }
    UniRemoteLiteMirrorUnloadHelper(ppdev);
    EngFreeMem(ppdev);
    return NULL;
}

/* 中文注释：为镜像驱动创建共享显存表面并把位图格式、步长和内核映射句柄写回到当前 PDEV。 */
HSURF __stdcall DrvEnableSurface(DHPDEV dhpdev)
{
    PPDEV ppdev;
    HSURF hsurf;
    DHSURF dhsurf;
    ULONG iBitmapFormat;
    SIZEL sizl;
    BOOL success;

    hsurf = NULL;
    dhsurf = NULL;
    success = FALSE;

    DispDebugPrint(0, "DrvEnableSurface:\n");
    ppdev = (PPDEV)dhpdev;
    if (!ppdev) {
        return NULL;
    }

    ppdev->ptlOrg.x = 0;
    ppdev->ptlOrg.y = 0;
    sizl.cx = ppdev->cxScreen;
    sizl.cy = ppdev->cyScreen;
    if (ppdev->cxScreen == -1 || ppdev->cyScreen == -1) {
        return NULL;
    }

    iBitmapFormat = UniRemoteLiteMirrorSelectBitmapFormat(ppdev->ulBitCount);
    if (!iBitmapFormat) {
        return NULL;
    }
    if (ppdev->ulBitCount == 8 && !bInit256ColorPalette(ppdev)) {
        DispDebugPrint(0, "DISP DrvEnableSurface failed to init the 8bpp palette\n");
        return NULL;
    }

    ppdev->lDeltaScreen = ((((ULONG)ppdev->cxScreen * ppdev->ulBitCount) + 7) >> 3) + 3;
    ppdev->lDeltaScreen &= ~3u;

    DispDebugPrint(0, "DrvEnableSurface cx = %d,cy = %d ,DeltaScreen = %d,BitCount = %d\n",
        ppdev->cxScreen, ppdev->cyScreen, ppdev->lDeltaScreen, ppdev->ulBitCount);
    DispDebugPrint(0, "DrvEnableSurface Attempt to %s ,%d\n",
        "CreateMemMap", ppdev->lDeltaScreen * (ULONG)ppdev->cyScreen);

    ppdev->VideoMemoryMapHandle = ppdev->fnCreateMemMap(
        ppdev->lDeltaScreen * (ULONG)ppdev->cyScreen,
        UNIREMOTELITE_MIRROR_MEMMAP_TAG);
    if (!ppdev->VideoMemoryMapHandle) {
        DispDebugPrint(0, "DISP DrvEnableSurface failed CreateMemMap_FN\n");
        goto cleanup;
    }

    dhsurf = (DHSURF)ppdev->fnGetKernelMen(ppdev->VideoMemoryMapHandle);
    if (!dhsurf) {
        DispDebugPrint(0, "DISP DrvEnableSurface failed GetKernelMen_FN\n");
        goto cleanup;
    }

    hsurf = EngCreateDeviceSurface(dhsurf, sizl, iBitmapFormat);
    if (!hsurf) {
        DispDebugPrint(0, "DISP DrvEnableSurface failed EngCreateBitmap\n");
        goto cleanup;
    }

    if (!EngModifySurface(
            hsurf,
            ppdev->hdevEng,
            flGlobalHooks,
            0,
            dhsurf,
            dhsurf,
            (LONG)ppdev->lDeltaScreen,
            NULL)) {
        DispDebugPrint(0, "DISP DrvEnableSurface failed EngModifySurface\n");
        goto cleanup;
    }

    success = TRUE;
    ppdev->hsurfEng = hsurf;
    ppdev->MirrorSurfaceDhsurf = dhsurf;
    DispDebugPrint(0, "DrvEnableSurface: success\n");
    return hsurf;

cleanup:
    if (hsurf) {
        EngDeleteSurface(hsurf);
    }
    if (ppdev->VideoMemoryMapHandle && ppdev->fnDeleteMemMap) {
        ppdev->fnDeleteMemMap(ppdev->VideoMemoryMapHandle);
        ppdev->VideoMemoryMapHandle = NULL;
    }
    if (!success) {
        return NULL;
    }
    return hsurf;
}

void __stdcall DrvDisableSurface(DHPDEV dhpdev)
{
    PPDEV ppdev;

    ppdev = (PPDEV)dhpdev;
    DispDebugPrint(0, "DrvDisableSurface:\n");
    if (!ppdev) {
        return;
    }
    if (ppdev->hsurfEng) {
        EngDeleteSurface(ppdev->hsurfEng);
        ppdev->hsurfEng = NULL;
    }
    if (ppdev->VideoMemoryMapHandle && ppdev->fnDeleteMemMap) {
        ppdev->fnDeleteMemMap(ppdev->VideoMemoryMapHandle);
        ppdev->VideoMemoryMapHandle = NULL;
    }
}

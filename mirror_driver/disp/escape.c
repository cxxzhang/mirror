#include "uniremotelite_mirror.h"

#include <string.h>

/*
 * Evidence:
 * - DrvEscape: 0x12750
 * - SetDrawPointerEnabled: 0x13960
 */

ULONG __stdcall DrvEscape(SURFOBJ *pso, ULONG iEsc, ULONG cjIn, PVOID pvIn, ULONG cjOut, PVOID pvOut)
{
    PPDEV ppdev;
    ULONG result;
    ULONG_PTR value;
    void *mapped_event;

    result = 0;
    if (!pso) {
        return 0;
    }

    ppdev = (PPDEV)pso->dhpdev;
    if (!ppdev) {
        return 0;
    }

    switch (iEsc) {
    case UNIREMOTELITE_MIRROR_ESCAPE_QUERY_VERSION:
        DispDebugPrint(0, "Attempt to ESCAPE_QUERY_VERSION\n");
        if (cjOut >= sizeof(ULONG) && pvOut) {
            *(ULONG *)pvOut = 0x00010001;
            DispDebugPrint(0, "ESCAPE_QUERY_VERSION done\n");
            return 1;
        }
        return 0;

    case UNIREMOTELITE_MIRROR_ESCAPE_MAP_VIDEO_MEMORY:
        DispDebugPrint(0, "Attempt to ESCAPE_MAP_VIDEO_MEMORY\n");
        if (cjOut >= sizeof(ULONG) && pvOut && ppdev->fnMapMem) {
            value = (ULONG_PTR)ppdev->fnMapMem(ppdev->VideoMemoryMapHandle);
            if (value) {
                if (cjOut == sizeof(ULONG)) {
                    *(ULONG *)pvOut = (ULONG)value;
                } else {
                    *(ULONG_PTR *)pvOut = value;
                }
                DispDebugPrint(0, "ESCAPE_MAP_VIDEO_MEMORY done\n");
                return 1;
            }
        }
        return 0;

    case UNIREMOTELITE_MIRROR_ESCAPE_UNMAP_VIDEO_MEMORY:
        DispDebugPrint(0, "Attempt to ESCAPE_UNMAP_VIDEO_MEMORY\n");
        if (cjIn >= sizeof(ULONG) && pvIn && ppdev->fnUmMapMem) {
            value = (cjIn == sizeof(ULONG)) ? *(const ULONG *)pvIn : *(const ULONG_PTR *)pvIn;
            ppdev->fnUmMapMem(ppdev->VideoMemoryMapHandle, (void *)value);
            DispDebugPrint(0, "ESCAPE_UNMAP_VIDEO_MEMORY done\n");
            return 1;
        }
        return 0;

    case UNIREMOTELITE_MIRROR_ESCAPE_MAP_SCREEN_CHANGE:
        DispDebugPrint(0, "Attempt to mESCAPE_MAP_SCREEN_CHANGE\n");
        if (cjOut >= sizeof(ULONG) && pvOut && ppdev->fnMapMem) {
            value = (ULONG_PTR)ppdev->fnMapMem(ppdev->ScreenChangeMapHandle);
            if (value) {
                if (cjOut == sizeof(ULONG)) {
                    *(ULONG *)pvOut = (ULONG)value;
                } else {
                    *(ULONG_PTR *)pvOut = value;
                }
                DispDebugPrint(0, "ESCAPE_MAP_SCREEN_CHANGE done\n");
                return 1;
            }
        }
        return 0;

    case UNIREMOTELITE_MIRROR_ESCAPE_UNMAP_SCREEN_CHANGE:
        DispDebugPrint(0, "Attempt to ESCAPE_UNMAP_SCREEN_CHANGE\n");
        if (cjIn >= sizeof(ULONG) && pvIn && ppdev->fnUmMapMem) {
            value = (cjIn == sizeof(ULONG)) ? *(const ULONG *)pvIn : *(const ULONG_PTR *)pvIn;
            ppdev->fnUmMapMem(ppdev->ScreenChangeMapHandle, (void *)value);
            DispDebugPrint(0, "ESCAPE_UNMAP_SCREEN_CHANGE done\n");
            return 1;
        }
        return 0;

    case UNIREMOTELITE_MIRROR_ESCAPE_HANDLE_SCREEN_CHANGE_EVENT:
        DispDebugPrint(0, "Attempt to ESCAPE_HANDLE_SCREEN_CHANGE_EVENT\n");
        if (cjIn >= sizeof(ULONG) && pvIn && !ppdev->MappedScreenChangeEvent && ppdev->fnMapEvent) {
            ppdev->ScreenChangeEventRawHandle = (cjIn == sizeof(ULONG)) ? *(const ULONG *)pvIn : *(const ULONG_PTR *)pvIn;
            if (ppdev->ScreenChangeEventRawHandle) {
                mapped_event = ppdev->fnMapEvent(ppdev->ScreenChangeEventRawHandle);
                ppdev->MappedScreenChangeEvent = mapped_event;
                if (mapped_event) {
                    DispDebugPrint(0, "ESCAPE_HANDLE_SCREEN_CHANGE_EVENT done\n");
                    return 1;
                }
                ppdev->ScreenChangeEventRawHandle = 0;
            }
        }
        return 0;

    case UNIREMOTELITE_MIRROR_ESCAPE_DEL_SCREEN_CHANGE_EVENT:
        DispDebugPrint(0, "Attempt to ESCAPE_DEL_SCREEN_CHANGE_EVENT\n");
        if (cjIn >= sizeof(ULONG) && pvIn && ppdev->MappedScreenChangeEvent && ppdev->fnUnmapEvent) {
            mapped_event = ppdev->MappedScreenChangeEvent;
            ppdev->MappedScreenChangeEvent = NULL;
            if (ppdev->fnSignalEvent) {
                ppdev->fnSignalEvent(mapped_event);
            }
            ppdev->fnUnmapEvent(mapped_event);
            DispDebugPrint(0, "ESCAPE_DEL_SCREEN_CHANGE_EVENT done\n");
            return 1;
        }
        return 0;

    case UNIREMOTELITE_MIRROR_ESCAPE_ENABLE_DRAW_POINTER:
        DispDebugPrint(0, "ESCAPE_ENABLE_DRAW_POINTER\n");
        SetDrawPointerEnabled(ppdev, TRUE);
        return 1;

    case UNIREMOTELITE_MIRROR_ESCAPE_DISENABLE_DRAW_POINTER:
        DispDebugPrint(0, "ESCAPE_DISENABLE_DRAW_POINTER\n");
        SetDrawPointerEnabled(ppdev, FALSE);
        return 1;

    case UNIREMOTELITE_MIRROR_ESCAPE_QUERY_POINTER_ATTR:
        DispDebugPrint(0, "Attempt to ESCAPE_QUERY_POINTER_ATTR\n");
        if (ppdev->pPointerAttributes && ppdev->cjPointerAttributes && cjOut >= ppdev->cjPointerAttributes && pvOut) {
            result = 1;
            if (cjOut == sizeof(ULONG)) {
                *(ULONG *)pvOut = (ULONG)(ULONG_PTR)ppdev->pPointerAttributes;
            } else {
                memmove(pvOut, ppdev->pPointerAttributes, ppdev->cjPointerAttributes);
            }
            DispDebugPrint(0, "ESCAPE_QUERY_POINTER_ATTR done\n");
            return result;
        }
        return 0;

    case UNIREMOTELITE_MIRROR_ESCAPE_HANDLE_POINTER_EVENT:
        DispDebugPrint(0, "Attempt to ESCAPE_HANDLE_POINTER_EVENT\n");
        if (cjIn >= sizeof(ULONG) && pvIn && !ppdev->MappedPointerEvent && ppdev->fnMapEvent) {
            ppdev->PointerEventRawHandle = (cjIn == sizeof(ULONG)) ? *(const ULONG *)pvIn : *(const ULONG_PTR *)pvIn;
            if (ppdev->PointerEventRawHandle) {
                mapped_event = ppdev->fnMapEvent(ppdev->PointerEventRawHandle);
                ppdev->MappedPointerEvent = mapped_event;
                if (mapped_event) {
                    DispDebugPrint(0, "ESCAPE_HANDLE_POINTER_EVENT done\n");
                    return 1;
                }
                ppdev->PointerEventRawHandle = 0;
            }
        }
        return 0;

    case UNIREMOTELITE_MIRROR_ESCAPE_DEL_POINTER_EVENT:
        DispDebugPrint(0, "Attempt to ESCAPE_DEL_POINTER_EVENT\n");
        if (cjIn >= sizeof(ULONG) && pvIn && ppdev->MappedPointerEvent && ppdev->fnUnmapEvent) {
            mapped_event = ppdev->MappedPointerEvent;
            ppdev->MappedPointerEvent = NULL;
            if (ppdev->fnSignalEvent) {
                ppdev->fnSignalEvent(mapped_event);
            }
            ppdev->fnUnmapEvent(mapped_event);
            DispDebugPrint(0, "ESCAPE_DEL_POINTER_EVENT done\n");
            return 1;
        }
        return 0;

    default:
        return 0;
    }
}

#pragma once

#include <stdarg.h>
#include <stddef.h>
#include <wchar.h>

#if defined(_MSC_VER) && (_MSC_VER < 1600)
typedef signed __int16 int16_t;
typedef signed __int64 int64_t;
typedef unsigned __int64 uint64_t;
typedef unsigned __int8 uint8_t;
typedef unsigned __int16 uint16_t;
typedef unsigned __int32 uint32_t;
typedef signed __int32 int32_t;
#else
#include <stdint.h>
#endif

#ifndef DBG
#define DBG 1
#endif

#pragma warning(push)
#pragma warning(disable: 4200 4201 4214)
#include <windef.h>
#include <wingdi.h>
#include <winddi.h>
#include <devioctl.h>
#include <ntddvdeo.h>
#pragma warning(pop)

#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif

#ifndef __stdcall
#define __stdcall
#endif

#ifndef __fastcall
#define __fastcall
#endif

#ifndef __noreturn
#define __noreturn
#endif

#ifndef UNREFERENCED_PARAMETER
#define UNREFERENCED_PARAMETER(x) (void)(x)
#endif

#define UNIREMOTELITE_MIRROR_DDI_VERSION                  0x00020000u
#define UNIREMOTELITE_MIRROR_PDEV_SIGNATURE               1867669881u
#define UNIREMOTELITE_MIRROR_MEMMAP_TAG                   829254991u

#if defined(_WIN64) || defined(_M_X64) || defined(_M_AMD64) || defined(_AMD64_)
#define UNIREMOTELITE_MIRROR_RECREATED_64BIT              1
#define UNIREMOTELITE_MIRROR_DEFAULT_COOKIE               ((ULONG_PTR)0x2B992DDFA232ULL)
#else
#define UNIREMOTELITE_MIRROR_RECREATED_64BIT              0
#define UNIREMOTELITE_MIRROR_DEFAULT_COOKIE               ((ULONG_PTR)0xBB40E64Eu)
#endif

#if UNIREMOTELITE_MIRROR_RECREATED_64BIT
#define UNIREMOTELITE_MIRROR_HELPER_CALL                  __fastcall
#else
#define UNIREMOTELITE_MIRROR_HELPER_CALL                  __stdcall
#endif

#define UNIREMOTELITE_MIRROR_SCREEN_CHANGE_MAX_RECORDS    0x186A0u
#define UNIREMOTELITE_MIRROR_SCREEN_CHANGE_RECORD_SIZE    0x30u
#define UNIREMOTELITE_MIRROR_SCREEN_CHANGE_MAPPING_BYTES  0x493E40u
#define UNIREMOTELITE_MIRROR_POINTER_DEFAULT_DIMENSION    64u

#define DRIVER_EXTRA_SIZE                                 0
#define DLL_NAME                                          L"framebuf"
#define STANDARD_DEBUG_PREFIX                             "FRAMEBUF: "
#define ALLOC_TAG                                         'bfDD'
#define MAX_CLUT_SIZE                                     (sizeof(VIDEO_CLUT) + (sizeof(ULONG) * 256))

#ifndef UNIREMOTELITE_MIRROR_STATIC_HELPER
#error "This recreated build requires UNIREMOTELITE_MIRROR_STATIC_HELPER to avoid external omirhelp.dll dependencies."
#endif

void *UNIREMOTELITE_MIRROR_HELPER_CALL UniRemoteLiteMirrorStaticCreateMemMap(ULONG size, ULONG tag);
void *UNIREMOTELITE_MIRROR_HELPER_CALL UniRemoteLiteMirrorStaticMapMem(void *mapping);
void UNIREMOTELITE_MIRROR_HELPER_CALL UniRemoteLiteMirrorStaticUmMapMem(void *mapping, void *user_va);
void UNIREMOTELITE_MIRROR_HELPER_CALL UniRemoteLiteMirrorStaticDeleteMemMap(void *mapping);
void *UNIREMOTELITE_MIRROR_HELPER_CALL UniRemoteLiteMirrorStaticGetKernelMen(void *mapping);
LONG UNIREMOTELITE_MIRROR_HELPER_CALL UniRemoteLiteMirrorStaticSignalEvent(void *mapped_event);
LONG __stdcall UniRemoteLiteMirrorStaticUnsignalEvent(void *mapped_event);
void *UNIREMOTELITE_MIRROR_HELPER_CALL UniRemoteLiteMirrorStaticMapEvent(ULONG_PTR raw_handle);
LONG_PTR __stdcall UniRemoteLiteMirrorStaticUnmapEvent(void *mapped_event);
ULONGLONG UNIREMOTELITE_MIRROR_HELPER_CALL UniRemoteLiteMirrorStaticGetInterruptTime(void);

enum {
    UNIREMOTELITE_MIRROR_ESCAPE_QUERY_VERSION              = 0x1F000,
    UNIREMOTELITE_MIRROR_ESCAPE_MAP_VIDEO_MEMORY           = 0x1F001,
    UNIREMOTELITE_MIRROR_ESCAPE_UNMAP_VIDEO_MEMORY         = 0x1F002,
    UNIREMOTELITE_MIRROR_ESCAPE_MAP_SCREEN_CHANGE          = 0x1F003,
    UNIREMOTELITE_MIRROR_ESCAPE_UNMAP_SCREEN_CHANGE        = 0x1F004,
    UNIREMOTELITE_MIRROR_ESCAPE_HANDLE_SCREEN_CHANGE_EVENT = 0x1F005,
    UNIREMOTELITE_MIRROR_ESCAPE_DEL_SCREEN_CHANGE_EVENT    = 0x1F006,
    UNIREMOTELITE_MIRROR_ESCAPE_ENABLE_DRAW_POINTER        = 0x1F007,
    UNIREMOTELITE_MIRROR_ESCAPE_DISENABLE_DRAW_POINTER     = 0x1F008,
    UNIREMOTELITE_MIRROR_ESCAPE_QUERY_POINTER_ATTR         = 0x1F009,
    UNIREMOTELITE_MIRROR_ESCAPE_HANDLE_POINTER_EVENT       = 0x1F00A,
    UNIREMOTELITE_MIRROR_ESCAPE_DEL_POINTER_EVENT          = 0x1F00B,
};

typedef struct _UNIREMOTELITE_MIRROR_SCREENCHANGE_RECORD {
    ULONG cb;
    USHORT source_surface_type;
    USHORT reserved0;
    LONG dst_left;
    LONG dst_top;
    LONG dst_right;
    LONG dst_bottom;
    int64_t src_rect_qw0;
    int64_t src_rect_qw1;
    ULONGLONG interrupt_time;
} UNIREMOTELITE_MIRROR_SCREENCHANGE_RECORD;

typedef struct _UNIREMOTELITE_MIRROR_SCREENCHANGELIST {
    ULONG max_records;
    ULONG count;
    ULONG record_size;
    ULONG reserved0;
    BYTE reserved1[0x30];
    UNIREMOTELITE_MIRROR_SCREENCHANGE_RECORD records[1];
} UNIREMOTELITE_MIRROR_SCREENCHANGELIST;

typedef void *(UNIREMOTELITE_MIRROR_HELPER_CALL *UNIREMOTELITE_MIRROR_CREATE_MEMMAP_FN)(ULONG size, ULONG tag);
typedef void *(UNIREMOTELITE_MIRROR_HELPER_CALL *UNIREMOTELITE_MIRROR_MAPMEM_FN)(void *mapping);
typedef void (UNIREMOTELITE_MIRROR_HELPER_CALL *UNIREMOTELITE_MIRROR_UNMAPMEM_FN)(void *mapping, void *user_va);
typedef void (UNIREMOTELITE_MIRROR_HELPER_CALL *UNIREMOTELITE_MIRROR_DELETE_MEMMAP_FN)(void *mapping);
typedef void *(UNIREMOTELITE_MIRROR_HELPER_CALL *UNIREMOTELITE_MIRROR_GET_KERNELMEM_FN)(void *mapping);
typedef LONG (UNIREMOTELITE_MIRROR_HELPER_CALL *UNIREMOTELITE_MIRROR_SIGNAL_EVENT_FN)(void *mapped_event);
typedef LONG (__stdcall *UNIREMOTELITE_MIRROR_UNSIGNAL_EVENT_FN)(void *mapped_event);
typedef void *(UNIREMOTELITE_MIRROR_HELPER_CALL *UNIREMOTELITE_MIRROR_MAP_EVENT_FN)(ULONG_PTR raw_handle);
typedef LONG_PTR (__stdcall *UNIREMOTELITE_MIRROR_UNMAP_EVENT_FN)(void *mapped_event);
typedef ULONGLONG (UNIREMOTELITE_MIRROR_HELPER_CALL *UNIREMOTELITE_MIRROR_GET_INTERRUPT_TIME_FN)(void);

typedef struct _PDEV {
    ULONG ulPDevSignature;
#if UNIREMOTELITE_MIRROR_RECREATED_64BIT
    ULONG Reserved04;
#endif
    HANDLE hDriver;
    HDEV hdevEng;
    HSURF hsurfEng;
    HPALETTE hpalDefault;
    PBYTE pjScreen;
    ULONG cxScreen;
    ULONG cyScreen;
    POINTL ptlOrg;
    ULONG ulMode;
    LONG lDeltaScreen;
    ULONG cScreenSize;
#if UNIREMOTELITE_MIRROR_RECREATED_64BIT
    ULONG Reserved4C;
#endif
    PVOID pOffscreenList;
    FLONG flRed;
    FLONG flGreen;
    FLONG flBlue;
    ULONG cPaletteShift;
    ULONG ulBitCount;
    POINTL ptlHotSpot;
    VIDEO_POINTER_CAPABILITIES PointerCapabilities;
    PVIDEO_POINTER_ATTRIBUTES pPointerAttributes;
    DWORD cjPointerAttributes;
    BOOL fHwCursorActive;
    PBYTE pPal;
    BOOL bSupportDCI;
#if UNIREMOTELITE_MIRROR_RECREATED_64BIT
    ULONG ReservedA4;
#endif
    UNIREMOTELITE_MIRROR_SCREENCHANGELIST *pvTmpBuffer;
    void *ScreenChangeMapHandle;
    void *MappedScreenChangeEvent;
    ULONG_PTR ScreenChangeEventRawHandle;
    void *VideoMemoryMapHandle;
    void *MappedPointerEvent;
    ULONG_PTR PointerEventRawHandle;
    HANDLE hHelperModule;
    UNIREMOTELITE_MIRROR_CREATE_MEMMAP_FN fnCreateMemMap;
    UNIREMOTELITE_MIRROR_MAPMEM_FN fnMapMem;
    UNIREMOTELITE_MIRROR_UNMAPMEM_FN fnUmMapMem;
    UNIREMOTELITE_MIRROR_DELETE_MEMMAP_FN fnDeleteMemMap;
    UNIREMOTELITE_MIRROR_GET_KERNELMEM_FN fnGetKernelMen;
    UNIREMOTELITE_MIRROR_SIGNAL_EVENT_FN fnSignalEvent;
    UNIREMOTELITE_MIRROR_UNSIGNAL_EVENT_FN fnUnsignalEvent;
    UNIREMOTELITE_MIRROR_MAP_EVENT_FN fnMapEvent;
    UNIREMOTELITE_MIRROR_UNMAP_EVENT_FN fnUnmapEvent;
    UNIREMOTELITE_MIRROR_GET_INTERRUPT_TIME_FN fnGetInterruptTime;
    ULONG DrawPointerEnabled;
#if UNIREMOTELITE_MIRROR_RECREATED_64BIT
    ULONG Reserved13C;
#endif
    DHSURF MirrorSurfaceDhsurf;
} PDEV, *PPDEV;

#if UNIREMOTELITE_MIRROR_RECREATED_64BIT
typedef char UNIREMOTELITE_MIRROR_ASSERT_X64_PDEV_SIZE[(sizeof(PDEV) == 0x148) ? 1 : -1];
#else
typedef char UNIREMOTELITE_MIRROR_ASSERT_X86_PDEV_SIZE[(sizeof(PDEV) == 0xCC) ? 1 : -1];
#endif

typedef struct _MIRRSURF {
    PPDEV pdev;
    ULONG cx;
    ULONG cy;
    ULONG lDelta;
    ULONG ulBitCount;
    BOOL bIsScreen;
} MIRRSURF, *PMIRRSURF;

extern CHAR g_EngDebugPrefix[];
extern ULONG g_DebugPrintLevelThreshold;
extern ULONG_PTR __security_cookie;
extern ULONG_PTR __security_cookie_complement;
extern const DEVINFO g_DefaultDevInfoTemplate;
extern DRVFN g_DrvFnTable[25];

#define DebugLevel g_DebugPrintLevelThreshold

#if DBG
#define DISPDBG(arg) DispDebugPrint arg
#define RIP(x) { DispDebugPrint(0, x); EngDebugBreak(); }
#else
#define DISPDBG(arg)
#define RIP(x)
#endif

void DispDebugPrint(ULONG level, const CHAR *format, ...);

BOOL __stdcall DrvEnableDriver(ULONG iEngineVersion, ULONG cj, DRVENABLEDATA *pded);
void __stdcall DrvNotify(SURFOBJ *pso, ULONG iType, PVOID pvData);
void __stdcall DrvDeleteDeviceBitmap(DHSURF dhsurf);
BOOL __stdcall DrvAssertMode(DHPDEV dhpdev, BOOL bEnable);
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
    HANDLE hDriver);
void __stdcall DrvCompletePDEV(DHPDEV dhpdev, HDEV hdev);
void __stdcall DrvDisablePDEV(DHPDEV dhpdev);
HSURF __stdcall DrvEnableSurface(DHPDEV dhpdev);
void __stdcall DrvDisableSurface(DHPDEV dhpdev);

HBITMAP __stdcall DrvCreateDeviceBitmapStub(DHPDEV dhpdev, SIZEL sizl, ULONG iFormat);
void __noreturn GsFailureBugCheck(ULONG_PTR cookie_value);
BOOL bInitPDEVCapsAndDevInfo(PPDEV ppdev, DEVMODEW *pdevmode, GDIINFO *pGdiInfo, DEVINFO *pDevInfo);
BOOL MultiStr_Includes(PPDEV ppdev, DEVINFO *pDevInfo);

void vDisablePalette(PPDEV ppdev);
BOOL bInitDefaultPalette(PPDEV ppdev, DEVINFO *pDevInfo);
BOOL bInit256ColorPalette(PPDEV ppdev);

BOOL __stdcall DrvSetPalette(DHPDEV dhpdev, PALOBJ *ppalo, FLONG fl, ULONG iStart, ULONG cColors);
ULONG __stdcall DrvEscape(SURFOBJ *pso, ULONG iEsc, ULONG cjIn, PVOID pvIn, ULONG cjOut, PVOID pvOut);

BOOL ScreenChangeListAppend(
    UNIREMOTELITE_MIRROR_SCREENCHANGELIST *list,
    const UNIREMOTELITE_MIRROR_SCREENCHANGE_RECORD *record,
    ULONG max_records);
BOOL IntersectRectL(RECTL *out_rect, const RECTL *lhs, const RECTL *rhs);
BOOL AddChangeRecord(
    SURFOBJ *psoDst,
    const RECTL *prclDst,
    uint64_t unused_a3,
    SURFOBJ *psoSrc,
    const RECTL *prclSrc,
    int unused_a6,
    const CLIPOBJ *pco);

BOOL __stdcall DrvBitBlt(
    SURFOBJ *psoTrg,
    SURFOBJ *psoSrc,
    SURFOBJ *psoMask,
    CLIPOBJ *pco,
    XLATEOBJ *pxlo,
    RECTL *prclTrg,
    POINTL *pptlSrc,
    POINTL *pptlMask,
    BRUSHOBJ *pbo,
    POINTL *pptlBrush,
    ROP4 rop4);
BOOL __stdcall DrvCopyBits(
    SURFOBJ *psoDest,
    SURFOBJ *psoSrc,
    CLIPOBJ *pco,
    XLATEOBJ *pxlo,
    RECTL *prclDest,
    POINTL *pptlSrc);
BOOL __stdcall DrvTextOut(
    SURFOBJ *pso,
    STROBJ *pstro,
    FONTOBJ *pfo,
    CLIPOBJ *pco,
    RECTL *prclExtra,
    RECTL *prclOpaque,
    BRUSHOBJ *pboFore,
    BRUSHOBJ *pboOpaque,
    POINTL *pptlOrg,
    MIX mix);
BOOL __stdcall DrvStrokePath(
    SURFOBJ *pso,
    PATHOBJ *ppo,
    CLIPOBJ *pco,
    XFORMOBJ *pxo,
    BRUSHOBJ *pbo,
    POINTL *pptlBrushOrg,
    LINEATTRS *plineattrs,
    MIX mix);
BOOL __stdcall DrvLineTo(
    SURFOBJ *pso,
    CLIPOBJ *pco,
    BRUSHOBJ *pbo,
    LONG x1,
    LONG y1,
    LONG x2,
    LONG y2,
    RECTL *prclBounds,
    MIX mix);
BOOL __stdcall DrvFillPath(
    SURFOBJ *pso,
    PATHOBJ *ppo,
    CLIPOBJ *pco,
    BRUSHOBJ *pbo,
    POINTL *pptlBrushOrg,
    MIX mix,
    FLONG flOptions);
BOOL __stdcall DrvStrokeAndFillPath(
    SURFOBJ *pso,
    PATHOBJ *ppo,
    CLIPOBJ *pco,
    XFORMOBJ *pxo,
    BRUSHOBJ *pboStroke,
    LINEATTRS *plineattrs,
    BRUSHOBJ *pboFill,
    POINTL *pptlBrushOrg,
    MIX mixFill,
    FLONG flOptions);
BOOL __stdcall DrvTransparentBlt(
    SURFOBJ *psoDst,
    SURFOBJ *psoSrc,
    CLIPOBJ *pco,
    XLATEOBJ *pxlo,
    RECTL *prclDst,
    RECTL *prclSrc,
    ULONG iTransColor,
    ULONG ulReserved);
BOOL __stdcall DrvAlphaBlend(
    SURFOBJ *psoDest,
    SURFOBJ *psoSrc,
    CLIPOBJ *pco,
    XLATEOBJ *pxlo,
    RECTL *prclDest,
    RECTL *prclSrc,
    BLENDOBJ *pBlendObj);
BOOL __stdcall DrvGradientFill(
    SURFOBJ *psoDest,
    CLIPOBJ *pco,
    XLATEOBJ *pxlo,
    TRIVERTEX *pVertex,
    ULONG nVertex,
    PVOID pMesh,
    ULONG nMesh,
    RECTL *prclExtents,
    POINTL *pptlDitherOrg,
    ULONG ulMode);
BOOL __stdcall DrvStretchBlt(
    SURFOBJ *psoDest,
    SURFOBJ *psoSrc,
    SURFOBJ *psoMask,
    CLIPOBJ *pco,
    XLATEOBJ *pxlo,
    COLORADJUSTMENT *pca,
    POINTL *pptlHTOrg,
    RECTL *prclDest,
    RECTL *prclSrc,
    POINTL *pptlMask,
    ULONG iMode);
BOOL __stdcall DrvStretchBltROP(
    SURFOBJ *psoDest,
    SURFOBJ *psoSrc,
    SURFOBJ *psoMask,
    CLIPOBJ *pco,
    XLATEOBJ *pxlo,
    COLORADJUSTMENT *pca,
    POINTL *pptlHTOrg,
    RECTL *prclDest,
    RECTL *prclSrc,
    POINTL *pptlMask,
    ULONG iMode,
    BRUSHOBJ *pbo,
    DWORD rop4);

BOOL bInitPointer(PPDEV ppdev, DEVINFO *pDevInfo);
void vDisablePointer(PPDEV ppdev);
BOOL SetDrawPointerEnabled(PPDEV ppdev, BOOL enabled);

void __stdcall DrvMovePointer(SURFOBJ *pso, LONG x, LONG y, RECTL *prcl);
BOOL CopyMonoPointerShape(PPDEV ppdev, SURFOBJ *psoMask);
BOOL CopyColorPointerShape(
    PPDEV ppdev,
    SURFOBJ *psoScreen,
    SURFOBJ *psoMask,
    SURFOBJ *psoColor,
    XLATEOBJ *pxlo,
    FLONG fl);
BOOL bSetHardwarePointerShape(
    SURFOBJ *pso,
    SURFOBJ *psoMask,
    SURFOBJ *psoColor,
    XLATEOBJ *pxlo,
    LONG x,
    LONG y,
    FLONG fl);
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
    FLONG fl);

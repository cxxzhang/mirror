#include "uniremotelite_mirror.h"

#include <string.h>

/*
 * Evidence:
 * - ScreenChangeListAppend: 0x130F0
 * - IntersectRectL:         0x131C0
 * - AddChangeRecord:        0x13240
 * - DrvBitBlt:              0x11B30
 * - DrvTextOut:             0x11C90
 * - DrvStrokePath:          0x11DA0
 * - DrvLineTo:              0x11EC0
 * - DrvFillPath:            0x11FB0
 * - DrvStrokeAndFillPath:   0x120C0
 * - DrvTransparentBlt:      0x12200
 * - DrvAlphaBlend:          0x122E0
 * - DrvGradientFill:        0x123B0
 * - DrvStretchBlt:          0x124B0
 * - DrvStretchBltROP:       0x125C0
 * - DrvCopyBits:            0x12CC0
 */

BOOL ScreenChangeListAppend(
    UNIREMOTELITE_MIRROR_SCREENCHANGELIST *list,
    const UNIREMOTELITE_MIRROR_SCREENCHANGE_RECORD *record,
    ULONG max_records)
{
    ULONG index;

    list->max_records = max_records;
    list->record_size = UNIREMOTELITE_MIRROR_SCREEN_CHANGE_RECORD_SIZE;
    index = list->count;

    if (index >= max_records) {
        if (index != max_records) {
            return TRUE;
        }
        memcpy(&list->reserved1[0], record, sizeof(*record));
        list->count = 1;
        return TRUE;
    }

    memcpy(&list->records[index], record, sizeof(*record));
    list->count = index + 1;
    return TRUE;
}

BOOL IntersectRectL(RECTL *out_rect, const RECTL *lhs, const RECTL *rhs)
{
    LONG left;
    LONG top;
    LONG right;
    LONG bottom;

    left = lhs->left > rhs->left ? lhs->left : rhs->left;
    right = lhs->right < rhs->right ? lhs->right : rhs->right;
    top = lhs->top > rhs->top ? lhs->top : rhs->top;
    bottom = lhs->bottom < rhs->bottom ? lhs->bottom : rhs->bottom;

    out_rect->left = 0;
    out_rect->top = 0;
    out_rect->right = 0;
    out_rect->bottom = 0;

    if (left < right && top < bottom) {
        out_rect->left = left;
        out_rect->top = top;
        out_rect->right = right;
        out_rect->bottom = bottom;
    }
    return FALSE;
}

static void UniRemoteLiteMirrorRectFromPathBounds(RECTL *out_rect, PATHOBJ *ppo)
{
    RECTFX rectfx;

    PATHOBJ_vGetBounds(ppo, &rectfx);
    out_rect->left = rectfx.xLeft >> 4;
    out_rect->top = rectfx.yTop >> 4;
    out_rect->right = (rectfx.xRight + 15) >> 4;
    out_rect->bottom = (rectfx.yBottom + 15) >> 4;
}

BOOL AddChangeRecord(
    SURFOBJ *psoDst,
    const RECTL *prclDst,
    uint64_t unused_a3,
    SURFOBJ *psoSrc,
    const RECTL *prclSrc,
    int unused_a6,
    const CLIPOBJ *pco)
{
    PPDEV ppdev;
    UNIREMOTELITE_MIRROR_SCREENCHANGE_RECORD record;
    RECTL dst_rect;

    (void)unused_a3;
    (void)unused_a6;

    if (!psoDst) {
        return FALSE;
    }

    ppdev = (PPDEV)psoDst->dhpdev;
    if (!ppdev || ppdev->ulPDevSignature != UNIREMOTELITE_MIRROR_PDEV_SIGNATURE ||
        !ppdev->MappedScreenChangeEvent || !psoDst->dhsurf) {
        return FALSE;
    }
    if (psoDst->dhsurf != ppdev->MirrorSurfaceDhsurf) {
        return FALSE;
    }

    memset(&record, 0, sizeof(record));
    record.cb = UNIREMOTELITE_MIRROR_SCREEN_CHANGE_RECORD_SIZE;
    record.reserved0 = 1;

    if (pco) {
        if (prclDst) {
            IntersectRectL(&dst_rect, &pco->rclBounds, prclDst);
        } else {
            dst_rect = pco->rclBounds;
        }
    } else if (prclDst) {
        dst_rect = *prclDst;
    } else {
        return FALSE;
    }

    record.dst_left = dst_rect.left;
    record.dst_top = dst_rect.top;
    record.dst_right = dst_rect.right;
    record.dst_bottom = dst_rect.bottom;

    if (prclSrc) {
        record.src_rect_qw0 = *(const int64_t *)&prclSrc->left;
        record.src_rect_qw1 = *(const int64_t *)&prclSrc->right;
    }

    if (psoSrc) {
        if (psoSrc->dhsurf == ppdev->MirrorSurfaceDhsurf) {
            record.source_surface_type = 1;
        } else {
            record.source_surface_type = psoSrc->iType;
        }
    }

    if (!record.dst_left && !record.dst_top && !record.dst_right && !record.dst_bottom) {
        return FALSE;
    }

    if (ppdev->fnGetInterruptTime) {
        record.interrupt_time = ppdev->fnGetInterruptTime();
    }

    if (!ScreenChangeListAppend(ppdev->pvTmpBuffer, &record, UNIREMOTELITE_MIRROR_SCREEN_CHANGE_MAX_RECORDS)) {
        return FALSE;
    }

    if (ppdev->fnSignalEvent && ppdev->MappedScreenChangeEvent) {
        ppdev->fnSignalEvent(ppdev->MappedScreenChangeEvent);
    }
    return TRUE;
}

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
    ROP4 rop4)
{
    RECTL src_rect;
    BOOL result;

    DispDebugPrint(1, "Mirror Driver DrvBitBlt (Mask=%08x, rop=%08x:\n", (ULONG)(ULONG_PTR)psoMask, rop4);
    result = EngBitBlt(psoTrg, psoSrc, psoMask, pco, pxlo, prclTrg, pptlSrc, pptlMask, pbo, pptlBrush, rop4);
    if (!result) {
        return result;
    }

    if (prclTrg && pptlSrc) {
        src_rect.left = pptlSrc->x;
        src_rect.top = pptlSrc->y;
        src_rect.right = pptlSrc->x + (prclTrg->right - prclTrg->left);
        src_rect.bottom = pptlSrc->y + (prclTrg->bottom - prclTrg->top);
        AddChangeRecord(psoTrg, prclTrg, 1, psoSrc, &src_rect, 1, pco);
    } else {
        AddChangeRecord(psoTrg, prclTrg, 1, psoSrc, NULL, 0, pco);
    }
    return TRUE;
}

BOOL __stdcall DrvCopyBits(
    SURFOBJ *psoDest,
    SURFOBJ *psoSrc,
    CLIPOBJ *pco,
    XLATEOBJ *pxlo,
    RECTL *prclDest,
    POINTL *pptlSrc)
{
    DispDebugPrint(1, "Mirror Driver DrvCopyBits: \n");
    return DrvBitBlt(psoDest, psoSrc, NULL, pco, pxlo, prclDest, pptlSrc, NULL, NULL, NULL, 0xCCCCu);
}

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
    MIX mix)
{
    DispDebugPrint(1, "Mirror Driver DrvTextOut: pwstr=%08x\n",
        pstro ? (ULONG)(ULONG_PTR)pstro->pwszOrg : 0xFFFFFFFFu);
    if (!EngTextOut(pso, pstro, pfo, pco, prclExtra, prclOpaque, pboFore, pboOpaque, pptlOrg, mix)) {
        return FALSE;
    }
    AddChangeRecord(pso, prclOpaque, 1, NULL, NULL, 0, pco);
    return TRUE;
}

BOOL __stdcall DrvStrokePath(
    SURFOBJ *pso,
    PATHOBJ *ppo,
    CLIPOBJ *pco,
    XFORMOBJ *pxo,
    BRUSHOBJ *pbo,
    POINTL *pptlBrushOrg,
    LINEATTRS *plineattrs,
    MIX mix)
{
    RECTL rect;

    DispDebugPrint(1, "Mirror Driver DrvStrokePath:\n");
    if (!EngStrokePath(pso, ppo, pco, pxo, pbo, pptlBrushOrg, plineattrs, mix)) {
        return FALSE;
    }
    if (ppo) {
        UniRemoteLiteMirrorRectFromPathBounds(&rect, ppo);
        AddChangeRecord(pso, &rect, 1, NULL, NULL, 0, pco);
    }
    return TRUE;
}

BOOL __stdcall DrvLineTo(
    SURFOBJ *pso,
    CLIPOBJ *pco,
    BRUSHOBJ *pbo,
    LONG x1,
    LONG y1,
    LONG x2,
    LONG y2,
    RECTL *prclBounds,
    MIX mix)
{
    DispDebugPrint(1, "Mirror Driver DrvLineTo: \n");
    if (!EngLineTo(pso, pco, pbo, x1, y1, x2, y2, prclBounds, mix)) {
        return FALSE;
    }
    AddChangeRecord(pso, prclBounds, 1, NULL, NULL, 0, pco);
    return TRUE;
}

BOOL __stdcall DrvFillPath(
    SURFOBJ *pso,
    PATHOBJ *ppo,
    CLIPOBJ *pco,
    BRUSHOBJ *pbo,
    POINTL *pptlBrushOrg,
    MIX mix,
    FLONG flOptions)
{
    RECTL rect;

    DispDebugPrint(1, "Mirror Driver DrvFillPath: \n");
    if (!EngFillPath(pso, ppo, pco, pbo, pptlBrushOrg, mix, flOptions)) {
        return FALSE;
    }
    if (ppo) {
        UniRemoteLiteMirrorRectFromPathBounds(&rect, ppo);
        AddChangeRecord(pso, &rect, 1, NULL, NULL, 0, pco);
    }
    return TRUE;
}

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
    FLONG flOptions)
{
    RECTL rect;

    DispDebugPrint(1, "Mirror Driver DrvStrokeAndFillPath: \n");
    if (!EngStrokeAndFillPath(pso, ppo, pco, pxo, pboStroke, plineattrs, pboFill, pptlBrushOrg, mixFill, flOptions)) {
        return FALSE;
    }
    if (ppo) {
        UniRemoteLiteMirrorRectFromPathBounds(&rect, ppo);
        AddChangeRecord(pso, &rect, 1, NULL, NULL, 0, pco);
    }
    return TRUE;
}

BOOL __stdcall DrvTransparentBlt(
    SURFOBJ *psoDst,
    SURFOBJ *psoSrc,
    CLIPOBJ *pco,
    XLATEOBJ *pxlo,
    RECTL *prclDst,
    RECTL *prclSrc,
    ULONG iTransColor,
    ULONG ulReserved)
{
    DispDebugPrint(1, "Mirror Driver DrvTransparentBlt: \n");
    if (EngTransparentBlt(psoDst, psoSrc, pco, pxlo, prclDst, prclSrc, iTransColor, ulReserved)) {
        AddChangeRecord(psoDst, prclDst, 1, psoSrc, prclSrc, 1, pco);
    }
    return TRUE;
}

BOOL __stdcall DrvAlphaBlend(
    SURFOBJ *psoDest,
    SURFOBJ *psoSrc,
    CLIPOBJ *pco,
    XLATEOBJ *pxlo,
    RECTL *prclDest,
    RECTL *prclSrc,
    BLENDOBJ *pBlendObj)
{
    DispDebugPrint(1, "Mirror Driver DrvAlphaBlend: \n");
    if (!EngAlphaBlend(psoDest, psoSrc, pco, pxlo, prclDest, prclSrc, pBlendObj)) {
        return FALSE;
    }
    AddChangeRecord(psoDest, prclDest, 1, psoSrc, prclSrc, 1, pco);
    return TRUE;
}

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
    ULONG ulMode)
{
    DispDebugPrint(1, "Mirror Driver DrvGradientFill: \n");
    if (!EngGradientFill(psoDest, pco, pxlo, pVertex, nVertex, pMesh, nMesh, prclExtents, pptlDitherOrg, ulMode)) {
        return FALSE;
    }
    AddChangeRecord(psoDest, prclExtents, 1, NULL, NULL, 0, pco);
    return TRUE;
}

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
    ULONG iMode)
{
    DispDebugPrint(1, "Mirror Driver DrvStretchBlt: \n");
    if (!EngStretchBlt(psoDest, psoSrc, psoMask, pco, pxlo, pca, pptlHTOrg, prclDest, prclSrc, pptlMask, iMode)) {
        return FALSE;
    }
    AddChangeRecord(psoDest, prclDest, 1, psoSrc, prclSrc, 1, pco);
    return TRUE;
}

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
    DWORD rop4)
{
    DispDebugPrint(1, "Mirror Driver DrvStretchBltROP: \n");
    if (!EngStretchBltROP(psoDest, psoSrc, psoMask, pco, pxlo, pca, pptlHTOrg, prclDest, prclSrc, pptlMask, iMode, pbo, rop4)) {
        return FALSE;
    }
    AddChangeRecord(psoDest, prclDest, 1, psoSrc, prclSrc, 1, pco);
    return TRUE;
}

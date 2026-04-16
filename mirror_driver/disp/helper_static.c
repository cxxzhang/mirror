#include <ntddk.h>

#define OMIRHELP_DESCRIPTOR_TAG 0x70616D4Du
#if defined(_WIN64) || defined(_M_X64) || defined(_M_AMD64) || defined(_AMD64_)
#define UNIREMOTELITE_MIRROR_HELPER_CALL __fastcall
#else
#define UNIREMOTELITE_MIRROR_HELPER_CALL __stdcall
#endif

typedef struct _OMIRHELP_MEM_MAP {
    ULONG StructSize;
    ULONG AllocSize;
    PVOID KernelAddress;
    PMDL Mdl;
} OMIRHELP_MEM_MAP, *POMIRHELP_MEM_MAP;

extern POBJECT_TYPE *ExEventObjectType;

/* 中文注释：校验共享映射描述符是否完整，避免后续内核访问非法指针。 */
static BOOLEAN OmirhelpIsValidMap(const OMIRHELP_MEM_MAP *Map)
{
    return (Map != NULL && Map->StructSize >= sizeof(OMIRHELP_MEM_MAP));
}

/* 中文注释：为显示驱动分配可映射到用户态的非分页共享缓冲区。 */
PVOID UNIREMOTELITE_MIRROR_HELPER_CALL UniRemoteLiteMirrorStaticCreateMemMap(ULONG RequestedBytes, ULONG PoolTag)
{
    POMIRHELP_MEM_MAP map;
    PVOID kernel_buffer;
    PMDL mdl;
    ULONG alloc_size;

    if (RequestedBytes == 0) {
        return NULL;
    }

    map = (POMIRHELP_MEM_MAP)ExAllocatePoolWithTag(NonPagedPool, PAGE_SIZE, OMIRHELP_DESCRIPTOR_TAG);
    if (map == NULL) {
        return NULL;
    }

    RtlZeroMemory(map, PAGE_SIZE);
    map->StructSize = sizeof(*map);

    alloc_size = ((RequestedBytes >> PAGE_SHIFT) + 1) << PAGE_SHIFT;
    kernel_buffer = ExAllocatePoolWithTag(NonPagedPool, alloc_size, PoolTag);
    if (kernel_buffer == NULL) {
        ExFreePoolWithTag(map, 0);
        return NULL;
    }

    mdl = IoAllocateMdl(kernel_buffer, alloc_size, FALSE, FALSE, NULL);
    if (mdl == NULL) {
        ExFreePoolWithTag(kernel_buffer, 0);
        ExFreePoolWithTag(map, 0);
        return NULL;
    }

    MmBuildMdlForNonPagedPool(mdl);
    map->AllocSize = alloc_size;
    map->KernelAddress = kernel_buffer;
    map->Mdl = mdl;
    return map;
}

/* 中文注释：释放共享缓冲区以及对应的 MDL 和描述结构。 */
VOID UNIREMOTELITE_MIRROR_HELPER_CALL UniRemoteLiteMirrorStaticDeleteMemMap(PVOID Map)
{
    POMIRHELP_MEM_MAP map;

    map = (POMIRHELP_MEM_MAP)Map;
    if (!OmirhelpIsValidMap(map)) {
        return;
    }

    if (map->Mdl != NULL) {
        IoFreeMdl(map->Mdl);
    }
    if (map->KernelAddress != NULL) {
        ExFreePoolWithTag(map->KernelAddress, 0);
    }

    ExFreePoolWithTag(map, 0);
}

/* 中文注释：把共享缓冲区映射到用户态，供采集端直接读取镜像内容。 */
PVOID UNIREMOTELITE_MIRROR_HELPER_CALL UniRemoteLiteMirrorStaticMapMem(PVOID Map)
{
    POMIRHELP_MEM_MAP map;

    map = (POMIRHELP_MEM_MAP)Map;
    if (!OmirhelpIsValidMap(map)) {
        return NULL;
    }

    return MmMapLockedPagesSpecifyCache(map->Mdl, UserMode, MmCached, NULL, FALSE, 0x10);
}

/* 中文注释：撤销用户态映射，避免进程退出后残留锁页映射。 */
VOID UNIREMOTELITE_MIRROR_HELPER_CALL UniRemoteLiteMirrorStaticUmMapMem(PVOID Map, PVOID UserAddress)
{
    POMIRHELP_MEM_MAP map;

    map = (POMIRHELP_MEM_MAP)Map;
    if (!OmirhelpIsValidMap(map) || UserAddress == NULL) {
        return;
    }

    MmUnmapLockedPages(UserAddress, map->Mdl);
}

/* 中文注释：返回共享缓冲区的内核虚拟地址，供 display driver 直接写入。 */
PVOID UNIREMOTELITE_MIRROR_HELPER_CALL UniRemoteLiteMirrorStaticGetKernelMen(PVOID Map)
{
    POMIRHELP_MEM_MAP map;

    map = (POMIRHELP_MEM_MAP)Map;
    if (!OmirhelpIsValidMap(map)) {
        return NULL;
    }

    return map->KernelAddress;
}

/* 中文注释：触发用户态等待的事件，通知采集端有新的变化可读。 */
LONG UNIREMOTELITE_MIRROR_HELPER_CALL UniRemoteLiteMirrorStaticSignalEvent(PVOID EventObject)
{
    return KeSetEvent((PRKEVENT)EventObject, 0, FALSE);
}

/* 中文注释：重置变更事件，供下一轮屏幕变化通知复用。 */
LONG __stdcall UniRemoteLiteMirrorStaticUnsignalEvent(PVOID EventObject)
{
    return KeResetEvent((PRKEVENT)EventObject);
}

/* 中文注释：把用户态传入的事件句柄转换成内核事件对象指针。 */
PVOID UNIREMOTELITE_MIRROR_HELPER_CALL UniRemoteLiteMirrorStaticMapEvent(ULONG_PTR EventHandle)
{
    NTSTATUS status;
    PVOID event_object;
    OBJECT_HANDLE_INFORMATION handle_information;

    event_object = NULL;
    RtlZeroMemory(&handle_information, sizeof(handle_information));

    status = ObReferenceObjectByHandle(
        (HANDLE)EventHandle,
        SYNCHRONIZE,
        *ExEventObjectType,
        KernelMode,
        &event_object,
        &handle_information);
    if (!NT_SUCCESS(status)) {
        return NULL;
    }

    return event_object;
}

/* 中文注释：释放事件对象引用，和 MapEvent 成对出现。 */
LONG_PTR __stdcall UniRemoteLiteMirrorStaticUnmapEvent(PVOID EventObject)
{
    return ObfDereferenceObject(EventObject);
}

/* 中文注释：读取系统中断时间戳，为变化记录写入单调递增时间。 */
ULONGLONG UNIREMOTELITE_MIRROR_HELPER_CALL UniRemoteLiteMirrorStaticGetInterruptTime(VOID)
{
    return KeQueryInterruptTime();
}

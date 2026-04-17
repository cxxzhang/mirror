#include <ntddk.h>

#undef ExFreePool

#define UNIREMOTELITE_HELPER_DESCRIPTOR_TAG 0x70616D4Du

#if defined(_WIN64) || defined(_M_X64) || defined(_M_AMD64) || defined(_AMD64_)
#define UNIREMOTELITE_MIRROR_HELPER_CALL __fastcall
#else
#define UNIREMOTELITE_MIRROR_HELPER_CALL __stdcall
#endif

typedef struct _UNIREMOTELITE_HELPER_MEM_MAP {
    ULONG StructSize;
    ULONG AllocSize;
    PVOID KernelAddress;
    PMDL Mdl;
} UNIREMOTELITE_HELPER_MEM_MAP, *PUNIREMOTELITE_HELPER_MEM_MAP;

extern POBJECT_TYPE *ExEventObjectType;

static BOOLEAN UniRemoteLiteMirrorHelperIsValidMap(const UNIREMOTELITE_HELPER_MEM_MAP *map)
{
    return (map != NULL && map->StructSize >= sizeof(*map));
}

NTSTATUS DriverEntry(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath)
{
    UNREFERENCED_PARAMETER(DriverObject);
    UNREFERENCED_PARAMETER(RegistryPath);
    return STATUS_SUCCESS;
}

PVOID UNIREMOTELITE_MIRROR_HELPER_CALL CreateMemMap(ULONG requested_bytes, ULONG pool_tag)
{
    PUNIREMOTELITE_HELPER_MEM_MAP map;
    PVOID kernel_buffer;
    PMDL mdl;
    ULONG alloc_size;
    BOOLEAN success;

    if (requested_bytes == 0) {
        return NULL;
    }

    kernel_buffer = NULL;
    mdl = NULL;
    alloc_size = 0;
    success = FALSE;

    map = (PUNIREMOTELITE_HELPER_MEM_MAP)ExAllocatePoolWithTag(NonPagedPool, PAGE_SIZE, UNIREMOTELITE_HELPER_DESCRIPTOR_TAG);
    if (!map) {
        return NULL;
    }

    memset(map, 0, PAGE_SIZE);
    map->StructSize = sizeof(*map);

    alloc_size = ((requested_bytes >> PAGE_SHIFT) + 1) << PAGE_SHIFT;
    kernel_buffer = ExAllocatePoolWithTag(NonPagedPool, alloc_size, pool_tag);
    if (kernel_buffer) {
        mdl = IoAllocateMdl(kernel_buffer, alloc_size, FALSE, FALSE, NULL);
        if (mdl) {
            MmBuildMdlForNonPagedPool(mdl);
            success = TRUE;
        }
    }

    if (success) {
        map->AllocSize = alloc_size;
        map->KernelAddress = kernel_buffer;
        map->Mdl = mdl;
        return map;
    }

    if (map) {
        ExFreePool(map);
    }
    if (kernel_buffer) {
        ExFreePool(kernel_buffer);
    }
    if (mdl) {
        IoFreeMdl(mdl);
    }
    return NULL;
}

VOID UNIREMOTELITE_MIRROR_HELPER_CALL DeleteMemMap(PVOID map_handle)
{
    PUNIREMOTELITE_HELPER_MEM_MAP map;

    map = (PUNIREMOTELITE_HELPER_MEM_MAP)map_handle;
    if (!UniRemoteLiteMirrorHelperIsValidMap(map)) {
        return;
    }

    if (map->Mdl) {
        IoFreeMdl(map->Mdl);
    }
    if (map->KernelAddress) {
        ExFreePool(map->KernelAddress);
    }

    ExFreePool(map);
}

PVOID UNIREMOTELITE_MIRROR_HELPER_CALL MapMem(PVOID map_handle)
{
    PUNIREMOTELITE_HELPER_MEM_MAP map;

    map = (PUNIREMOTELITE_HELPER_MEM_MAP)map_handle;
    if (!UniRemoteLiteMirrorHelperIsValidMap(map)) {
        return NULL;
    }

    return MmMapLockedPagesSpecifyCache(map->Mdl, UserMode, MmCached, NULL, FALSE, 0x10);
}

VOID UNIREMOTELITE_MIRROR_HELPER_CALL UmMapMem(PVOID map_handle, PVOID user_address)
{
    PUNIREMOTELITE_HELPER_MEM_MAP map;

    map = (PUNIREMOTELITE_HELPER_MEM_MAP)map_handle;
    if (!UniRemoteLiteMirrorHelperIsValidMap(map) || !user_address) {
        return;
    }

    MmUnmapLockedPages(user_address, map->Mdl);
}

PVOID UNIREMOTELITE_MIRROR_HELPER_CALL GetKernelMen(PVOID map_handle)
{
    PUNIREMOTELITE_HELPER_MEM_MAP map;

    map = (PUNIREMOTELITE_HELPER_MEM_MAP)map_handle;
    if (!UniRemoteLiteMirrorHelperIsValidMap(map)) {
        return NULL;
    }

    return map->KernelAddress;
}

LONG UNIREMOTELITE_MIRROR_HELPER_CALL SignalEvent(PVOID event_object)
{
    return KeSetEvent((PRKEVENT)event_object, 0, FALSE);
}

LONG __stdcall UnsignalEvent(PVOID event_object)
{
    return KeResetEvent((PRKEVENT)event_object);
}

PVOID UNIREMOTELITE_MIRROR_HELPER_CALL MapEvent(ULONG_PTR event_handle)
{
    NTSTATUS status;
    PVOID event_object;
    OBJECT_HANDLE_INFORMATION handle_information;

    event_object = NULL;
    RtlZeroMemory(&handle_information, sizeof(handle_information));

    status = ObReferenceObjectByHandle(
        (HANDLE)event_handle,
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

LONG_PTR __stdcall UnmapEvent(PVOID event_object)
{
    return ObfDereferenceObject(event_object);
}

ULONGLONG UNIREMOTELITE_MIRROR_HELPER_CALL GetInterruptTime(VOID)
{
    return KeQueryInterruptTime();
}

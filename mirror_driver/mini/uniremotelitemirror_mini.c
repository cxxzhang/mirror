#include "dderror.h"
#include "devioctl.h"
#include "miniport.h"
#include "ntddvdeo.h"
#include "video.h"

/* 中文注释：提供空实现的调试断点桩，避免链接阶段缺失符号。 */
VOID DbgBreakPoint() {}

/* 中文注释：统一输出当前尚未实现的 miniport 回调名称。 */
static VOID UniRemoteLiteMirrorNotImplemented(char *Name)
{
    VideoDebugPrint((0, "UniRemoteLiteMirror: stub '%s'.\n", Name));
}

/* 中文注释：响应 VideoPort 的硬件复位请求；当前镜像 miniport 不需要真实硬件复位。 */
BOOLEAN
UniRemoteLiteMirrorResetHW(
    PVOID HwDeviceExtension,
    ULONG Columns,
    ULONG Rows
    )
{
    UNREFERENCED_PARAMETER(HwDeviceExtension);
    UNREFERENCED_PARAMETER(Columns);
    UNREFERENCED_PARAMETER(Rows);
    UniRemoteLiteMirrorNotImplemented("ResetHW");
    return TRUE;
}

/* 中文注释：处理中断回调；当前驱动不依赖硬件中断，直接返回成功。 */
BOOLEAN
UniRemoteLiteMirrorVidInterrupt(
    PVOID HwDeviceExtension
    )
{
    UNREFERENCED_PARAMETER(HwDeviceExtension);
    return TRUE;
}

/* 中文注释：查询电源状态；当前镜像 miniport 直接维持默认成功路径。 */
VP_STATUS
UniRemoteLiteMirrorGetPowerState(
    PVOID HwDeviceExtension,
    ULONG HwId,
    PVIDEO_POWER_MANAGEMENT VideoPowerControl
    )
{
    UNREFERENCED_PARAMETER(HwDeviceExtension);
    UNREFERENCED_PARAMETER(HwId);
    UNREFERENCED_PARAMETER(VideoPowerControl);
    return NO_ERROR;
}

/* 中文注释：设置电源状态；当前镜像 miniport 不维护额外电源状态。 */
VP_STATUS
UniRemoteLiteMirrorSetPowerState(
    PVOID HwDeviceExtension,
    ULONG HwId,
    PVIDEO_POWER_MANAGEMENT VideoPowerControl
    )
{
    UNREFERENCED_PARAMETER(HwDeviceExtension);
    UNREFERENCED_PARAMETER(HwId);
    UNREFERENCED_PARAMETER(VideoPowerControl);
    return NO_ERROR;
}

/* 中文注释：声明当前无子显示设备，避免 VideoPort 继续枚举。 */
VP_STATUS
UniRemoteLiteMirrorGetChildDescriptor(
    PVOID HwDeviceExtension,
    PVIDEO_CHILD_ENUM_INFO ChildEnumInfo,
    PVIDEO_CHILD_TYPE ChildType,
    PVOID ChildDescriptor,
    PULONG ChildUid,
    PULONG Unused
    )
{
    UNREFERENCED_PARAMETER(HwDeviceExtension);
    UNREFERENCED_PARAMETER(ChildEnumInfo);
    UNREFERENCED_PARAMETER(ChildType);
    UNREFERENCED_PARAMETER(ChildDescriptor);
    UNREFERENCED_PARAMETER(ChildUid);
    UNREFERENCED_PARAMETER(Unused);
    return ERROR_NO_MORE_DEVICES;
}

/* 中文注释：适配器探测回调；当前仅作为 UniRemoteLite display driver 的最小配套 miniport。 */
VP_STATUS
UniRemoteLiteMirrorFindAdapter(
    PVOID HwDeviceExtension,
    PVOID HwContext,
    PWSTR ArgumentString,
    PVIDEO_PORT_CONFIG_INFO ConfigInfo,
    PUCHAR Again
    )
{
    UNREFERENCED_PARAMETER(HwDeviceExtension);
    UNREFERENCED_PARAMETER(HwContext);
    UNREFERENCED_PARAMETER(ArgumentString);
    UNREFERENCED_PARAMETER(ConfigInfo);
    UNREFERENCED_PARAMETER(Again);
    return NO_ERROR;
}

/* 中文注释：初始化 miniport 运行时；当前无需额外设备扩展初始化。 */
BOOLEAN
UniRemoteLiteMirrorInitialize(
    PVOID HwDeviceExtension
    )
{
    UNREFERENCED_PARAMETER(HwDeviceExtension);
    return TRUE;
}

/* 中文注释：处理 StartIO 请求；当前镜像 miniport 没有专门的 I/O 包语义。 */
BOOLEAN
UniRemoteLiteMirrorStartIO(
    PVOID HwDeviceExtension,
    PVIDEO_REQUEST_PACKET RequestPacket
    )
{
    UNREFERENCED_PARAMETER(HwDeviceExtension);
    UNREFERENCED_PARAMETER(RequestPacket);
    return TRUE;
}

/* 中文注释：DriverEntry 负责向 VideoPort 注册所有 miniport 回调。 */
ULONG
DriverEntry(
    PVOID Context1,
    PVOID Context2
    )
{
    VIDEO_HW_INITIALIZATION_DATA hwInitData;

    VideoPortZeroMemory(&hwInitData, sizeof(hwInitData));

    hwInitData.HwInitDataSize = sizeof(hwInitData);
    hwInitData.HwFindAdapter = &UniRemoteLiteMirrorFindAdapter;
    hwInitData.HwInitialize = &UniRemoteLiteMirrorInitialize;
    hwInitData.HwStartIO = &UniRemoteLiteMirrorStartIO;
    hwInitData.HwResetHw = &UniRemoteLiteMirrorResetHW;
    hwInitData.HwInterrupt = &UniRemoteLiteMirrorVidInterrupt;
    hwInitData.HwGetPowerState = &UniRemoteLiteMirrorGetPowerState;
    hwInitData.HwSetPowerState = &UniRemoteLiteMirrorSetPowerState;
    hwInitData.HwGetVideoChildDescriptor = &UniRemoteLiteMirrorGetChildDescriptor;
    hwInitData.HwLegacyResourceList = NULL;
    hwInitData.HwLegacyResourceCount = 0;
    hwInitData.HwDeviceExtensionSize = 0;
    hwInitData.AdapterInterfaceType = 0;

    return VideoPortInitialize(Context1, Context2, &hwInitData, NULL);
}

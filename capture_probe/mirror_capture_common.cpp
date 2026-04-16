#include "mirror_capture_common.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strsafe.h>

static volatile LONG g_StopRequested = 0;

typedef struct _MIRROR_CAPTURE_RUNTIME {
    MIRROR_CAPTURE_CONFIG config;
    DISPLAY_DEVICEA target_device;
    DEVMODEA primary_mode;
    DEVMODEA target_mode;
    LONG frame_width;
    LONG frame_height;
    DWORD bits_per_pixel;
    HDC mirror_dc;
    HANDLE change_event;
    ULONG_PTR mapped_framebuffer;
    ULONG_PTR mapped_change_list;
    uint64_t topology_signature;
    BOOL detach_when_done;
} MIRROR_CAPTURE_RUNTIME;

static BOOL WINAPI MirrorCaptureCtrlHandler(DWORD ctrl_type)
{
    if (ctrl_type == CTRL_C_EVENT || ctrl_type == CTRL_BREAK_EVENT || ctrl_type == CTRL_CLOSE_EVENT) {
        InterlockedExchange(&g_StopRequested, 1);
        return TRUE;
    }
    return FALSE;
}

static BOOL MirrorCaptureStopRequested(void)
{
    return InterlockedCompareExchange(&g_StopRequested, 0, 0) != 0;
}

static void MirrorCapturePrintUsage(const MIRROR_CAPTURE_CONFIG *config)
{
    printf("Usage: capture [--device-string NAME] [--out DIR] [--frames N] [--wait-ms N]\n");
    printf("               [--no-attach] [--detach-on-exit] [--no-pointer] [--quiet]\n");
    printf("Defaults: device=\"%s\" out=\"%s\"\n", config->device_string, config->output_dir);
}

static BOOL MirrorCaptureParseDword(const char *text, DWORD *value)
{
    char *end_ptr;
    unsigned long parsed;

    parsed = strtoul(text, &end_ptr, 10);
    if (text[0] == '\0' || *end_ptr != '\0') {
        return FALSE;
    }

    *value = (DWORD)parsed;
    return TRUE;
}

static BOOL MirrorCaptureApplyArgs(MIRROR_CAPTURE_CONFIG *config, int argc, char **argv)
{
    int index;

    for (index = 1; index < argc; ++index) {
        if (_stricmp(argv[index], "--device-string") == 0 && index + 1 < argc) {
            config->device_string = argv[++index];
        } else if (_stricmp(argv[index], "--out") == 0 && index + 1 < argc) {
            config->output_dir = argv[++index];
        } else if (_stricmp(argv[index], "--frames") == 0 && index + 1 < argc) {
            if (!MirrorCaptureParseDword(argv[++index], &config->frame_limit)) {
                return FALSE;
            }
        } else if (_stricmp(argv[index], "--wait-ms") == 0 && index + 1 < argc) {
            if (!MirrorCaptureParseDword(argv[++index], &config->wait_timeout_ms)) {
                return FALSE;
            }
        } else if (_stricmp(argv[index], "--no-attach") == 0) {
            config->attach_to_desktop = FALSE;
        } else if (_stricmp(argv[index], "--detach-on-exit") == 0) {
            config->detach_on_exit = TRUE;
        } else if (_stricmp(argv[index], "--no-pointer") == 0) {
            config->enable_draw_pointer = FALSE;
        } else if (_stricmp(argv[index], "--quiet") == 0) {
            config->verbose = FALSE;
        } else if (_stricmp(argv[index], "--help") == 0 || _stricmp(argv[index], "-h") == 0) {
            MirrorCapturePrintUsage(config);
            exit(0);
        } else {
            return FALSE;
        }
    }

    return TRUE;
}

static BOOL MirrorCaptureFindPrimaryDisplay(DEVMODEA *primary_mode)
{
    DISPLAY_DEVICEA display_device;
    DWORD device_index;

    ZeroMemory(primary_mode, sizeof(*primary_mode));
    primary_mode->dmSize = sizeof(*primary_mode);

    ZeroMemory(&display_device, sizeof(display_device));
    display_device.cb = sizeof(display_device);

    for (device_index = 0; EnumDisplayDevicesA(NULL, device_index, &display_device, 0); ++device_index) {
        if ((display_device.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) != 0) {
            return EnumDisplaySettingsA(display_device.DeviceName, ENUM_CURRENT_SETTINGS, primary_mode);
        }

        ZeroMemory(&display_device, sizeof(display_device));
        display_device.cb = sizeof(display_device);
    }

    return FALSE;
}

static BOOL MirrorCaptureFindTargetDevice(const char *device_string, DISPLAY_DEVICEA *target_device)
{
    DWORD device_index;

    ZeroMemory(target_device, sizeof(*target_device));
    target_device->cb = sizeof(*target_device);

    for (device_index = 0; EnumDisplayDevicesA(NULL, device_index, target_device, 0); ++device_index) {
        if (_stricmp(target_device->DeviceString, device_string) == 0) {
            return TRUE;
        }

        ZeroMemory(target_device, sizeof(*target_device));
        target_device->cb = sizeof(*target_device);
    }

    return FALSE;
}

static const char *MirrorCaptureDispCode(LONG code)
{
    switch (code) {
    case DISP_CHANGE_SUCCESSFUL:
        return "DISP_CHANGE_SUCCESSFUL";
    case DISP_CHANGE_RESTART:
        return "DISP_CHANGE_RESTART";
    case DISP_CHANGE_BADFLAGS:
        return "DISP_CHANGE_BADFLAGS";
    case DISP_CHANGE_BADPARAM:
        return "DISP_CHANGE_BADPARAM";
    case DISP_CHANGE_FAILED:
        return "DISP_CHANGE_FAILED";
    case DISP_CHANGE_BADMODE:
        return "DISP_CHANGE_BADMODE";
    case DISP_CHANGE_NOTUPDATED:
        return "DISP_CHANGE_NOTUPDATED";
    default:
        return "DISP_CHANGE_UNKNOWN";
    }
}

static BOOL MirrorCaptureApplyAttachState(
    const DISPLAY_DEVICEA *target_device,
    const DEVMODEA *primary_mode,
    BOOL attach)
{
    DEVMODEA devmode;
    LONG code;

    ZeroMemory(&devmode, sizeof(devmode));
    devmode.dmSize = sizeof(devmode);
    devmode.dmFields = DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT | DM_POSITION;
    StringCbCopyA((LPSTR)devmode.dmDeviceName, sizeof(devmode.dmDeviceName), target_device->DeviceName);

    devmode.dmBitsPerPel = primary_mode->dmBitsPerPel;
    devmode.dmPelsWidth = attach ? primary_mode->dmPelsWidth : 0;
    devmode.dmPelsHeight = attach ? primary_mode->dmPelsHeight : 0;
    devmode.dmPosition.x = attach ? primary_mode->dmPosition.x : 0;
    devmode.dmPosition.y = attach ? primary_mode->dmPosition.y : 0;

    code = ChangeDisplaySettingsExA(
        target_device->DeviceName,
        &devmode,
        NULL,
        CDS_UPDATEREGISTRY | CDS_NORESET,
        NULL);
    printf("ChangeDisplaySettingsEx(update): %s (%ld)\n", MirrorCaptureDispCode(code), code);
    if (code != DISP_CHANGE_SUCCESSFUL && code != DISP_CHANGE_RESTART) {
        return FALSE;
    }

    code = ChangeDisplaySettingsExA(NULL, NULL, NULL, 0, NULL);
    printf("ChangeDisplaySettingsEx(commit): %s (%ld)\n", MirrorCaptureDispCode(code), code);
    return (code == DISP_CHANGE_SUCCESSFUL || code == DISP_CHANGE_RESTART);
}

static int MirrorCaptureEscape(HDC dc, int escape_code, int input_bytes, const void *input_buffer, int output_bytes, void *output_buffer)
{
    return ExtEscape(dc, escape_code, input_bytes, (LPCSTR)input_buffer, output_bytes, (LPSTR)output_buffer);
}

static BOOL MirrorCaptureEnsureDirectory(const char *path)
{
    DWORD attributes;

    attributes = GetFileAttributesA(path);
    if (attributes != INVALID_FILE_ATTRIBUTES) {
        return (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    }

    if (CreateDirectoryA(path, NULL)) {
        return TRUE;
    }

    return GetLastError() == ERROR_ALREADY_EXISTS;
}

static BOOL MirrorCaptureQueryDeviceModeByName(const char *device_name, DEVMODEA *mode)
{
    ZeroMemory(mode, sizeof(*mode));
    mode->dmSize = sizeof(*mode);

    if (!EnumDisplaySettingsExA(device_name, ENUM_CURRENT_SETTINGS, mode, 0)) {
        return FALSE;
    }

    if (mode->dmPelsWidth == 0 || mode->dmPelsHeight == 0 || mode->dmBitsPerPel == 0) {
        return FALSE;
    }

    return TRUE;
}

static BOOL MirrorCaptureModeEquals(const DEVMODEA *left, const DEVMODEA *right)
{
    return left->dmPelsWidth == right->dmPelsWidth &&
           left->dmPelsHeight == right->dmPelsHeight &&
           left->dmBitsPerPel == right->dmBitsPerPel &&
           left->dmPosition.x == right->dmPosition.x &&
           left->dmPosition.y == right->dmPosition.y;
}

static uint64_t MirrorCaptureHashBytes(uint64_t seed, const void *buffer, size_t size)
{
    const BYTE *bytes;
    size_t index;

    bytes = (const BYTE *)buffer;
    for (index = 0; index < size; ++index) {
        seed ^= (uint64_t)bytes[index];
        seed *= (uint64_t)1099511628211ULL;
    }

    return seed;
}

static uint64_t MirrorCaptureHashDword(uint64_t seed, DWORD value)
{
    return MirrorCaptureHashBytes(seed, &value, sizeof(value));
}

static uint64_t MirrorCaptureHashLong(uint64_t seed, LONG value)
{
    return MirrorCaptureHashBytes(seed, &value, sizeof(value));
}

static uint64_t MirrorCaptureComputeTopologySignature(void)
{
    DISPLAY_DEVICEA display_device;
    DWORD device_index;
    DWORD active_count;
    uint64_t hash;

    hash = (uint64_t)1469598103934665603ULL;
    active_count = 0;

    ZeroMemory(&display_device, sizeof(display_device));
    display_device.cb = sizeof(display_device);

    for (device_index = 0; EnumDisplayDevicesA(NULL, device_index, &display_device, 0); ++device_index) {
        DEVMODEA mode;

        if ((display_device.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) == 0) {
            ZeroMemory(&display_device, sizeof(display_device));
            display_device.cb = sizeof(display_device);
            continue;
        }

#ifdef DISPLAY_DEVICE_MIRRORING_DRIVER
        if ((display_device.StateFlags & DISPLAY_DEVICE_MIRRORING_DRIVER) != 0) {
            ZeroMemory(&display_device, sizeof(display_device));
            display_device.cb = sizeof(display_device);
            continue;
        }
#endif

        ++active_count;

        hash = MirrorCaptureHashBytes(hash, display_device.DeviceName, strlen(display_device.DeviceName) + 1);
        hash = MirrorCaptureHashBytes(hash, display_device.DeviceString, strlen(display_device.DeviceString) + 1);
        hash = MirrorCaptureHashDword(hash, display_device.StateFlags & (DISPLAY_DEVICE_PRIMARY_DEVICE | DISPLAY_DEVICE_ATTACHED_TO_DESKTOP));

        if (MirrorCaptureQueryDeviceModeByName(display_device.DeviceName, &mode)) {
            hash = MirrorCaptureHashLong(hash, mode.dmPosition.x);
            hash = MirrorCaptureHashLong(hash, mode.dmPosition.y);
            hash = MirrorCaptureHashDword(hash, mode.dmPelsWidth);
            hash = MirrorCaptureHashDword(hash, mode.dmPelsHeight);
            hash = MirrorCaptureHashDword(hash, mode.dmBitsPerPel);
            hash = MirrorCaptureHashDword(hash, mode.dmDisplayFrequency);
            hash = MirrorCaptureHashDword(hash, mode.dmDisplayOrientation);
        }

        ZeroMemory(&display_device, sizeof(display_device));
        display_device.cb = sizeof(display_device);
    }

    hash = MirrorCaptureHashDword(hash, active_count);
    return hash;
}

static BOOL MirrorCaptureWriteBitmap24(
    const char *output_path,
    const BYTE *framebuffer,
    LONG width,
    LONG height,
    DWORD bit_count,
    LONG source_stride)
{
    FILE *stream;
    BITMAPFILEHEADER file_header;
    BITMAPINFOHEADER info_header;
    LONG output_stride;
    DWORD image_size;
    BYTE *row_buffer;
    LONG row_index;

    if (bit_count != 8 && bit_count != 16 && bit_count != 24 && bit_count != 32) {
        printf("Unsupported bit depth: %lu\n", bit_count);
        return FALSE;
    }

    output_stride = ((width * 3) + 3) & ~3L;
    image_size = (DWORD)(output_stride * height);
    row_buffer = (BYTE *)malloc((size_t)output_stride);
    if (row_buffer == NULL) {
        return FALSE;
    }

    stream = fopen(output_path, "wb");
    if (stream == NULL) {
        free(row_buffer);
        return FALSE;
    }

    ZeroMemory(&file_header, sizeof(file_header));
    ZeroMemory(&info_header, sizeof(info_header));

    file_header.bfType = 0x4D42;
    file_header.bfOffBits = sizeof(file_header) + sizeof(info_header);
    file_header.bfSize = file_header.bfOffBits + image_size;

    info_header.biSize = sizeof(info_header);
    info_header.biWidth = width;
    info_header.biHeight = height;
    info_header.biPlanes = 1;
    info_header.biBitCount = 24;
    info_header.biCompression = BI_RGB;
    info_header.biSizeImage = image_size;

    fwrite(&file_header, sizeof(file_header), 1, stream);
    fwrite(&info_header, sizeof(info_header), 1, stream);

    for (row_index = height - 1; row_index >= 0; --row_index) {
        const BYTE *src_row;
        LONG x;

        ZeroMemory(row_buffer, (size_t)output_stride);
        src_row = framebuffer + ((size_t)row_index * (size_t)source_stride);

        for (x = 0; x < width; ++x) {
            BYTE blue;
            BYTE green;
            BYTE red;

            switch (bit_count) {
            case 8:
                blue = src_row[x];
                green = src_row[x];
                red = src_row[x];
                break;

            case 16:
            {
                WORD pixel;

                pixel = ((const WORD *)src_row)[x];
                blue = (BYTE)((pixel & 0x1F) << 3);
                green = (BYTE)(((pixel >> 5) & 0x1F) << 3);
                red = (BYTE)(((pixel >> 10) & 0x1F) << 3);
                break;
            }

            case 24:
                blue = src_row[x * 3 + 0];
                green = src_row[x * 3 + 1];
                red = src_row[x * 3 + 2];
                break;

            default:
                blue = src_row[x * 4 + 0];
                green = src_row[x * 4 + 1];
                red = src_row[x * 4 + 2];
                break;
            }

            row_buffer[x * 3 + 0] = blue;
            row_buffer[x * 3 + 1] = green;
            row_buffer[x * 3 + 2] = red;
        }

        fwrite(row_buffer, (size_t)output_stride, 1, stream);
    }

    fclose(stream);
    free(row_buffer);
    return TRUE;
}

static BOOL MirrorCaptureSaveFrame(const MIRROR_CAPTURE_RUNTIME *runtime, DWORD frame_index)
{
    char output_path[MAX_PATH];
    LONG source_stride;

    if (runtime->mapped_framebuffer == 0 || runtime->frame_width <= 0 || runtime->frame_height <= 0 || runtime->bits_per_pixel == 0) {
        return FALSE;
    }

    if (!MirrorCaptureEnsureDirectory(runtime->config.output_dir)) {
        printf("Failed to create output directory: %s\n", runtime->config.output_dir);
        return FALSE;
    }

    StringCchPrintfA(output_path, MAX_PATH, "%s\\frame_%06lu.bmp", runtime->config.output_dir, frame_index);

    source_stride = (LONG)((((runtime->frame_width * runtime->bits_per_pixel) + 7) >> 3) + 3);
    source_stride &= ~3L;

    if (!MirrorCaptureWriteBitmap24(
            output_path,
            (const BYTE *)(ULONG_PTR)runtime->mapped_framebuffer,
            runtime->frame_width,
            runtime->frame_height,
            runtime->bits_per_pixel,
            source_stride)) {
        printf("Failed to write frame: %s\n", output_path);
        return FALSE;
    }

    printf("Saved %s\n", output_path);
    return TRUE;
}

static void MirrorCaptureDumpChangeSummary(const MIRROR_SCREENCHANGELIST *change_list)
{
    DWORD count;

    count = change_list->count;
    printf("Screen change count=%lu\n", count);
    if (count != 0) {
        const MIRROR_SCREENCHANGE_RECORD *record;

        record = &change_list->records[0];
        printf("First dirty rect=(%ld,%ld)-(%ld,%ld) srcType=%u\n",
            record->dst_left,
            record->dst_top,
            record->dst_right,
            record->dst_bottom,
            record->source_surface_type);
    }
}

static void MirrorCaptureResetChangeList(MIRROR_CAPTURE_RUNTIME *runtime)
{
    if (runtime->mapped_change_list != 0) {
        ((MIRROR_SCREENCHANGELIST *)(ULONG_PTR)runtime->mapped_change_list)->count = 0;
    }
}

static BOOL MirrorCaptureConfigurePointer(const MIRROR_CAPTURE_RUNTIME *runtime)
{
    int escape_code;
    int escape_result;

    escape_code = runtime->config.enable_draw_pointer ?
        MIRROR_ESCAPE_ENABLE_DRAW_POINTER :
        MIRROR_ESCAPE_DISENABLE_DRAW_POINTER;

    escape_result = MirrorCaptureEscape(
        runtime->mirror_dc,
        escape_code,
        0,
        NULL,
        0,
        NULL);

    if (escape_result <= 0) {
        printf("Pointer capture escape failed: code=0x%05x result=%d\n", escape_code, escape_result);
        return FALSE;
    }

    printf("Pointer capture %s via escape 0x%05x\n",
        runtime->config.enable_draw_pointer ? "enabled" : "disabled",
        escape_code);
    return TRUE;
}

static void MirrorCaptureReleaseSession(MIRROR_CAPTURE_RUNTIME *runtime)
{
    if (runtime->mirror_dc != NULL) {
        if (runtime->mapped_framebuffer != 0) {
            ULONG_PTR value;

            value = runtime->mapped_framebuffer;
            MirrorCaptureEscape(runtime->mirror_dc, MIRROR_ESCAPE_UNMAP_VIDEO_MEMORY, sizeof(value), &value, 0, NULL);
            runtime->mapped_framebuffer = 0;
        }

        if (runtime->mapped_change_list != 0) {
            ULONG_PTR value;

            value = runtime->mapped_change_list;
            MirrorCaptureEscape(runtime->mirror_dc, MIRROR_ESCAPE_UNMAP_SCREEN_CHANGE, sizeof(value), &value, 0, NULL);
            runtime->mapped_change_list = 0;
        }

        if (runtime->change_event != NULL) {
            ULONG_PTR event_handle;

            event_handle = (ULONG_PTR)runtime->change_event;
            MirrorCaptureEscape(runtime->mirror_dc, MIRROR_ESCAPE_DEL_SCREEN_CHANGE_EVENT, sizeof(event_handle), &event_handle, 0, NULL);
        }

        DeleteDC(runtime->mirror_dc);
        runtime->mirror_dc = NULL;
    }

    if (runtime->change_event != NULL) {
        CloseHandle(runtime->change_event);
        runtime->change_event = NULL;
    }
}

static BOOL MirrorCaptureSessionIsHealthy(const MIRROR_CAPTURE_RUNTIME *runtime)
{
    int dc_width;
    int dc_height;
    int dc_bpp;

    if (runtime->mirror_dc == NULL ||
        runtime->change_event == NULL ||
        runtime->mapped_framebuffer == 0 ||
        runtime->mapped_change_list == 0) {
        return FALSE;
    }

    dc_width = GetDeviceCaps(runtime->mirror_dc, HORZRES);
    dc_height = GetDeviceCaps(runtime->mirror_dc, VERTRES);
    dc_bpp = GetDeviceCaps(runtime->mirror_dc, BITSPIXEL);
    if (dc_width > 0 && dc_height > 0 && dc_bpp > 0) {
        if ((LONG)dc_width != runtime->frame_width ||
            (LONG)dc_height != runtime->frame_height ||
            (DWORD)dc_bpp != runtime->bits_per_pixel) {
            return FALSE;
        }
    }

    return TRUE;
}

static BOOL MirrorCaptureNeedsRestart(const MIRROR_CAPTURE_RUNTIME *runtime)
{
    DISPLAY_DEVICEA target_device;
    DEVMODEA primary_mode;
    DEVMODEA target_mode;
    uint64_t topology_signature;

    if (!MirrorCaptureSessionIsHealthy(runtime)) {
        return TRUE;
    }

    if (!MirrorCaptureFindPrimaryDisplay(&primary_mode)) {
        return TRUE;
    }

    if (!MirrorCaptureFindTargetDevice(runtime->config.device_string, &target_device)) {
        return TRUE;
    }

    topology_signature = MirrorCaptureComputeTopologySignature();
    if (topology_signature != runtime->topology_signature) {
        return TRUE;
    }

    if (_stricmp(target_device.DeviceName, runtime->target_device.DeviceName) != 0) {
        return TRUE;
    }

    if (!MirrorCaptureModeEquals(&primary_mode, &runtime->primary_mode)) {
        return TRUE;
    }

    if (MirrorCaptureQueryDeviceModeByName(target_device.DeviceName, &target_mode)) {
        if (!MirrorCaptureModeEquals(&target_mode, &runtime->target_mode)) {
            return TRUE;
        }
    } else if (runtime->config.attach_to_desktop) {
        return TRUE;
    }

    return FALSE;
}

static BOOL MirrorCaptureStartSession(MIRROR_CAPTURE_RUNTIME *runtime)
{
    DWORD version;
    DEVMODEA target_mode;
    BOOL have_target_mode;

    MirrorCaptureReleaseSession(runtime);

    if (!MirrorCaptureFindPrimaryDisplay(&runtime->primary_mode)) {
        printf("Failed to find primary display settings.\n");
        return FALSE;
    }

    if (!MirrorCaptureFindTargetDevice(runtime->config.device_string, &runtime->target_device)) {
        printf("Target mirror device not found: %s\n", runtime->config.device_string);
        return FALSE;
    }

    printf("Target device name: %s\n", runtime->target_device.DeviceName);
    printf("Target device string: %s\n", runtime->target_device.DeviceString);

    have_target_mode = MirrorCaptureQueryDeviceModeByName(runtime->target_device.DeviceName, &target_mode);
    if (runtime->config.attach_to_desktop) {
        if (!have_target_mode || !MirrorCaptureModeEquals(&target_mode, &runtime->primary_mode)) {
            if (!MirrorCaptureApplyAttachState(&runtime->target_device, &runtime->primary_mode, TRUE)) {
                return FALSE;
            }

            runtime->detach_when_done = TRUE;
            Sleep(1000);
            have_target_mode = MirrorCaptureQueryDeviceModeByName(runtime->target_device.DeviceName, &target_mode);
        }
    }

    if (have_target_mode) {
        runtime->target_mode = target_mode;
    } else {
        runtime->target_mode = runtime->primary_mode;
    }

    runtime->frame_width = runtime->target_mode.dmPelsWidth;
    runtime->frame_height = runtime->target_mode.dmPelsHeight;
    runtime->bits_per_pixel = runtime->target_mode.dmBitsPerPel;
    runtime->topology_signature = MirrorCaptureComputeTopologySignature();

    runtime->mirror_dc = CreateDCA("DISPLAY", runtime->target_device.DeviceName, NULL, NULL);
    if (runtime->mirror_dc == NULL) {
        printf("CreateDC failed for %s\n", runtime->target_device.DeviceName);
        MirrorCaptureReleaseSession(runtime);
        return FALSE;
    }

    version = 0;
    if (MirrorCaptureEscape(runtime->mirror_dc, MIRROR_ESCAPE_QUERY_VERSION, 0, NULL, sizeof(version), &version) > 0) {
        printf("Mirror escape version: 0x%08lx\n", version);
    } else {
        printf("ESCAPE_QUERY_VERSION failed.\n");
    }

    runtime->change_event = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (runtime->change_event == NULL) {
        printf("CreateEvent failed.\n");
        MirrorCaptureReleaseSession(runtime);
        return FALSE;
    }

    {
        ULONG_PTR event_handle;

        event_handle = (ULONG_PTR)runtime->change_event;
        if (MirrorCaptureEscape(
                runtime->mirror_dc,
                MIRROR_ESCAPE_HANDLE_SCREEN_CHANGE_EVENT,
                sizeof(event_handle),
                &event_handle,
                0,
                NULL) <= 0) {
            printf("ESCAPE_HANDLE_SCREEN_CHANGE_EVENT failed.\n");
            MirrorCaptureReleaseSession(runtime);
            return FALSE;
        }
    }

    if (MirrorCaptureEscape(
            runtime->mirror_dc,
            MIRROR_ESCAPE_MAP_VIDEO_MEMORY,
            0,
            NULL,
            sizeof(runtime->mapped_framebuffer),
            &runtime->mapped_framebuffer) <= 0 ||
        runtime->mapped_framebuffer == 0) {
        printf("ESCAPE_MAP_VIDEO_MEMORY failed.\n");
        MirrorCaptureReleaseSession(runtime);
        return FALSE;
    }

    if (MirrorCaptureEscape(
            runtime->mirror_dc,
            MIRROR_ESCAPE_MAP_SCREEN_CHANGE,
            0,
            NULL,
            sizeof(runtime->mapped_change_list),
            &runtime->mapped_change_list) <= 0 ||
        runtime->mapped_change_list == 0) {
        printf("ESCAPE_MAP_SCREEN_CHANGE failed.\n");
        MirrorCaptureReleaseSession(runtime);
        return FALSE;
    }

    if (!MirrorCaptureConfigurePointer(runtime)) {
        MirrorCaptureReleaseSession(runtime);
        return FALSE;
    }

    MirrorCaptureResetChangeList(runtime);
    printf("Capture geometry: %ldx%ld %lu-bpp\n", runtime->frame_width, runtime->frame_height, runtime->bits_per_pixel);
    return TRUE;
}

static BOOL MirrorCaptureRestartSession(MIRROR_CAPTURE_RUNTIME *runtime, DWORD *captured_frames)
{
    printf("Display configuration changed, rebuilding mirror capture session.\n");
    MirrorCaptureReleaseSession(runtime);

    while (!MirrorCaptureStopRequested()) {
        if (!MirrorCaptureStartSession(runtime)) {
            Sleep(1000);
            continue;
        }

        if (runtime->config.frame_limit != 0 && *captured_frames >= runtime->config.frame_limit) {
            return TRUE;
        }

        if (!MirrorCaptureSaveFrame(runtime, *captured_frames)) {
            MirrorCaptureReleaseSession(runtime);
            Sleep(1000);
            continue;
        }

        ++(*captured_frames);
        MirrorCaptureResetChangeList(runtime);
        return TRUE;
    }

    return FALSE;
}

static void MirrorCaptureCleanup(MIRROR_CAPTURE_RUNTIME *runtime)
{
    MirrorCaptureReleaseSession(runtime);

    if (runtime->detach_when_done) {
        DISPLAY_DEVICEA target_device;
        DEVMODEA primary_mode;
        BOOL have_target_device;
        BOOL have_primary_mode;

        have_target_device = MirrorCaptureFindTargetDevice(runtime->config.device_string, &target_device);
        if (!have_target_device) {
            target_device = runtime->target_device;
        }

        have_primary_mode = MirrorCaptureFindPrimaryDisplay(&primary_mode);
        if (!have_primary_mode) {
            primary_mode = runtime->primary_mode;
        }

        if (target_device.DeviceName[0] != '\0' && primary_mode.dmBitsPerPel != 0) {
            MirrorCaptureApplyAttachState(&target_device, &primary_mode, FALSE);
        }
    }
}

int MirrorCaptureMain(int argc, char **argv, const MIRROR_CAPTURE_CONFIG *defaults)
{
    MIRROR_CAPTURE_RUNTIME runtime;
    DWORD captured_frames;

    ZeroMemory(&runtime, sizeof(runtime));
    runtime.config = *defaults;
    runtime.detach_when_done = runtime.config.detach_on_exit;

    if (!MirrorCaptureApplyArgs(&runtime.config, argc, argv)) {
        MirrorCapturePrintUsage(&runtime.config);
        return 1;
    }

    SetConsoleCtrlHandler(MirrorCaptureCtrlHandler, TRUE);

    if (!MirrorCaptureStartSession(&runtime)) {
        MirrorCaptureCleanup(&runtime);
        return 1;
    }

    captured_frames = 0;
    if (!MirrorCaptureSaveFrame(&runtime, captured_frames)) {
        MirrorCaptureCleanup(&runtime);
        return 1;
    }

    ++captured_frames;
    MirrorCaptureResetChangeList(&runtime);

    while (!MirrorCaptureStopRequested()) {
        DWORD wait_result;
        MIRROR_SCREENCHANGELIST *change_list;

        if (runtime.config.frame_limit != 0 && captured_frames >= runtime.config.frame_limit) {
            break;
        }

        wait_result = WaitForSingleObject(runtime.change_event, runtime.config.wait_timeout_ms);
        if (wait_result == WAIT_FAILED) {
            printf("WaitForSingleObject failed: %lu\n", GetLastError());
            if (!MirrorCaptureRestartSession(&runtime, &captured_frames)) {
                break;
            }
            continue;
        }

        if (MirrorCaptureNeedsRestart(&runtime)) {
            if (!MirrorCaptureRestartSession(&runtime, &captured_frames)) {
                break;
            }
            continue;
        }

        if (wait_result == WAIT_TIMEOUT) {
            continue;
        }

        if (wait_result != WAIT_OBJECT_0) {
            printf("Unexpected wait result: %lu\n", wait_result);
            if (!MirrorCaptureRestartSession(&runtime, &captured_frames)) {
                break;
            }
            continue;
        }

        change_list = (MIRROR_SCREENCHANGELIST *)(ULONG_PTR)runtime.mapped_change_list;
        if (runtime.config.verbose && change_list != NULL) {
            MirrorCaptureDumpChangeSummary(change_list);
        }

        if (!MirrorCaptureSaveFrame(&runtime, captured_frames)) {
            if (!MirrorCaptureRestartSession(&runtime, &captured_frames)) {
                break;
            }
            continue;
        }

        ++captured_frames;
        MirrorCaptureResetChangeList(&runtime);
    }

    MirrorCaptureCleanup(&runtime);
    return 0;
}

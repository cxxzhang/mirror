#pragma once

#include <windows.h>

#if defined(_MSC_VER) && (_MSC_VER < 1600)
typedef signed __int64 int64_t;
typedef unsigned __int64 uint64_t;
#else
#include <stdint.h>
#endif

#define UNIREMOTELITE_MIRROR_HARDWARE_ID_W L"6F70361E-AD32-4D82-93A1-6F44F0B5B111"
#define UNIREMOTELITE_MIRROR_DEVICE_STRING_W L"UniRemoteLite Mirror Driver"
#define UNIREMOTELITE_MIRROR_SERVICE_NAME_W L"uniremotelitemirror"
#define UNIREMOTELITE_MIRROR_DISPLAY_DLL_W L"uniremotelitemirror"

#define UNIREMOTELITE_MIRROR_HARDWARE_ID_A "6F70361E-AD32-4D82-93A1-6F44F0B5B111"
#define UNIREMOTELITE_MIRROR_DEVICE_STRING_A "UniRemoteLite Mirror Driver"

#define MIRROR_ESCAPE_QUERY_VERSION 0x1F000
#define MIRROR_ESCAPE_MAP_VIDEO_MEMORY 0x1F001
#define MIRROR_ESCAPE_UNMAP_VIDEO_MEMORY 0x1F002
#define MIRROR_ESCAPE_MAP_SCREEN_CHANGE 0x1F003
#define MIRROR_ESCAPE_UNMAP_SCREEN_CHANGE 0x1F004
#define MIRROR_ESCAPE_HANDLE_SCREEN_CHANGE_EVENT 0x1F005
#define MIRROR_ESCAPE_DEL_SCREEN_CHANGE_EVENT 0x1F006
#define MIRROR_ESCAPE_ENABLE_DRAW_POINTER 0x1F007
#define MIRROR_ESCAPE_DISENABLE_DRAW_POINTER 0x1F008

typedef struct _MIRROR_SCREENCHANGE_RECORD {
    DWORD cb;
    WORD source_surface_type;
    WORD reserved0;
    LONG dst_left;
    LONG dst_top;
    LONG dst_right;
    LONG dst_bottom;
    int64_t src_rect_qw0;
    int64_t src_rect_qw1;
    uint64_t interrupt_time;
} MIRROR_SCREENCHANGE_RECORD;

typedef struct _MIRROR_SCREENCHANGELIST {
    DWORD max_records;
    volatile DWORD count;
    DWORD record_size;
    DWORD reserved0;
    BYTE reserved1[0x30];
    MIRROR_SCREENCHANGE_RECORD records[1];
} MIRROR_SCREENCHANGELIST;

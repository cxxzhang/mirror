#include "mirror_capture_common.h"
#include "mirror_capture_common.cpp"

int __cdecl main(int argc, char **argv)
{
    const MIRROR_CAPTURE_CONFIG config = {
        "UniRemoteLite Mirror Driver",
        "capture_probe_frames",
        5000,
        0,
        TRUE,
        FALSE,
        TRUE,
        TRUE
    };

    return MirrorCaptureMain(argc, argv, &config);
}

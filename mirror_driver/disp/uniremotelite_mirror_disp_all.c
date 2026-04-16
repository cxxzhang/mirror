#define UNIREMOTELITE_MIRROR_STATIC_HELPER 1
/* Keep the display driver modules in a single WDK compilation unit. */
#include "driver.c"
#include "palette.c"
#include "dirty.c"
#include "escape.c"
#include "pointer.c"
#include "pdev.c"

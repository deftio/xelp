/* layout_libview.c -- built with the library's settings (the defaults), so
   the mismatch tests can compare the application's sizeof(XELP) with it. */
#include <stddef.h>
#include "xelp.h"
size_t layout_lib_sizeof(void) { return sizeof(XELP); }

/* expect: error  match: _xelp_check_unum_max
   XELPUNUM_MAX does not match the width of XELPUNUM (unsigned long with
   UINT_MAX on an LP64 host).  The type-level check in xelp.c must reject it. */
#include <limits.h>
#define XELPNUM       long
#define XELPUNUM      unsigned long
#define XELPNUM_MAX   LONG_MAX
#define XELPNUM_MIN   LONG_MIN
#define XELPUNUM_MAX  UINT_MAX
#include "xelp.c"

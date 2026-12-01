/* expect: error  match: _xelp_check_num_max
   XELPNUM_MAX does not match the width of XELPNUM (long with int limits on
   an LP64 host).  The type-level check in xelp.c must reject it. */
#include <limits.h>
#define XELPNUM       long
#define XELPUNUM      unsigned long
#define XELPNUM_MAX   INT_MAX
#define XELPNUM_MIN   INT_MIN
#define XELPUNUM_MAX  ULONG_MAX
#include "xelp.c"

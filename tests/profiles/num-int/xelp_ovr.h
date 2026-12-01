/* XELPNUM overridden to int, as on parts where 32-bit arithmetic is costly. */
#include <limits.h>
#define XELPNUM       int
#define XELPUNUM      unsigned int
#define XELPNUM_MAX   INT_MAX
#define XELPNUM_MIN   INT_MIN
#define XELPUNUM_MAX  UINT_MAX

/* expect: error  match: too many arguments
   A 0.3.x callback (no XELP* argument) passed to XELP_SET_FN_EMCHG must be a hard
   compile error even in a permissive build without -Werror. */
#include "xelp.h"
extern void (*o)(int);
int main(void) { XELP x; XelpInit(&x, "t"); XELP_SET_FN_EMCHG(x, o); return 0; }

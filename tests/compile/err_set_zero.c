/* expect: error  match: called object
   Setters do not take 0 (the arity check calls the argument).  Use
   XELP_CLR_FN_OUT() to unbind a callback. */
#include "xelp.h"
int main(void) { XELP x; XelpInit(&x, "t"); XELP_SET_FN_OUT(x, 0); return 0; }

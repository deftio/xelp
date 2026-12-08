/* expect: error  match: mpPrompt
   A build without a CLI prompt (#undef XELP_CLI_PROMPT in xelp_ovr.h) has no
   prompt field, so the setter is a compile error, never a silent no-op (TIO-21). */
#include "xelpcfg.h"
#undef XELP_CLI_PROMPT
#include "xelp.h"
int main(void) { XELP x; XelpInit(&x, "t"); XELP_SET_VAL_CLI_PROMPT(x, "p>"); return 0; }

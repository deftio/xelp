/* expect: ok
   The per-instance prompt works in the default build, through the macro, a
   pointer to the instance, or the field itself (TIO-21). */
#include "xelp.h"
int main(void)
{
    XELP x, *p = &x;
    XelpInit(&x, "t");
    XELP_SET_VAL_CLI_PROMPT(x, "a>");
    XELP_SET_VAL_CLI_PROMPT(*p, "b>");
    x.mpPrompt = "c>";
    return x.mpPrompt[0] == 'c' ? 0 : 1;
}

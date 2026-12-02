// expect: ok
// From C++ the typed fields take nullptr directly, and the clear macros work.
#include "xelp.h"
static void out(XELP*, char) {}
int main()
{
    XELP x;
    XelpInit(&x, "t");
    XELP_SET_FN_OUT(x, &out);
    x.mpfOut = nullptr;
    XELP_SET_FN_OUT(x, &out);
    XELP_CLR_FN_OUT(x);
    return x.mpfOut == nullptr ? 0 : 1;
}

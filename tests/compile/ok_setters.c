/* expect: ok
   Every 0.4.0 setter accepts a correctly typed callback, by name or by
   address, and every XELP_CLR_FN_* clears.  Built as strict C89. */
#include "xelp.h"

static void out(XELP *x, char c)  { (void)x; (void)c; }
static void bk(XELP *x)           { (void)x; }
static void md(XELP *x, int m)    { (void)x; (void)m; }

int main(void)
{
    XELP x;
    XelpOutFn f = &out;
    XelpInit(&x, "t");
    XELP_SET_FN_OUT(x, &out);
    XELP_SET_FN_OUT(x, out);
    XELP_SET_FN_OUT(x, f);
    XELP_SET_FN_ERR(x, &out);
    XELP_SET_FN_THR(x, &out);
    XELP_SET_FN_EMCHG(x, &md);
    XELP_SET_FN_BKSP(x, &bk);
    XELP_SET_APP_PTR(x, &x);
    XELP_CLR_FN_OUT(x);
    XELP_CLR_FN_ERR(x);
    XELP_CLR_FN_THR(x);
    XELP_CLR_FN_EMCHG(x);
    XELP_CLR_FN_BKSP(x);
    XELP_SET_APP_PTR(x, 0);
    return XELP_GET_APP_PTR(x) == 0 ? 0 : 1;
}

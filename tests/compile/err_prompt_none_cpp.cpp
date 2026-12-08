// expect: error  match: setPrompt
// Without a CLI prompt, XelpCLI has no setPrompt(): a compile error, never a
// silent no-op (TIO-21).
#include "xelpcfg.h"
#undef XELP_CLI_PROMPT
#include "XelpCLI.h"
int main() { XelpCLI c; c.setPrompt("p>"); return 0; }

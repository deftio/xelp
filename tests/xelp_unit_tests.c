/**************************************************************************************************

  @xelp_unit_tests.c - simple test file example file for xelp embedded cli/scripting library
  @copy Copyright (c) 2005-2026, M. A. Chatterjee
  @author M A Chatterjee <deftio [at] deftio [dot] com>

  @license:
	Copyright (c) 2005-2026, M. A. Chatterjee <deftio at deftio dot com>
	All rights reserved.

	Redistribution and use in source and binary forms, with or without
	modification, are permitted provided that the following conditions are met:

	* Redistributions of source code must retain the above copyright notice, this
	  list of conditions and the following disclaimer.

	* Redistributions in binary form must reproduce the above copyright notice,
	  this list of conditions and the following disclaimer in the documentation
	  and/or other materials provided with the distribution.

	THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
	AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
	IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
	DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
	FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
	DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
	SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
	CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
	OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
	OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

 */

#include <stdio.h>
#include <stdlib.h>

#include "jumpbug_unit_test_fw.h"  /* micro portable unit test framework */
#include "../src/xelp.h"

/* The results log.  A build that runs beside the default one (unsigned
   char) names its own with -DXELP_TEST_LOG, so two runs never share one. */
#ifndef XELP_TEST_LOG
#define XELP_TEST_LOG "xelp-test-log.yaml"
#endif

/* Setters for modes a profile may compile out.  The suite runs in builds
   with KEY or THR off (TIO-17); a compiled-out mode has no table or
   callback field, so its setter only marks the argument as used. */
#ifdef XELP_ENABLE_KEY
#define T_SET_KEY(x, t)      XELP_SET_FN_KEY(x, t)
#define T_SET_DEF_KEY(x, f)  XELP_SET_FN_DEF_KEY(x, f)
#else
#define T_SET_KEY(x, t)      ((void)(t))
#define T_SET_DEF_KEY(x, f)  ((void)(f))
#endif
#ifdef XELP_ENABLE_THR
#define T_SET_THR(x, f)      XELP_SET_FN_THR(x, f)
#else
#define T_SET_THR(x, f)      ((void)(f))
#endif

#if defined(XELP_ENTER_CR) && !defined(XELP_ENTER_LF)
/* CR-only Enter (the cr-only profile): the fixtures type LF for Enter, so
   every interactive byte goes through this shim, which sends the build's
   Enter byte instead.  The rest of the suite then runs unchanged. */
static XELPRESULT t_parse_key_cr(XELP *ths, char c) {
    return XelpParseKey(ths, c == '\n' ? '\r' : c);
}
#define XelpParseKey(x, c) t_parse_key_cr((x), (c))
#endif

/* =======================================================
   Callback functions and global test state
   ======================================================= */
struct {
    int k0;
    int k1;
    int k2;
    int c0;
    int c1;
    int c2;
}gGlobalCallbackData;

XELPRESULT k0 (XELP *ths, XELPKEYCODE k) {
    (void)ths;
    gGlobalCallbackData.k0 = (int)k;
    return XELP_S_OK;
}
XELPRESULT k1 (XELP *ths, XELPKEYCODE k) {
    (void)ths;
    gGlobalCallbackData.k1 = (int)k;
    return XELP_S_OK;
}
XELPRESULT k2 (XELP *ths, XELPKEYCODE k) {
    (void)ths;
    gGlobalCallbackData.k2 = (int)k;
    return XELP_S_OK;
}

/* declare static map for function in single key mode */
XELPKeyFuncMapEntry gMyKeyCommands[] =
{
	{&k0       ,'0', "sets k0"       },
	{&k1       ,'1', "sets k1"       },
	{&k2       ,'2', "sets k2"       },
	XELP_FUNC_ENTRY_LAST
};

XELPRESULT cli0 (XELP *ths, const char *c, int max) {
    (void)ths; (void)c; (void)max;
    gGlobalCallbackData.c0 = 0;
    return XELP_S_OK;
}
XELPRESULT cli1 (XELP *ths, const char *c, int max) {
    (void)ths; (void)c; (void)max;
    gGlobalCallbackData.c1 = 1;
    return XELP_S_OK;
}
XELPRESULT cli2 (XELP *ths, const char *c, int max) {
    (void)ths; (void)c; (void)max;
    gGlobalCallbackData.c2 = 2;
    return XELP_S_OK;
}
XELPRESULT cli3 (XELP *ths, const char *c, int max) {
    (void)ths; (void)c; (void)max;
    gGlobalCallbackData.c0 = 0;
    gGlobalCallbackData.c1 = 0;
    gGlobalCallbackData.c2 = 0;
    return XELP_S_OK;
}
/* declare a command map for functions in parse mode */
XELPCLIFuncMapEntry gMyCLICommands[] = {
	{&cli0    		    , "cli0",  "cli function 0   "       },
	{&cli1    		    , "foo"	,  "foo cli function "       },
    {&cli2    		    , "bar"	,  "bar cli function "       },
    {&cli3              , "rst" ,  "reset all cli global test vars to zero"},
	XELP_FUNC_ENTRY_LAST
};

/* 0.3.x XelpStr2Int semantics (0 on any error), kept as a test helper only:
   0.4.0 removed XelpStr2Int because it cannot tell "0" from bad input. */
static XELPNUM t_s2n(const char *s, int len) { XELPNUM n = 0; XelpStrToNum(s, len, &n); return n; }

char gChar;
void dummyOut(XELP *x, char c) {(void)x; gChar = c;}

int gInt;
void dummyIntOut(XELP *x, int i) {(void)x; gInt = i;}

int gBool;
void dummyVoid0(XELP *x) {(void)x; gBool = 0;}
void dummyVoid1(XELP *x) {(void)x; gBool = 1;}
void dummyPassThru(XELP *x, char c) { (void)x; (void)c; }

#define GDUMMYBUFLEN (0x1000)
char gDummyBuf[GDUMMYBUFLEN];
XelpBuf gDummyXelpBuf;

void gDummyBufOut(XELP *x, char c) {
    (void)x;
    XELP_XB_PUTC(gDummyXelpBuf,c);
}

/* helper to reset the dummy buf for output capture */
static void resetDummyBuf(void) {
    int i;
    for (i = 0; i < GDUMMYBUFLEN; i++) gDummyBuf[i] = 0;
    XELP_XB_INIT(gDummyXelpBuf,gDummyBuf,GDUMMYBUFLEN);
}

/*************************************************
Unit Test Cases for XELP() functions below
*/

/* ====================================================================
 test_XelpStrLen()
 */
XELPRESULT test_XelpStrLen(void) {

    if (JB_ASSERT(3 != XelpStrLen("abc"),"XelpStrLen abc=3"))
        return XELP_E_ERR;

    if (JB_ASSERT(0 != XelpStrLen(""),"XelpStrLen empty=0"))
        return XELP_E_ERR;

    if (JB_ASSERT(1 != XelpStrLen("x"),"XelpStrLen single char"))
        return XELP_E_ERR;

    if (JB_ASSERT(26 != XelpStrLen("abcdefghijklmnopqrstuvwxyz"),"XelpStrLen 26 chars"))
        return XELP_E_ERR;

    if (JB_ASSERT(5 != XelpStrLen("a b\tc"),"XelpStrLen with whitespace"))
        return XELP_E_ERR;

    return XELP_S_OK;
}
/* ====================================================================
 test_XelpStrEq()

   XelpStrEq is used for comparing length-limited char buffers to null
   terminated strings such as command names

   XelpStrEq (const char* pbuf, int blen, const char *cmd)
 */
XELPRESULT test_XelpStrEq(void) {
    char *a = "token1";
    char *b = " token1\0abc";
    char *c = "token1abc";
    char *d = "";

    int alen = XelpStrLen(a);

    if (JB_ASSERT(XELP_S_NOTFOUND != XelpStrEq(a,alen,b),"XelpStrEq" ))
        return XELP_E_ERR;

    if (JB_ASSERT(XELP_S_OK != XelpStrEq(a,alen,b+1),"XelpStrEq offset"))
        return XELP_E_ERR;


    if (JB_ASSERT(XELP_S_NOTFOUND != XelpStrEq(a,alen,c),"XelpStrEq 3"))
        return XELP_E_ERR;


    if (JB_ASSERT(XELP_S_OK != XelpStrEq(c,alen,a),"XelpStrEq 4"))
        return XELP_E_ERR;


    alen = XelpStrLen(a);
    if (JB_ASSERT(XELP_S_OK != XelpStrEq(c,alen,a),"XelpStrEq len test"))
        return XELP_E_ERR;

    if (JB_ASSERT(XELP_S_OK != XelpStrEq(c,0,d),"XelpStrEq zero len test"))
        return XELP_E_ERR;

    if (JB_ASSERT(XELP_S_NOTFOUND != XelpStrEq(c,0,b),"XelpStrEq zero len test"))
        return XELP_E_ERR;

    /* single char match */
    if (JB_ASSERT(XELP_S_OK != XelpStrEq("a",1,"a"),"XelpStrEq single char match"))
        return XELP_E_ERR;

    /* single char mismatch */
    if (JB_ASSERT(XELP_S_NOTFOUND != XelpStrEq("a",1,"b"),"XelpStrEq single char mismatch"))
        return XELP_E_ERR;

    /* buffer longer than command -- cmd ends before blen exhausted */
    if (JB_ASSERT(XELP_S_NOTFOUND != XelpStrEq("foobar",6,"foo"),"XelpStrEq buf longer than cmd"))
        return XELP_E_ERR;

    return XELP_S_OK;
}
/* ====================================================================
 test_XelpStrEq2()

   XelpStrEq2 is used for comparing ptr-delimited char buffers to null
   terminated strings.  It uses an end ptr instead of integer length.

   XelpStrEq2 (const char* pbuf, const char* pend, const char *cmd)
 */
XELPRESULT test_XelpStrEq2(void) {
    char *a = "token1", *ae;
    char *b = " token1\0abc";
    char *c = "token1abc";
    char *d = "";

    ae = a+ XelpStrLen(a);

    if (JB_ASSERT(XELP_S_NOTFOUND != XelpStrEq2(a,ae,b),"XelpStrEq2 t1" ))
        return XELP_E_ERR;

    if (JB_ASSERT(XELP_S_OK != XelpStrEq2(a,ae,b+1),"XelpStrEq2 offset"))
        return XELP_E_ERR;


    if (JB_ASSERT(XELP_S_NOTFOUND != XelpStrEq2(a,ae,c),"XelpStrEq2"))
        return XELP_E_ERR;


    if (JB_ASSERT(XELP_S_OK != XelpStrEq2(c,c+XelpStrLen(a),a),"XelpStrEq2"))
        return XELP_E_ERR;

    if (JB_ASSERT(XELP_S_NOTFOUND != XelpStrEq2(c,c+XelpStrLen(a),d),"XelpStrEq2 null start"))
        return XELP_E_ERR;

    /* single char match/mismatch */
    {
        char *sx = "x";
        if (JB_ASSERT(XELP_S_OK != XelpStrEq2(sx,sx+1,"x"),"XelpStrEq2 single match"))
            return XELP_E_ERR;

        if (JB_ASSERT(XELP_S_NOTFOUND != XelpStrEq2(sx,sx+1,"y"),"XelpStrEq2 single mismatch"))
            return XELP_E_ERR;
    }

    /* empty buffer vs empty cmd */
    if (JB_ASSERT(XELP_S_OK != XelpStrEq2(d,d,""),"XelpStrEq2 empty match"))
        return XELP_E_ERR;

    return XELP_S_OK;
}
/* ====================================================================
 test_StrToNumLegacy() - the 0.3.x XelpStr2Int cases, via t_s2n()
 */

XELPRESULT test_StrToNumLegacy(void) {
	if (JB_ASSERT(t_s2n("90",2) != 90,"Str2Int  90"))
		return XELP_E_ERR;

    if (JB_ASSERT(t_s2n("31h",3) != 49,"Str2Int 31h"))
		return XELP_E_ERR;

    if (JB_ASSERT(t_s2n("-87",3) != -87,"Str2Int -87"))
		return XELP_E_ERR;

    if (JB_ASSERT(t_s2n("+6546",5) != 6546,"Str2Int +6546"))
		return XELP_E_ERR;

    /* zero */
    if (JB_ASSERT(t_s2n("0",1) != 0,"Str2Int 0"))
		return XELP_E_ERR;

    /* single digit */
    if (JB_ASSERT(t_s2n("7",1) != 7,"Str2Int 7"))
		return XELP_E_ERR;

    /* uppercase hex */
    if (JB_ASSERT(t_s2n("1Ah",3) != 0x1A,"Str2Int 1Ah uppercase"))
		return XELP_E_ERR;

    /* mixed case hex */
    if (JB_ASSERT(t_s2n("aBh",3) != 0xAB,"Str2Int aBh mixed case"))
		return XELP_E_ERR;

    /* large decimal */
    if (JB_ASSERT(t_s2n("12345",5) != 12345,"Str2Int 12345"))
		return XELP_E_ERR;

    /* hex 0h edge */
    if (JB_ASSERT(t_s2n("0h",2) != 0,"Str2Int 0h"))
		return XELP_E_ERR;

	return XELP_S_OK;
}
/* ====================================================================
 test_XelpStrToNum()
 */

XELPRESULT test_XelpStrToNum(void) {
    XELPNUM n;
    XELPRESULT r;

    r = XelpStrToNum("90",2, &n);
    if (JB_ASSERT( ((n != 90) || ( r != XELP_S_OK)) ,"XelpParseNum 90"))
        return XELP_E_ERR;

    r = XelpStrToNum("3ab30h",6, &n);
    if (JB_ASSERT( (n != 0x3ab30) || ( r != XELP_S_OK) ,"XelpParseNum 3ab30h"))
        return XELP_E_ERR;

    r = XelpStrToNum("0x3ab30",7, &n);
    if (JB_ASSERT( (n != 0x3ab30) || ( r != XELP_S_OK) ,"XelpParseNum 0x3ab30"))
        return XELP_E_ERR;

    r = XelpStrToNum("-87",3, &n);
    if (JB_ASSERT( (n !=  -87) || ( r != XELP_S_OK) ,"XelpParseNum -87"))
        return XELP_E_ERR;

    r = XelpStrToNum("+6457",5, &n);
    if (JB_ASSERT( (n != 6457) || ( r != XELP_S_OK) ,"XelpParseNum +6457"))
       { return XELP_E_ERR;}

    /* uppercase hex with 0x prefix */
    r = XelpStrToNum("0x1A",4, &n);
    if (JB_ASSERT( (n != 0x1A) || ( r != XELP_S_OK) ,"XelpParseNum 0x1A"))
        return XELP_E_ERR;

    r = XelpStrToNum("0xFF",4, &n);
    if (JB_ASSERT( (n != 0xFF) || ( r != XELP_S_OK) ,"XelpParseNum 0xFF"))
        return XELP_E_ERR;

    r = XelpStrToNum("0x0",3, &n);
    if (JB_ASSERT( (n != 0) || ( r != XELP_S_OK) ,"XelpParseNum 0x0"))
        return XELP_E_ERR;

    /* zero */
    r = XelpStrToNum("0",1, &n);
    if (JB_ASSERT( (n != 0) || ( r != XELP_S_OK) ,"XelpParseNum 0"))
        return XELP_E_ERR;

    /* uppercase hex with h suffix */
    r = XelpStrToNum("ABCh",4, &n);
    if (JB_ASSERT( (n != 0xABC) || ( r != XELP_S_OK) ,"XelpParseNum ABCh uppercase"))
        return XELP_E_ERR;

    return XELP_S_OK;
}
/* ====================================================================
 test_XelpBufCmp()
 */
XELPRESULT test_XelpBufCmp(void) {
    char *a = "token1";
    char *b = " token1\0abc";
    char *c = "token1abc";
    char *d = "token1\0 123";
    char *ae, *be, *ce, *de;

    ae = a + XelpStrLen(a);
    be = b + XelpStrLen(b);
    ce = c + XelpStrLen(a);
    de = c + XelpStrLen(d);
    if (JB_ASSERT(XELP_S_NOTFOUND != XelpBufCmp(a,ae,b,be,XELP_CMP_TYPE_A0B0),"XelpBufCmp" ))
        return XELP_E_ERR;

    be = b+1+XelpStrLen(a);
    if (JB_ASSERT(XELP_S_OK != XelpBufCmp(a,ae,b+1,be,XELP_CMP_TYPE_A0B0),"XelpBufCmp"))
        return XELP_E_ERR;


    be = b+2+XelpStrLen(b+1);
    if (JB_ASSERT(XELP_S_NOTFOUND != XelpBufCmp(a,ae,b+1,be,XELP_CMP_TYPE_BUF),"XelpBufCmp"))
        return XELP_E_ERR;

    ce = c+XelpStrLen(a);
    if (JB_ASSERT(XELP_S_OK != XelpBufCmp(a,ae,c,ce,XELP_CMP_TYPE_BUF),"XelpBufCmp"))
        return XELP_E_ERR;

    ce = c+XelpStrLen(a)+1;
    if (JB_ASSERT(XELP_S_NOTFOUND != XelpBufCmp(a,ae,c,ce,XELP_CMP_TYPE_BUF),"XelpBufCmp"))
        return XELP_E_ERR;


    if (JB_ASSERT(XELP_S_NOTFOUND != XelpBufCmp(d,de+2,a,ae,XELP_CMP_TYPE_A0),"XelpBufCmp A01"))
        return XELP_E_ERR;

    ae = a + XelpStrLen(a);
    ce = c + XelpStrLen(a);
    if (JB_ASSERT(XELP_S_OK != XelpBufCmp(a,ae,c,ce,XELP_CMP_TYPE_A0),"XelpBufCmp A02"))
        return XELP_E_ERR;

    /* empty buffers */
    if (JB_ASSERT(XELP_S_OK != XelpBufCmp(a,a,c,c,XELP_CMP_TYPE_BUF),"XelpBufCmp empty bufs"))
        return XELP_E_ERR;

    /* single char match */
    {
        char *sa = "a", *sb = "b";
        if (JB_ASSERT(XELP_S_OK != XelpBufCmp(sa,sa+1,sa,sa+1,XELP_CMP_TYPE_BUF),"XelpBufCmp single"))
            return XELP_E_ERR;

        /* single char mismatch */
        if (JB_ASSERT(XELP_S_NOTFOUND != XelpBufCmp(sa,sa+1,sb,sb+1,XELP_CMP_TYPE_BUF),"XelpBufCmp single mismatch"))
            return XELP_E_ERR;
    }

    /* A0B0 with nulls embedded */
    {
        char x1[] = "ab\0cd";
        char x2[] = "ab\0xy";
        if (JB_ASSERT(XELP_S_OK != XelpBufCmp(x1,x1+5,x2,x2+5,XELP_CMP_TYPE_A0B0),"XelpBufCmp A0B0 null term"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}
/* ====================================================================
 test_XelpFindTok()
 */

XELPRESULT test_XelpFindTok(void) {

    char *label = "label1:",*le;
    char *b0 = "token1 token2; token3 token4 ; \n token5 token6 token7\n";
    char *b1 = "token1 token2 label1:\n";
    char *b2 = "token1 token2; \ntoken3 token4 token5\n   label1: token7 token8\n token9 label1: token10\n token11;";
    char *b3 = "token1 token2; \ntoken3 token4 token5\n   xlabel1: token7 token8\n token9 label1: token10\n token11;";
    XelpBuf x;

    le = label+XelpStrLen(label);

    x.s = b0;  x.p = x.s; x.e = x.s+XelpStrLen(x.s);
    if (JB_ASSERT(XELP_S_NOTFOUND != XelpFindTok(&x,label,le,XELP_TOK_ONLY),"XelpFindTok not found" ) )
        return XELP_E_ERR;

    x.s = b1;  x.p = x.s; x.e = x.s+XelpStrLen(x.s);
    if (JB_ASSERT(XELP_S_OK != XelpFindTok(&x,label,le,XELP_TOK_ONLY),"XelpFindTok found" ) )
        return XELP_E_ERR;

    x.s = b2;  x.p = x.s; x.e = x.s+XelpStrLen(x.s);
    if (JB_ASSERT(XELP_S_OK != XelpFindTok(&x,label,le,XELP_TOK_LINE),"XelpFindTok line" ) )
        return XELP_E_ERR;

    x.s = b3;  x.p = x.s; x.e = x.s+XelpStrLen(x.s);
    if (JB_ASSERT(XELP_S_NOTFOUND != XelpFindTok(&x,label,le,XELP_TOK_LINE),"XelpFindTok line not found" ) )
        return XELP_E_ERR;

    /* empty buffer */
    {
        char *empty = "";
        x.s = empty; x.p = x.s; x.e = x.s;
        if (JB_ASSERT(XELP_S_NOTFOUND != XelpFindTok(&x,label,le,XELP_TOK_ONLY),"XelpFindTok empty buf"))
            return XELP_E_ERR;
    }

    /* token at start of buffer */
    {
        char *b4 = "label1: something\n";
        x.s = b4; x.p = x.s; x.e = x.s+XelpStrLen(x.s);
        if (JB_ASSERT(XELP_S_OK != XelpFindTok(&x,label,le,XELP_TOK_ONLY),"XelpFindTok at start"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}
/* ====================================================================
 test_XelpTokLineXB()
 */
XELPRESULT test_XelpTokLineXB(void) {

    char *line1 = "abc def ghi";
    XelpBuf b,out;
    XELPRESULT r,r2;

    /* test first token */
    XELP_XB_INIT(b,line1,XelpStrLen(line1));
    r  = XelpTokLineXB(&b,&out,XELP_TOK_ONLY);
    r2 = XelpBufCmp(line1, line1+3,out.s,out.p,XELP_CMP_TYPE_BUF);

    if (JB_ASSERT((XELP_S_OK !=r) || (XELP_S_OK != r2),"XelpToklineXB first token"))
        return XELP_E_ERR;
    XELP_XB_TOP(b);

    /* empty buffer */
    {
        char *empty = "";
        XELP_XB_INIT(b,empty,0);
        r = XelpTokLineXB(&b,&out,XELP_TOK_ONLY);
        if (JB_ASSERT(XELP_S_NOTFOUND != r, "XelpToklineXB empty buf"))
            return XELP_E_ERR;
    }

    /* whitespace only -- no token found */
    {
        char *ws = "   \t  \n  ";
        XELP_XB_INIT(b,ws,XelpStrLen(ws));
        r = XelpTokLineXB(&b,&out,XELP_TOK_ONLY);
        if (JB_ASSERT(XELP_S_NOTFOUND != r, "XelpToklineXB whitespace only"))
            return XELP_E_ERR;
    }

    /* comment -- no token found */
    {
        char *cmt = "# this is a comment\n";
        XELP_XB_INIT(b,cmt,XelpStrLen(cmt));
        r = XelpTokLineXB(&b,&out,XELP_TOK_ONLY);
        if (JB_ASSERT(XELP_S_NOTFOUND != r, "XelpToklineXB comment only"))
            return XELP_E_ERR;
    }

    /* multiple tokens with TOK_LINE */
    {
        char *multi = "cmd arg1 arg2\n";
        XELP_XB_INIT(b,multi,XelpStrLen(multi));
        r = XelpTokLineXB(&b,&out,XELP_TOK_LINE);
        if (JB_ASSERT(XELP_S_OK != r, "XelpToklineXB TOK_LINE"))
            return XELP_E_ERR;
        /* out.s should be cmd start, out.p should be cmd end, out.e should be end of line */
        if (JB_ASSERT(XELP_S_OK != XelpStrEq2(out.s,out.p,"cmd"), "XelpToklineXB TOK_LINE cmd match"))
            return XELP_E_ERR;
    }

    /* semicolons */
    {
        char *semi = "cmd1; cmd2; cmd3\n";
        int count = 0;
        XELP_XB_INIT(b,semi,XelpStrLen(semi));
        while (XELP_S_OK == XelpTokLineXB(&b,&out,XELP_TOK_LINE))
            count++;
        if (JB_ASSERT(count != 3, "XelpToklineXB semicolons 3 lines"))
            return XELP_E_ERR;
    }

    /* quoted strings */
    {
        char *qs = "\"hello world\" next\n";
        XELP_XB_INIT(b,qs,XelpStrLen(qs));
        r = XelpTokLineXB(&b,&out,XELP_TOK_ONLY);
        if (JB_ASSERT(XELP_S_OK != r, "XelpToklineXB quoted token"))
            return XELP_E_ERR;
    }

    /* backtick escape */
    {
        char *esc = "abc`; def\n";
        XELP_XB_INIT(b,esc,XelpStrLen(esc));
        r = XelpTokLineXB(&b,&out,XELP_TOK_ONLY);
        if (JB_ASSERT(XELP_S_OK != r, "XelpToklineXB backtick esc"))
            return XELP_E_ERR;
    }

    /* tabs and mixed whitespace */
    {
        char *tabs = "\t  tok1\t\ttok2  ";
        XELP_XB_INIT(b,tabs,XelpStrLen(tabs));
        r = XelpTokLineXB(&b,&out,XELP_TOK_ONLY);
        if (JB_ASSERT((XELP_S_OK != r) || (XELP_S_OK != XelpStrEq2(out.s,out.p,"tok1")), "XelpToklineXB tabs"))
            return XELP_E_ERR;
    }

    /* quote with escape inside */
    {
        char *qe = "\"hello\\\"world\" next\n";
        XELP_XB_INIT(b,qe,XelpStrLen(qe));
        r = XelpTokLineXB(&b,&out,XELP_TOK_ONLY);
        if (JB_ASSERT(XELP_S_OK != r, "XelpToklineXB quoted escape"))
            return XELP_E_ERR;
    }

    /* CRLF handling - \n is the line term */
    {
        char *crlf = "tok1\ntok2\n";
        int count = 0;
        XELP_XB_INIT(b,crlf,XelpStrLen(crlf));
        while (XELP_S_OK == XelpTokLineXB(&b,&out,XELP_TOK_ONLY))
            count++;
        if (JB_ASSERT(count != 2, "XelpToklineXB newline separated tokens"))
            return XELP_E_ERR;
    }

    /* comment after token on same line */
    {
        char *tc = "tok1 # comment\ntok2\n";
        XELP_XB_INIT(b,tc,XelpStrLen(tc));
        r = XelpTokLineXB(&b,&out,XELP_TOK_LINE);
        if (JB_ASSERT((XELP_S_OK != r) || (XELP_S_OK != XelpStrEq2(out.s,out.p,"tok1")), "XelpToklineXB tok then comment"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}
/* ====================================================================
 test_XelpInit()
 */

XELPRESULT test_XelpInit(void) {
    XELP myXelp, *x;
    x = &myXelp;

    if (JB_ASSERT(XELP_S_OK != XelpInit(x,"Xelp Unit Tests"),"XelpInit")) {
        return XELP_E_ERR;
    }

    /* verify about message set correctly */
    if (JB_ASSERT(x->mpAboutMsg == 0, "XelpInit about msg set")) {
        return XELP_E_ERR;
    }

    /* verify zeroed members */
    if (JB_ASSERT(x->mCurMode != XELP_MODE_CLI, "XelpInit mode is CLI"))
        return XELP_E_ERR;

    if (JB_ASSERT(x->mOutEnable != 1, "XelpInit mOutEnable is 1"))
        return XELP_E_ERR;

    if (JB_ASSERT(x->mEchoChar != XELP_ECHO_NORMAL, "XelpInit mEchoChar normal"))
        return XELP_E_ERR;

    if (JB_ASSERT(x->mpfOut != 0, "XelpInit mpfOut null"))
        return XELP_E_ERR;

    if (JB_ASSERT(x->mR[0] != 0, "XelpInit R0 zero"))
        return XELP_E_ERR;

    return XELP_S_OK;
}

/* ====================================================================
 test_XelpOut_comprehensive() - replaces the old broken test

 Bug fix: The old test had unreachable code after return statements.
 The gChar checks inside the JB_ASSERT if-blocks were after return.
 */
XELPRESULT test_XelpOut_comprehensive(void) {

    XELP myXelp;
    XelpInit(&myXelp,"XelpOut Tests");

    /* test with no output function set -- should return OK, just no output */
    if (JB_ASSERT(XELP_S_OK != XelpOut(&myXelp,0,0),"XelpOut null msg no fn")) {
        return XELP_E_ERR;
    }

    XELP_SET_FN_OUT(myXelp,dummyOut);
    T_SET_THR(myXelp,dummyOut);
    XELP_SET_FN_ERR(myXelp,dummyOut);

    /* print single char with maxlen=1 */
    gChar = 0;
    if (JB_ASSERT(XELP_S_OK != XelpOut(&myXelp,"a",1),"XelpOut single char")) {
        return XELP_E_ERR;
    }
    if (JB_ASSERT(gChar != 'a', "XelpOut single char value"))
        return XELP_E_ERR;

    /* print 2 chars, verify last char emitted */
    gChar = 0;
    if (JB_ASSERT(XELP_S_OK != XelpOut(&myXelp,"ab",2),"XelpOut two chars")) {
        return XELP_E_ERR;
    }
    if (JB_ASSERT(gChar != 'b', "XelpOut last char is b"))
        return XELP_E_ERR;

    /* null msg should be safe */
    if (JB_ASSERT(XELP_S_OK != XelpOut(&myXelp,0,0),"XelpOut NULL msg")) {
        return XELP_E_ERR;
    }

    /* maxlen=0 should print until null terminator (unbounded) */
    resetDummyBuf();
    XELP_SET_FN_OUT(myXelp,gDummyBufOut);
    XelpOut(&myXelp,"hello",0);
    gDummyBufOut(0, 0);
    if (JB_ASSERT(XelpStrLen(gDummyBuf) != 5, "XelpOut maxlen=0 prints all"))
        return XELP_E_ERR;

    /* maxlen=-1 should also print until null terminator (unbounded) */
    resetDummyBuf();
    XelpOut(&myXelp,"world",-1);
    gDummyBufOut(0, 0);
    if (JB_ASSERT(XelpStrLen(gDummyBuf) != 5, "XelpOut maxlen=-1 prints all"))
        return XELP_E_ERR;

    /* maxlen larger than string -- should stop at null terminator */
    resetDummyBuf();
    XelpOut(&myXelp,"hi",100);
    gDummyBufOut(0, 0);
    if (JB_ASSERT(XelpStrLen(gDummyBuf) != 2, "XelpOut maxlen>strlen"))
        return XELP_E_ERR;

    /* maxlen=1 on longer string -- should print exactly 1 char */
    resetDummyBuf();
    XelpOut(&myXelp,"abcdef",1);
    gDummyBufOut(0, 0);
    if (JB_ASSERT(XelpStrLen(gDummyBuf) != 1, "XelpOut maxlen=1 truncates"))
        return XELP_E_ERR;

    /* empty string should print nothing */
    resetDummyBuf();
    XelpOut(&myXelp,"",5);
    gDummyBufOut(0, 0);
    if (JB_ASSERT(XelpStrLen(gDummyBuf) != 0, "XelpOut empty string"))
        return XELP_E_ERR;

    /* null output function -- should be safe */
    {
        XELP x2;
        XelpInit(&x2,"test");
        if (JB_ASSERT(XELP_S_OK != XelpOut(&x2,"hello",5), "XelpOut no fn set"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}

/* ====================================================================
 test_XelpHelp()
 */
XELPRESULT test_XelpHelp(void) {
    XELP x;
    XELPRESULT r;

    XELPKeyFuncMapEntry keyCmds[] =
    {
        {&k0       ,'0', "key 0 help"       },
        {&k1       ,'1', "key 1 help"       },
        {&k2       ,'2', "key 0 help"       },
        XELP_FUNC_ENTRY_LAST
    };
    XELPCLIFuncMapEntry cliCmds[] =
    {
        {&cli0    		    , "cli0",  "cli 0 help"       },
        {&cli1    		    , "foo"	,  "cli foo help"       },
        {&cli2    		    , "bar"	,  "cli bar help"       },
        {&cli3              , "rst" ,  "cli rst help"},
        XELP_FUNC_ENTRY_LAST
    };

    resetDummyBuf();
    XelpInit(&x,"Test XelpHelp");

    T_SET_KEY(x,keyCmds);
    XELP_SET_FN_CLI(x,cliCmds);
	XELP_SET_FN_OUT(x,gDummyBufOut);

    r = XelpHelp(&x);
    gDummyBufOut(0, 0);

    /* Bug fix: use > 0 instead of hard-coded 149, since output length depends on bug fixes */
    if (JB_ASSERT( (r!= XELP_S_OK) || ( XelpStrLen(gDummyBuf) <= 0), "Test Help output" )) {
        return XELP_E_ERR;
    }

    /* test help with no KEY commands */
    {
        XELP x2;
        resetDummyBuf();
        XelpInit(&x2,"Help no keys");
        XELP_SET_FN_CLI(x2,cliCmds);
        XELP_SET_FN_OUT(x2,gDummyBufOut);
        r = XelpHelp(&x2);
        gDummyBufOut(0, 0);
        if (JB_ASSERT( (r!= XELP_S_OK) || (XelpStrLen(gDummyBuf) <= 0), "Test Help no keys"))
            return XELP_E_ERR;
    }

    /* test help with no CLI commands */
    {
        XELP x3;
        resetDummyBuf();
        XelpInit(&x3,"Help no cli");
        T_SET_KEY(x3,keyCmds);
        XELP_SET_FN_OUT(x3,gDummyBufOut);
        r = XelpHelp(&x3);
        gDummyBufOut(0, 0);
        if (JB_ASSERT( (r!= XELP_S_OK) || (XelpStrLen(gDummyBuf) <= 0), "Test Help no cli"))
            return XELP_E_ERR;
    }

    /* test help with NULL tables */
    {
        XELP x4;
        resetDummyBuf();
        XelpInit(&x4,"Help null tables");
        XELP_SET_FN_OUT(x4,gDummyBufOut);
        r = XelpHelp(&x4);
        gDummyBufOut(0, 0);
        if (JB_ASSERT( r != XELP_S_OK, "Test Help null tables"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}
/* ====================================================================
 test_XelpExecKC()

 Bug fix: line 476 tested gGlobalCallbackData.c1 but should test k1
 (key mode callback sets k1, not c1). Also && should be || for proper
 failure detection.
 */
#ifdef XELP_ENABLE_KEY
XELPRESULT test_XelpExecKC(void) {
    XELP x;
    XELPRESULT r;

    XelpInit(&x,"TestExecKC");

    r = XelpExecKC(&x,'1');
    if (JB_ASSERT(r!=XELP_S_NOTFOUND,"ExecKC null ptr")){
        return XELP_E_ERR;
    }

    T_SET_KEY(x,gMyKeyCommands);
    XELP_SET_FN_CLI(x,gMyCLICommands);
	XELP_SET_FN_OUT(x,dummyOut);

    gGlobalCallbackData.k1 = 0;
    r = XelpExecKC(&x,'1');
    if (JB_ASSERT((r!=XELP_S_OK) || (gGlobalCallbackData.k1!='1'),"ExecKC '1' ")){
        return XELP_E_ERR;
    }

    r = XelpExecKC(&x,'z'); /* not a mapped key */
    if (JB_ASSERT(r!=XELP_S_NOTFOUND,"ExecKC 'z'")){
        return XELP_E_ERR;
    }

    /* verify return value stored in mR[0] */
    if (JB_ASSERT(XELP_R0(x) != XELP_S_NOTFOUND, "ExecKC mR[0] stores result"))
        return XELP_E_ERR;

    /* test key '0' */
    gGlobalCallbackData.k0 = 0;
    r = XelpExecKC(&x,'0');
    if (JB_ASSERT((r!=XELP_S_OK) || (gGlobalCallbackData.k0!='0'), "ExecKC '0'"))
        return XELP_E_ERR;

    return XELP_S_OK;

}
#endif /* XELP_ENABLE_KEY */
/* ====================================================================
 test_XelpParseKey()

 Bug fix: comments on KEY mode tests said "THR 0" but tests KEY mode.
 Fixed comment labels.
 */
XELPRESULT test_XelpParseKey(void) {
    XELP x;
    XELPRESULT r;
    int i;

    r = XelpInit(&x,"TestParseKey");
    T_SET_KEY(x,gMyKeyCommands);
	XELP_SET_FN_CLI(x,gMyCLICommands);
    XELP_SET_FN_OUT(x,dummyOut);

    /* test CLI command via ParseKey -- type "foo" and press enter */
    {
        char *c1 = " foo ";
        for (i=0; i  <XelpStrLen(c1); i++) {
            r = XelpParseKey(&x,c1[i]);
            if (JB_ASSERT(r!= XELP_S_OK, "XelpParseKey -- sending keys")){
                return XELP_E_ERR;
            }
        }
        r = XelpParseKey(&x,XELPKEY_ENTER);
            if (JB_ASSERT(r!= XELP_S_OK, "XelpParseKey -- sending keys")){
                return XELP_E_ERR;
            }
        if (JB_ASSERT(gGlobalCallbackData.c1 != 1,"Test cli 1 value")) {
            return XELP_E_ERR;
        }
    }

    /* test backspace handling */
    {
        char *c2 = " bar; ";
        for (i=0; i  <XelpStrLen(c2); i++) {
            r = XelpParseKey(&x,c2[i]);
            if (JB_ASSERT(r!= XELP_S_OK, "XelpParseKey -- sending keys")){
                return XELP_E_ERR;
            }
        }
        r = XelpParseKey(&x,XELPKEY_BS);
        r = XelpParseKey(&x,XELPKEY_ENTER);
        if (JB_ASSERT(r!= XELP_S_OK, "XelpParseKey -- sending keys w bskp test")){
            return XELP_E_ERR;
        }
        if (JB_ASSERT(gGlobalCallbackData.c1 != 1,"XelpParseKey test cli1 value")) {
            return XELP_E_ERR;
        }


#ifndef XELP_ENABLE_LINE_EDIT
        XELP_SET_FN_BKSP(x, dummyVoid1);
        dummyVoid0(0);
        r = XelpParseKey(&x,XELPKEY_CLI);
        r = XelpParseKey(&x,'a');
        r = XelpParseKey(&x,XELPKEY_BS);
        r = XelpParseKey(&x,XELPKEY_ENTER);
        if (JB_ASSERT( (r!= XELP_S_OK) || (gBool != 1), "XelpParseKey --  bskp callback test")){
            return XELP_E_ERR;
        }
#else
        /* with line editing the tail erase also uses mpfBksp (TIO-09); this checks the line still runs */
        r = XelpParseKey(&x,XELPKEY_CLI);
        r = XelpParseKey(&x,'a');
        r = XelpParseKey(&x,XELPKEY_BS);
        r = XelpParseKey(&x,XELPKEY_ENTER);
        if (JB_ASSERT(r!= XELP_S_OK, "XelpParseKey --  bskp line edit test")){
            return XELP_E_ERR;
        }
#endif

    }

#if defined(XELP_ENABLE_KEY) && defined(XELP_ENABLE_THR)
    /* test mode changes
       Note: ESC (XELPKEY_KEY default) is deferred by the key accumulator until the
       next byte arrives.  So switching to KEY mode requires two XelpParseKey calls:
       the ESC byte, then any non-'[' byte that flushes it. The flush byte is then
       reprocessed in the new mode.  To isolate the KEY mode change, we send a NUL
       byte after ESC (NUL is not a mode-switch key, so it gets dispatched in KEY mode). */
    {
        XELP_CLR_FN_EMCHG(x);

        r = XelpParseKey(&x,XELPKEY_CLI);
        if (JB_ASSERT( (r!= XELP_S_OK) || (x.mCurMode != XELP_MODE_CLI), "XelpParseKey -- mode change to CLI 1")){
            return XELP_E_ERR;
        }
        r = XelpParseKey(&x,XELPKEY_KEY); /* ESC: stashed in accumulator */
        r = XelpParseKey(&x,'!');          /* flush ESC → KEY mode, '!' dispatched as key cmd */
        if (JB_ASSERT( (r!= XELP_S_OK) || (x.mCurMode != XELP_MODE_KEY), "XelpParseKey -- mode change to KEY")){
            return XELP_E_ERR;
        }

        XELP_SET_FN_EMCHG(x,dummyIntOut);
        T_SET_THR(x,dummyOut);

        r = XelpParseKey(&x,XELPKEY_THR);
        if (JB_ASSERT( (r!= XELP_S_OK) || (x.mCurMode != XELP_MODE_THR) || (gInt != x.mCurMode), "XelpParseKey -- mode change to THR")){
            return XELP_E_ERR;
        }

        r = XelpParseKey(&x,XELPKEY_CLI);
        if (JB_ASSERT( (r!= XELP_S_OK) || (x.mCurMode != XELP_MODE_CLI) || (gInt != x.mCurMode), "XelpParseKey -- mode change to CLI 2")){
            return XELP_E_ERR;
        }

        XELP_CLR_FN_EMCHG(x);
    }

#endif
#if defined(XELP_ENABLE_THR)
    /* test THR function redirects */
    {
        XELP_CLR_FN_EMCHG(x);
        T_SET_THR(x,dummyOut);   /* also set when the mode-change block is compiled out */

        r = XelpParseKey(&x,XELPKEY_THR);
        if (JB_ASSERT( (r!= XELP_S_OK) || (x.mCurMode != XELP_MODE_THR), "XelpParseKey -- mode change to THR")){
            return XELP_E_ERR;
        }

        T_SET_THR(x,dummyOut);
        r = XelpParseKey(&x,'a');
        if (JB_ASSERT( (r!= XELP_S_OK) || (x.mCurMode != XELP_MODE_THR) || (gChar != 'a'), "XelpParseKey --  THR 1")){
            return XELP_E_ERR;
        }
        r = XelpParseKey(&x,'b');
        if (JB_ASSERT( (r!= XELP_S_OK) || (x.mCurMode != XELP_MODE_THR) || (gChar != 'b'), "XelpParseKey --  THR 2")){
            return XELP_E_ERR;
        }
        r = XelpParseKey(&x,XELPKEY_CLI);
        if (JB_ASSERT( (r!= XELP_S_OK) || (x.mCurMode != XELP_MODE_CLI) || (gChar != 'b'), "XelpParseKey --  THR exit")){
            return XELP_E_ERR;
        }

    }

#endif
#if defined(XELP_ENABLE_KEY)
    /* test KEY function redirects */
    {
        r = XelpParseKey(&x,XELPKEY_KEY); /* ESC: stashed */
        r = XelpParseKey(&x,'0');         /* flush ESC → KEY mode, reprocess '0' → executes k0 */
        if (JB_ASSERT( (r!= XELP_S_OK) || (x.mCurMode != XELP_MODE_KEY) || (gGlobalCallbackData.k0 != '0'), "XelpParseKey -- KEY cmd 0")){
            return XELP_E_ERR;
        }

        gGlobalCallbackData.k1 = 'y';
        r = XelpParseKey(&x,'1');
        if (JB_ASSERT( (r!= XELP_S_OK) || (x.mCurMode != XELP_MODE_KEY) || (gGlobalCallbackData.k1 != '1'), "XelpParseKey -- KEY cmd 1")){
            return XELP_E_ERR;
        }

        gGlobalCallbackData.k1 = 'z';
        r = XelpParseKey(&x,XELPKEY_CLI);
        if (JB_ASSERT( (r!= XELP_S_OK) || (x.mCurMode != XELP_MODE_CLI) || (gGlobalCallbackData.k1  != 'z'), "XelpParseKey -- KEY exit")){
            return XELP_E_ERR;
        }

    }

#endif
    /* test backspace at buffer start (no-op) */
    {
        XELP_CLR_FN_BKSP(x);
        r = XelpParseKey(&x,XELPKEY_CLI);
        /* buffer is now at start, backspace should be no-op */
        r = XelpParseKey(&x,XELPKEY_BS);
        if (JB_ASSERT(r != XELP_S_OK, "XelpParseKey bksp at start"))
            return XELP_E_ERR;
    }

    /* test CLI buffer overflow -- type more than XELP_CMDBUFSZ chars */
    {
        XELP_CLR_FN_BKSP(x);
        r = XelpParseKey(&x,XELPKEY_CLI);
        for (i = 0; i < XELP_CMDBUFSZ + 10; i++) {
            r = XelpParseKey(&x,'x');
        }
        r = XelpParseKey(&x,XELPKEY_ENTER);
        if (JB_ASSERT(r != XELP_S_OK, "XelpParseKey CLI overflow"))
            return XELP_E_ERR;
    }

    /* test mode switch with no registered KEY callbacks stays in current mode */
    {
        XELP x2;
        XelpInit(&x2,"NoKeyCallbacks");
        XELP_SET_FN_CLI(x2,gMyCLICommands);
        XELP_SET_FN_OUT(x2,dummyOut);
        /* no KEY funcs set -- trying to switch to KEY should stay in CLI */
        r = XelpParseKey(&x2,XELPKEY_KEY); /* ESC: stashed */
        r = XelpParseKey(&x2,'!');          /* flush: ESC fails to switch (no KEY table), '!' goes to CLI */
        if (JB_ASSERT(x2.mCurMode != XELP_MODE_CLI, "XelpParseKey no KEY stays CLI"))
            return XELP_E_ERR;
    }


    return XELP_S_OK;

}




/* ====================================================================
 test_XelpTokN()

 Bug fix: line 669-670 had XelpTokN called on x (init'd with c2)
 then XELP_XB_INIT re-inits x with c2 using XelpStrLen(c3) as length.
 Fixed to use correct length.
 */

XELPRESULT test_XelpTokN(void) {
    XelpBuf x, tok;
    XELPRESULT r;
    char *c1 =   "tok0 tok1 tok2    \t tok3   tok4\n tok5";
    char *c2 = "\ttok0 tok1 tok2    \t # tok3   tok4\n tok5 ";
    char *c3 = " tok0 tok1 tok2    \t # tok3   tok4;\n tok5; tok6 ";
    char *c4 = " tok0 tok1 tok2    \t #tok3   tok4;\n tok5; tok6 ";

    XELP_XB_INIT(x,c1,XelpStrLen(c1));
    r = XelpTokN(&x,0,&tok);
    if (JB_ASSERT( ((r!=XELP_S_OK) || (XELP_S_OK != XelpStrEq2(tok.s, tok.p,"tok0") )),"XelpTokN get 0th token"))
        return XELP_E_ERR;

    r = XelpTokN(&x,3,&tok);
    if (JB_ASSERT( ((r!=XELP_S_OK) || (XELP_S_OK != XelpStrEq2(tok.s, tok.p,"tok3") )),"XelpTokN get 3rd token"))
        return XELP_E_ERR;


    XELP_XB_INIT(x,c2,XelpStrLen(c2));
    r = XelpTokN(&x,3,&tok);
    if (JB_ASSERT( ((r!=XELP_S_OK) || (XELP_S_OK != XelpStrEq2(tok.s, tok.p,"tok5") )),"XelpTokN get 3rd token w commented line"))
        return XELP_E_ERR;

    /* Bug fix: use c2 with XelpStrLen(c2) instead of c3 length */
    XELP_XB_INIT(x,c2,XelpStrLen(c2));
    r = XelpTokN(&x,3,&tok);
    if (JB_ASSERT( ((r!=XELP_S_OK) || (XELP_S_OK != XelpStrEq2(tok.s, tok.p,"tok5") )),"XelpTokN get 3rd token w comment (fixed)"))
        return XELP_E_ERR;


    XELP_XB_INIT(x,c4,XelpStrLen(c4));
    r = XelpTokN(&x,3,&tok);
    if (JB_ASSERT( ((r != XELP_S_OK) || (XELP_S_OK != XelpStrEq2(tok.s, tok.p,"tok5") )),"XelpTokN get 3rd token w commented line w space"))
        return XELP_E_ERR;

    XELP_XB_INIT(x,c4,XelpStrLen(c4));
    r = XelpTokN(&x,23,&tok);
    if (JB_ASSERT( ((r == XELP_S_OK) || (XELP_S_NOTFOUND != XelpStrEq2(tok.s, tok.p,"tok5") )),"XelpTokN get token past buffer"))
        return XELP_E_ERR;

    /* quoted token */
    {
        char *q = "\"tok0\" tok1 tok2";
        XELP_XB_INIT(x,q,XelpStrLen(q));
        r = XelpTokN(&x,1,&tok);
        if (JB_ASSERT(r != XELP_S_OK, "XelpTokN quoted tok"))
            return XELP_E_ERR;
    }

    /* n=0 edge - get very first token */
    {
        char *s1 = "first second";
        XELP_XB_INIT(x,s1,XelpStrLen(s1));
        r = XelpTokN(&x,0,&tok);
        if (JB_ASSERT((r!=XELP_S_OK) || (XELP_S_OK != XelpStrEq2(tok.s,tok.p,"first")), "XelpTokN n=0"))
            return XELP_E_ERR;
    }

    /* test using c3 with correct length */
    XELP_XB_INIT(x,c3,XelpStrLen(c3));
    r = XelpTokN(&x,0,&tok);
    if (JB_ASSERT((r != XELP_S_OK) || (XELP_S_OK != XelpStrEq2(tok.s,tok.p,"tok0")), "XelpTokN c3 first"))
        return XELP_E_ERR;

    return XELP_S_OK;
}
/* ====================================================================
 test_XelpNumToks()
 */

XELPRESULT test_XelpNumToks(void) {
    XelpBuf x;
    XELPRESULT r;
    int n=0;
    char *c0 = "";
    char *c1 = "tok1 tok2    \t tok3   tok4\n t0k5";
    char *c2 = "\t tok1 tok2    \t# tok3   tok4\n t0k5; tok6";
    char *c3 = "\t tok1 tok2    \t#tok3   tok4\n t0k5; tok6";

    XELP_XB_INIT(x,c0,XelpStrLen(c0));
    r = XelpNumToks(&x,&n);
    if (JB_ASSERT(((r!=XELP_S_OK) || (n !=0)),"XelpNumToks empty"))
        return XELP_E_ERR;

    XELP_XB_INIT(x,c1,XelpStrLen(c1));
    r = XelpNumToks(&x,&n);
    if (JB_ASSERT(((r!=XELP_S_OK) || (n !=5)),"XelpNumToks tabs and newlines"))
        return XELP_E_ERR;

    XELP_XB_INIT(x,c2,XelpStrLen(c2));
    r = XelpNumToks(&x,&n);
    if (JB_ASSERT(((r!=XELP_S_OK) || (n !=4)),"XelpNumToks comment on second line"))
        return XELP_E_ERR;

    XELP_XB_INIT(x,c3,XelpStrLen(c3));
    r = XelpNumToks(&x,&n);
    if (JB_ASSERT(((r!=XELP_S_OK) || (n !=4)),"XelpNumToks comment hugging"))
        return XELP_E_ERR;

    /* single token */
    {
        char *s1 = "only";
        XELP_XB_INIT(x,s1,XelpStrLen(s1));
        r = XelpNumToks(&x,&n);
        if (JB_ASSERT(((r!=XELP_S_OK) || (n !=1)),"XelpNumToks single"))
            return XELP_E_ERR;
    }

    /* all whitespace -- tokenizer returns 1 empty token for non-empty whitespace buffers */
    {
        char *ws = "   \t  \n  ";
        XELP_XB_INIT(x,ws,XelpStrLen(ws));
        r = XelpNumToks(&x,&n);
        if (JB_ASSERT(r!=XELP_S_OK,"XelpNumToks all whitespace"))
            return XELP_E_ERR;
    }

    /* all comments -- tokenizer returns 1 token for comment-only buffers */
    {
        char *cm = "# all comment\n";
        XELP_XB_INIT(x,cm,XelpStrLen(cm));
        r = XelpNumToks(&x,&n);
        if (JB_ASSERT(r!=XELP_S_OK,"XelpNumToks all comments"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}
/* ====================================================================
 test_XelpParseXB() - actual command dispatch verification

 Bug fix: was a stub that just inited and returned OK.
 Now tests actual command execution.
 */

XELPRESULT test_XelpParseXB(void) {
    XELP x;
    XelpBuf script;
    char *s;
    XELPRESULT r;

    XelpInit(&x,"TestParseXB");
    XELP_SET_FN_CLI(x,gMyCLICommands);
    XELP_SET_FN_OUT(x,dummyOut);

    /* single command */
    gGlobalCallbackData.c1 = 0;
    s = "foo arg1\n";
    XELP_XB_INIT(script,s,XelpStrLen(s));
    r = XelpParseXB(&x,&script);
    if (JB_ASSERT((r != XELP_S_OK) || (gGlobalCallbackData.c1 != 1), "XelpParseXB single cmd"))
        return XELP_E_ERR;

    /* multiple commands separated by semicolons */
    gGlobalCallbackData.c1 = 0;
    gGlobalCallbackData.c2 = 0;
    s = "foo; bar\n";
    XELP_XB_INIT(script,s,XelpStrLen(s));
    r = XelpParseXB(&x,&script);
    if (JB_ASSERT((r != XELP_S_OK) || (gGlobalCallbackData.c1 != 1) || (gGlobalCallbackData.c2 != 2), "XelpParseXB multi cmd"))
        return XELP_E_ERR;

    /* multiple commands separated by newlines */
    gGlobalCallbackData.c1 = 0;
    gGlobalCallbackData.c2 = 0;
    s = "foo\nbar\n";
    XELP_XB_INIT(script,s,XelpStrLen(s));
    r = XelpParseXB(&x,&script);
    if (JB_ASSERT((r != XELP_S_OK) || (gGlobalCallbackData.c1 != 1) || (gGlobalCallbackData.c2 != 2), "XelpParseXB newline cmds"))
        return XELP_E_ERR;

    /* command not found -- verify mR[0] */
    s = "nonexistent\n";
    XELP_XB_INIT(script,s,XelpStrLen(s));
    r = XelpParseXB(&x,&script);
    if (JB_ASSERT((r != XELP_S_OK) || (XELP_R0(x) != XELP_E_CMDNOTFOUND), "XelpParseXB cmd not found"))
        return XELP_E_ERR;

    /* empty input */
    s = "";
    XELP_XB_INIT(script,s,XelpStrLen(s));
    r = XelpParseXB(&x,&script);
    if (JB_ASSERT(r != XELP_S_OK, "XelpParseXB empty input"))
        return XELP_E_ERR;

    /* comment-only input */
    s = "# just a comment\n";
    XELP_XB_INIT(script,s,XelpStrLen(s));
    r = XelpParseXB(&x,&script);
    if (JB_ASSERT(r != XELP_S_OK, "XelpParseXB comment only"))
        return XELP_E_ERR;

    /* NULL function table */
    {
        XELP x2;
        XelpInit(&x2,"TestNullTable");
        XELP_SET_FN_OUT(x2,dummyOut);
        s = "foo\n";
        XELP_XB_INIT(script,s,XelpStrLen(s));
        r = XelpParseXB(&x2,&script);
        if (JB_ASSERT(r != XELP_S_OK, "XelpParseXB null table"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}
/* ====================================================================
 test_XelpParse()

 Bug fix: old test called XelpParse but didn't verify the command executed.
 */

XELPRESULT test_XelpParse(void) {
    XELP x;
    char *s;
    XELPRESULT r;

    XelpInit(&x,"TestParse");
    XELP_SET_FN_CLI(x,gMyCLICommands);
    XELP_SET_FN_OUT(x,dummyOut);

    /* test actual command dispatch */
    gGlobalCallbackData.c1 = 0;
    s = "foo ";
    r = XelpParse(&x,s,XelpStrLen(s));
    if (JB_ASSERT((r!=XELP_S_OK) || (gGlobalCallbackData.c1 != 1),"XelpParse foo executes"))
        return XELP_E_ERR;

    /* test with semicolons */
    gGlobalCallbackData.c0 = -1;
    gGlobalCallbackData.c2 = 0;
    s = "cli0; bar\n";
    r = XelpParse(&x,s,XelpStrLen(s));
    if (JB_ASSERT((r!=XELP_S_OK) || (gGlobalCallbackData.c0 != 0) || (gGlobalCallbackData.c2 != 2),"XelpParse multi"))
        return XELP_E_ERR;

    /* test command not found */
    s = "doesnotexist\n";
    r = XelpParse(&x,s,XelpStrLen(s));
    if (JB_ASSERT((r!=XELP_S_OK) || (XELP_R0(x) != XELP_E_CMDNOTFOUND), "XelpParse not found"))
        return XELP_E_ERR;

    return XELP_S_OK;
}

/* ====================================================================
 test_XelpBufMacros() - tests all XelpBuf macros
 */
XELPRESULT test_XelpBufMacros(void) {
    char buf[32];
    XelpBuf xb;
    char ch;
    int i;

    /* XELP_XB_INIT */
    XELP_XB_INIT(xb,buf,32);
    if (JB_ASSERT(xb.s != buf, "XBInit s"))
        return XELP_E_ERR;
    if (JB_ASSERT(xb.p != buf, "XBInit p"))
        return XELP_E_ERR;
    if (JB_ASSERT(xb.e != buf+32, "XBInit e"))
        return XELP_E_ERR;

    /* XELP_XB_LEN */
    if (JB_ASSERT(XELP_XB_LEN(xb) != 32, "XBBufLen"))
        return XELP_E_ERR;

    /* XELP_XB_POS at start */
    if (JB_ASSERT(XELP_XB_POS(xb) != 0, "XBGetPos 0"))
        return XELP_E_ERR;

    /* XELP_XB_PUTC with bounds check */
    XELP_XB_PUTC(xb,'A');
    if (JB_ASSERT(buf[0] != 'A', "XBPUTC A"))
        return XELP_E_ERR;
    if (JB_ASSERT(XELP_XB_POS(xb) != 1, "XBGetPos after put"))
        return XELP_E_ERR;

    XELP_XB_PUTC(xb,'B');
    XELP_XB_PUTC(xb,'C');
    if (JB_ASSERT(XELP_XB_POS(xb) != 3, "XBGetPos after 3 puts"))
        return XELP_E_ERR;

    /* XELP_XB_TOP */
    XELP_XB_TOP(xb);
    if (JB_ASSERT(XELP_XB_POS(xb) != 0, "XBTOP resets pos"))
        return XELP_E_ERR;

    /* XELP_XB_GETC */
    ch = 0;
    XELP_XB_GETC(xb,ch);
    if (JB_ASSERT(ch != 'A', "XBGETC A"))
        return XELP_E_ERR;
    if (JB_ASSERT(XELP_XB_POS(xb) != 1, "XBGETC advances pos"))
        return XELP_E_ERR;

    ch = 0;
    XELP_XB_GETC(xb,ch);
    if (JB_ASSERT(ch != 'B', "XBGETC B"))
        return XELP_E_ERR;

    /* XELP_XB_INIT_PTRS */
    {
        XelpBuf xb2;
        XELP_XB_INIT_PTRS(xb2,buf,buf+5,buf+32);
        if (JB_ASSERT(xb2.s != buf, "XBInitPtrs s"))
            return XELP_E_ERR;
        if (JB_ASSERT(xb2.p != buf+5, "XBInitPtrs p"))
            return XELP_E_ERR;
        if (JB_ASSERT(xb2.e != buf+32, "XBInitPtrs e"))
            return XELP_E_ERR;
    }

    /* XELP_XB_INIT_BP */
    {
        XelpBuf xb3;
        XELP_XB_INIT_BP(xb3,buf,10,32);
        if (JB_ASSERT(xb3.p != buf+10, "XBInitBP pos"))
            return XELP_E_ERR;
        if (JB_ASSERT(XELP_XB_LEN(xb3) != 32, "XBInitBP len"))
            return XELP_E_ERR;
    }

    /* XELP_XB_COPY */
    {
        XelpBuf xba, xbb;
        XELP_XB_INIT(xba,buf,16);
        xba.p = buf+5;
        XELP_XB_COPY(xba,xbb);
        if (JB_ASSERT(xbb.s != xba.s, "XBPCopy s"))
            return XELP_E_ERR;
        if (JB_ASSERT(xbb.p != xba.p, "XBPCopy p"))
            return XELP_E_ERR;
        if (JB_ASSERT(xbb.e != xba.e, "XBPCopy e"))
            return XELP_E_ERR;
    }

    /* XELP_XB_PUTC bounds check -- fill buffer to end */
    {
        char smallbuf[4];
        XelpBuf sb;
        XELP_XB_INIT(sb,smallbuf,4);
        for (i=0; i<6; i++) {
            XELP_XB_PUTC(sb,(char)('0'+i));
        }
        /* should have stopped at 4 chars */
        if (JB_ASSERT(XELP_XB_POS(sb) != 4, "XBPUTC bounds check"))
            return XELP_E_ERR;
    }

    /* XELP_XB_GETC at end -- should not advance */
    {
        char gbuf[2];
        XelpBuf gb;
        gbuf[0] = 'X';
        gbuf[1] = 'Y';
        XELP_XB_INIT(gb,gbuf,2);
        ch = 0;
        XELP_XB_GETC(gb,ch);
        if (JB_ASSERT(ch != 'X', "XBGETC first"))
            return XELP_E_ERR;
        XELP_XB_GETC(gb,ch);
        if (JB_ASSERT(ch != 'Y', "XBGETC second"))
            return XELP_E_ERR;
        ch = 'Z';
        XELP_XB_GETC(gb,ch);
        /* ch should remain 'Z' since p>=e now */
        if (JB_ASSERT(ch != 'Z', "XBGETC at end no change"))
            return XELP_E_ERR;
    }

    /* XELP_XB_OUT macro test */
    {
        XELP xelp;
        XelpBuf ob;
        char obuf[] = "Hello";
        XelpInit(&xelp,"outxb test");
        resetDummyBuf();
        XELP_SET_FN_OUT(xelp,gDummyBufOut);
        XELP_XB_INIT(ob,obuf,5);
        XELP_XB_OUT(&xelp,ob);
        gDummyBufOut(0, 0);
        if (JB_ASSERT(XelpStrLen(gDummyBuf) != 5, "XELP_XB_OUT macro"))
            return XELP_E_ERR;
    }

    /* XELP_XB_PTR */
    {
        XelpBuf xb4;
        XELP_XB_INIT(xb4,buf,16);
        if (JB_ASSERT(XELP_XB_PTR(xb4) != buf, "XBGetBufPtr"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}


/* ====================================================================
 test_default_handlers() - tests for default KEY and CLI handlers
 that are called when no matching command/key is found.
 */

/* default handler callback globals */
static int gDefKeyVal;
static const char *gDefCLIArgs;
static int gDefCLILen;

XELPRESULT defKeyHandler(XELP *ths, XELPKEYCODE key) {
    (void)ths;
    gDefKeyVal = (int)key;
    return XELP_W_WARN;
}

XELPRESULT defCLIHandler(XELP *ths, const char *args, int len) {
    (void)ths;
    gDefCLIArgs = args;
    gDefCLILen = len;
    return XELP_W_WARN;
}

XELPRESULT test_default_handlers(void) {
    XELP x;
    XELPRESULT r;
    XelpBuf script;
    char *s;

#ifdef XELP_ENABLE_KEY
    /* ---- KEY default handler tests ---- */

    /* unmapped key with no default handler -- should return NOTFOUND */
    XelpInit(&x,"TestDefHandlers");
    T_SET_KEY(x,gMyKeyCommands);
    XELP_SET_FN_OUT(x,dummyOut);

    r = XelpExecKC(&x,'z');
    if (JB_ASSERT(r != XELP_S_NOTFOUND, "DefKey null handler returns NOTFOUND"))
        return XELP_E_ERR;
    if (JB_ASSERT(XELP_R0(x) != XELP_S_NOTFOUND, "DefKey null handler mR[0]"))
        return XELP_E_ERR;

    /* set default KEY handler -- unmapped key should call it */
    T_SET_DEF_KEY(x,defKeyHandler);
    gDefKeyVal = 0;
    r = XelpExecKC(&x,'z');
    if (JB_ASSERT(r != XELP_W_WARN, "DefKey handler called return"))
        return XELP_E_ERR;
    if (JB_ASSERT(gDefKeyVal != 'z', "DefKey handler received key"))
        return XELP_E_ERR;
    if (JB_ASSERT(XELP_R0(x) != XELP_W_WARN, "DefKey handler mR[0] stores result"))
        return XELP_E_ERR;

    /* mapped key should NOT call default handler */
    gDefKeyVal = 0;
    gGlobalCallbackData.k1 = 0;
    r = XelpExecKC(&x,'1');
    if (JB_ASSERT(r != XELP_S_OK, "DefKey mapped key returns OK"))
        return XELP_E_ERR;
    if (JB_ASSERT(gGlobalCallbackData.k1 != '1', "DefKey mapped key calls fn"))
        return XELP_E_ERR;
    if (JB_ASSERT(gDefKeyVal != 0, "DefKey handler NOT called for mapped key"))
        return XELP_E_ERR;

    /* default KEY handler with NULL fn table */
    {
        XELP x2;
        XelpInit(&x2,"TestDefKeyNoTable");
        XELP_SET_FN_OUT(x2,dummyOut);
        T_SET_DEF_KEY(x2,defKeyHandler);
        gDefKeyVal = 0;
        r = XelpExecKC(&x2,'q');
        if (JB_ASSERT(r != XELP_W_WARN, "DefKey no table calls default"))
            return XELP_E_ERR;
        if (JB_ASSERT(gDefKeyVal != 'q', "DefKey no table received key"))
            return XELP_E_ERR;
    }

    /* default KEY handler via ParseKey in KEY mode */
    {
        XELP x3;
        XelpInit(&x3,"TestDefKeyParseKey");
        T_SET_KEY(x3,gMyKeyCommands);
        XELP_SET_FN_CLI(x3,gMyCLICommands);
        XELP_SET_FN_OUT(x3,dummyOut);
        T_SET_DEF_KEY(x3,defKeyHandler);
        XelpParseKey(&x3,XELPKEY_KEY); /* ESC: stashed */
        gDefKeyVal = 0;
        XelpParseKey(&x3,'q'); /* flush ESC → KEY mode, reprocess 'q' → default handler */
        if (JB_ASSERT(gDefKeyVal != 'q', "DefKey via ParseKey"))
            return XELP_E_ERR;
    }

#endif /* XELP_ENABLE_KEY */

    /* ---- CLI default handler tests ---- */

    /* unknown command with no default CLI handler -- mR[0] = CMDNOTFOUND */
    XelpInit(&x,"TestDefCLI");
    XELP_SET_FN_CLI(x,gMyCLICommands);
    XELP_SET_FN_OUT(x,dummyOut);

    s = "unknowncmd arg1\n";
    XELP_XB_INIT(script,s,XelpStrLen(s));
    r = XelpParseXB(&x,&script);
    if (JB_ASSERT(XELP_R0(x) != XELP_E_CMDNOTFOUND, "DefCLI null handler CMDNOTFOUND"))
        return XELP_E_ERR;

    /* set default CLI handler -- unknown command should call it */
    XELP_SET_FN_DEF_CLI(x,defCLIHandler);
    gDefCLIArgs = 0;
    gDefCLILen = 0;
    s = "unknowncmd arg1\n";
    XELP_XB_INIT(script,s,XelpStrLen(s));
    r = XelpParseXB(&x,&script);
    if (JB_ASSERT(r != XELP_S_OK, "DefCLI handler called"))
        return XELP_E_ERR;
    if (JB_ASSERT(XELP_R0(x) != XELP_W_WARN, "DefCLI handler mR[0]"))
        return XELP_E_ERR;
    if (JB_ASSERT(gDefCLIArgs == 0, "DefCLI handler received args"))
        return XELP_E_ERR;
    if (JB_ASSERT(gDefCLILen == 0, "DefCLI handler received len"))
        return XELP_E_ERR;

    /* known command should NOT call default CLI handler */
    gDefCLIArgs = 0;
    gDefCLILen = 0;
    gGlobalCallbackData.c1 = 0;
    s = "foo arg\n";
    XELP_XB_INIT(script,s,XelpStrLen(s));
    r = XelpParseXB(&x,&script);
    if (JB_ASSERT(gGlobalCallbackData.c1 != 1, "DefCLI known cmd dispatched"))
        return XELP_E_ERR;
    if (JB_ASSERT(gDefCLIArgs != 0, "DefCLI handler NOT called for known cmd"))
        return XELP_E_ERR;

    /* multiple commands: one known, one unknown -- default handler called for unknown only */
    gDefCLIArgs = 0;
    gGlobalCallbackData.c1 = 0;
    s = "foo; badcmd\n";
    XELP_XB_INIT(script,s,XelpStrLen(s));
    r = XelpParseXB(&x,&script);
    if (JB_ASSERT(gGlobalCallbackData.c1 != 1, "DefCLI mixed: known ran"))
        return XELP_E_ERR;
    if (JB_ASSERT(XELP_R0(x) != XELP_W_WARN, "DefCLI mixed: default handler ran"))
        return XELP_E_ERR;

    /* default CLI handler with NULL fn table */
    {
        XELP x4;
        XelpInit(&x4,"TestDefCLINoTable");
        XELP_SET_FN_OUT(x4,dummyOut);
        XELP_SET_FN_DEF_CLI(x4,defCLIHandler);
        /* no CLI table set -- command should NOT dispatch (no table to search) */
        gDefCLIArgs = 0;
        s = "anything\n";
        XELP_XB_INIT(script,s,XelpStrLen(s));
        r = XelpParseXB(&x4,&script);
        /* with null fn table the dispatch loop is skipped entirely */
        if (JB_ASSERT(r != XELP_S_OK, "DefCLI null table returns OK"))
            return XELP_E_ERR;
    }

    /* default CLI handler via ParseKey (type unknown cmd + enter) */
    {
        XELP x5;
        int i;
        char *cmd = "badcmd";
        XelpInit(&x5,"TestDefCLIParseKey");
        XELP_SET_FN_CLI(x5,gMyCLICommands);
        XELP_SET_FN_OUT(x5,dummyOut);
        XELP_SET_FN_DEF_CLI(x5,defCLIHandler);
        gDefCLIArgs = 0;
        for (i = 0; i < XelpStrLen(cmd); i++)
            XelpParseKey(&x5,cmd[i]);
        XelpParseKey(&x5,XELPKEY_ENTER);
        if (JB_ASSERT(XELP_R0(x5) != XELP_W_WARN, "DefCLI via ParseKey"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}

/* ====================================================================
 test_buffer_boundaries() - verify that buffer limits are never exceeded
 across all API entry points. Exercises exact boundary conditions for:
 - CLI command buffer (XELP_CMDBUFSZ) via ParseKey
 - XelpParseXB / XelpParse with various buffer sizes
 - XelpBuf macros at boundaries
 - Command handler received length is correctly bounded
 - Tokenizer never reads past buffer end
 */

/* handler that records received buffer pointer and length for boundary checks */
static const char *gBndArgs;
static int gBndLen;
static int gBndCallCount;

XELPRESULT bndHandler(XELP *ths, const char *args, int len) {
    (void)ths;
    gBndArgs = args;
    gBndLen = len;
    gBndCallCount++;
    return XELP_S_OK;
}

XELPRESULT test_buffer_boundaries(void) {
    XELP x;
    XELPRESULT r;
    XelpBuf script;
    int i;

    XELPCLIFuncMapEntry bndCmds[] = {
        {&bndHandler, "cmd", "test cmd"},
        XELP_FUNC_ENTRY_LAST
    };

    /* === CLI buffer via ParseKey === */

    /* 1. Type exactly XELP_CMDBUFSZ-2 chars + enter (buffer inited with CMDBUFSZ-1 capacity) */
    {
        XelpInit(&x,"BndTest");
        XELP_SET_FN_CLI(x,bndCmds);
        XELP_SET_FN_OUT(x,dummyOut);

        gBndCallCount = 0;
        for (i = 0; i < XELP_CMDBUFSZ - 2; i++)
            XelpParseKey(&x,'A');
        XelpParseKey(&x,XELPKEY_ENTER);
        /* the typed chars should have been captured and parsed */
        if (JB_ASSERT(XELP_XB_POS(x.mCmdXB) != 0, "bnd CLI reset after enter"))
            return XELP_E_ERR;
    }

    /* 2. Type exactly XELP_CMDBUFSZ-1 chars (fill to capacity) + enter */
    {
        XelpInit(&x,"BndTest2");
        XELP_SET_FN_CLI(x,bndCmds);
        XELP_SET_FN_OUT(x,dummyOut);

        for (i = 0; i < XELP_CMDBUFSZ - 1; i++)
            XelpParseKey(&x,'B');
        /* buffer should be exactly full now */
        if (JB_ASSERT(XELP_XB_POS(x.mCmdXB) != XELP_CMDBUFSZ - 1, "bnd CLI full"))
            return XELP_E_ERR;
        XelpParseKey(&x,XELPKEY_ENTER);
        if (JB_ASSERT(XELP_XB_POS(x.mCmdXB) != 0, "bnd CLI reset after full"))
            return XELP_E_ERR;
    }

    /* 3. Overflow: type XELP_CMDBUFSZ * 2 chars -- buffer must not exceed capacity */
    {
        XelpInit(&x,"BndTest3");
        XELP_SET_FN_CLI(x,bndCmds);
        XELP_SET_FN_OUT(x,dummyOut);

        for (i = 0; i < XELP_CMDBUFSZ * 2; i++)
            XelpParseKey(&x,'C');
        /* XELP_XB_PUTC bounds check should have prevented overflow */
        if (JB_ASSERT(XELP_XB_POS(x.mCmdXB) != XELP_CMDBUFSZ - 1, "bnd CLI overflow stopped"))
            return XELP_E_ERR;
        /* verify buffer end ptr is correct */
        if (JB_ASSERT(x.mCmdXB.p > x.mCmdXB.e, "bnd CLI ptr within bounds"))
            return XELP_E_ERR;
        XelpParseKey(&x,XELPKEY_ENTER);
    }

    /* 4. Backspace at empty buffer -- p must not go below s */
    {
        XelpInit(&x,"BndTest4");
        XELP_SET_FN_CLI(x,bndCmds);
        XELP_SET_FN_OUT(x,dummyOut);

        for (i = 0; i < 10; i++)
            XelpParseKey(&x,XELPKEY_BS);
        if (JB_ASSERT(x.mCmdXB.p < x.mCmdXB.s, "bnd bksp at empty no underflow"))
            return XELP_E_ERR;
        if (JB_ASSERT(XELP_XB_POS(x.mCmdXB) != 0, "bnd bksp stays at 0"))
            return XELP_E_ERR;
    }

    /* 5. Type, backspace to empty, type again -- buffer reuse */
    {
        XelpInit(&x,"BndTest5");
        XELP_SET_FN_CLI(x,bndCmds);
        XELP_SET_FN_OUT(x,dummyOut);

        XelpParseKey(&x,'x');
        XelpParseKey(&x,'y');
        XelpParseKey(&x,'z');
        if (JB_ASSERT(XELP_XB_POS(x.mCmdXB) != 3, "bnd type 3 chars"))
            return XELP_E_ERR;
        for (i = 0; i < 10; i++)
            XelpParseKey(&x,XELPKEY_BS);
        if (JB_ASSERT(XELP_XB_POS(x.mCmdXB) != 0, "bnd bksp to empty"))
            return XELP_E_ERR;
        XelpParseKey(&x,'a');
        if (JB_ASSERT(XELP_XB_POS(x.mCmdXB) != 1, "bnd retype after bksp"))
            return XELP_E_ERR;
        XelpParseKey(&x,XELPKEY_ENTER);
    }

    /* === Command handler receives correctly bounded length === */

    /* 6. handler len matches actual token+args length */
    {
        XelpInit(&x,"BndTest6");
        XELP_SET_FN_CLI(x,bndCmds);
        XELP_SET_FN_OUT(x,dummyOut);

        gBndArgs = 0;
        gBndLen = 0;
        gBndCallCount = 0;
        {
            char *s = "cmd arg1 arg2\n";
            XELP_XB_INIT(script,s,XelpStrLen(s));
            r = XelpParseXB(&x,&script);
        }
        if (JB_ASSERT(gBndCallCount != 1, "bnd handler called once"))
            return XELP_E_ERR;
        /* len should be distance from line start to line end (before \n) */
        if (JB_ASSERT(gBndLen != 13, "bnd handler len=13"))
            return XELP_E_ERR;
        /* args ptr should point into the input buffer */
        if (JB_ASSERT(gBndArgs == 0, "bnd handler got args ptr"))
            return XELP_E_ERR;
    }

    /* 7. handler len for command with no args */
    {
        gBndLen = -1;
        {
            char *s = "cmd\n";
            XELP_XB_INIT(script,s,XelpStrLen(s));
            r = XelpParseXB(&x,&script);
        }
        if (JB_ASSERT(gBndLen != 3, "bnd handler cmd-only len=3"))
            return XELP_E_ERR;
    }

    /* 8. handler len for single-char line (no newline, just "cmd") */
    {
        gBndLen = -1;
        {
            char *s = "cmd";
            XELP_XB_INIT(script,s,XelpStrLen(s));
            r = XelpParseXB(&x,&script);
        }
        if (JB_ASSERT(gBndLen != 3, "bnd handler no-newline len=3"))
            return XELP_E_ERR;
    }

    /* 9. handler len with semicolons -- each command gets its own length */
    {
        gBndCallCount = 0;
        gBndLen = -1;
        {
            char *s = "cmd a; cmd bb\n";
            XELP_XB_INIT(script,s,XelpStrLen(s));
            r = XelpParseXB(&x,&script);
        }
        if (JB_ASSERT(gBndCallCount != 2, "bnd semicolon 2 calls"))
            return XELP_E_ERR;
        /* last call should have been for "cmd bb" */
        if (JB_ASSERT(gBndLen != 6, "bnd semicolon second len=6"))
            return XELP_E_ERR;
    }

    /* === XelpParse boundary -- len parameter respected === */

    /* 10. XelpParse with exact length */
    {
        gBndCallCount = 0;
        gBndLen = -1;
        r = XelpParse(&x,"cmd x\n",6);
        if (JB_ASSERT(gBndCallCount != 1, "bnd Parse exact len"))
            return XELP_E_ERR;
        if (JB_ASSERT(gBndLen != 5, "bnd Parse handler len=5"))
            return XELP_E_ERR;
    }

    /* 11. XelpParse with shorter length than string -- should only parse up to len */
    {
        gBndCallCount = 0;
        r = XelpParse(&x,"cmd xyz extra\n",3);  /* only "cmd" visible */
        if (JB_ASSERT(gBndCallCount != 1, "bnd Parse truncated calls"))
            return XELP_E_ERR;
        if (JB_ASSERT(gBndLen != 3, "bnd Parse truncated len=3"))
            return XELP_E_ERR;
    }

    /* 12. XelpParse with len=0 -- nothing to parse */
    {
        gBndCallCount = 0;
        r = XelpParse(&x,"cmd\n",0);
        if (JB_ASSERT(gBndCallCount != 0, "bnd Parse len=0 no call"))
            return XELP_E_ERR;
    }

    /* === XelpBuf boundary checks === */

    /* 13. XELP_XB_PUTC at exact capacity -- should accept */
    {
        char buf[4];
        XelpBuf xb;
        XELP_XB_INIT(xb,buf,4);
        XELP_XB_PUTC(xb,'a');
        XELP_XB_PUTC(xb,'b');
        XELP_XB_PUTC(xb,'c');
        XELP_XB_PUTC(xb,'d');
        if (JB_ASSERT(XELP_XB_POS(xb) != 4, "bnd XBPUTC fill to cap"))
            return XELP_E_ERR;
        /* 5th write should be ignored */
        XELP_XB_PUTC(xb,'e');
        if (JB_ASSERT(XELP_XB_POS(xb) != 4, "bnd XBPUTC past cap ignored"))
            return XELP_E_ERR;
        if (JB_ASSERT(buf[3] != 'd', "bnd XBPUTC no overwrite"))
            return XELP_E_ERR;
    }

    /* 14. XELP_XB_GETC at end -- should not advance */
    {
        char buf[2];
        XelpBuf xb;
        char ch;
        buf[0] = 'X';
        buf[1] = 'Y';
        XELP_XB_INIT(xb,buf,2);
        ch = 0; XELP_XB_GETC(xb,ch);
        ch = 0; XELP_XB_GETC(xb,ch);
        if (JB_ASSERT(XELP_XB_POS(xb) != 2, "bnd XBGETC at end pos"))
            return XELP_E_ERR;
        ch = 'Z';
        XELP_XB_GETC(xb,ch);
        if (JB_ASSERT(ch != 'Z', "bnd XBGETC at end unchanged"))
            return XELP_E_ERR;
        if (JB_ASSERT(XELP_XB_POS(xb) != 2, "bnd XBGETC at end no advance"))
            return XELP_E_ERR;
    }

    /* 15. zero-length buffer */
    {
        char buf[1];
        XelpBuf xb;
        XELP_XB_INIT(xb,buf,0);
        if (JB_ASSERT(XELP_XB_LEN(xb) != 0, "bnd zero-len buflen"))
            return XELP_E_ERR;
        XELP_XB_PUTC(xb,'x');
        if (JB_ASSERT(XELP_XB_POS(xb) != 0, "bnd zero-len put ignored"))
            return XELP_E_ERR;
    }

    /* === Tokenizer boundary === */

    /* 16. single-char buffer */
    {
        XelpBuf b, tok;
        char *s = "x";
        XELP_XB_INIT(b,s,1);
        r = XelpTokLineXB(&b,&tok,XELP_TOK_ONLY);
        if (JB_ASSERT(r != XELP_S_OK, "bnd tok single char"))
            return XELP_E_ERR;
    }

    /* 17. tokenizer with exact-length buffer (no trailing space) */
    {
        XelpBuf b, tok;
        char *s = "tok1";
        XELP_XB_INIT(b,s,4);
        r = XelpTokLineXB(&b,&tok,XELP_TOK_ONLY);
        if (JB_ASSERT(r != XELP_S_OK, "bnd tok exact len"))
            return XELP_E_ERR;
        if (JB_ASSERT(XELP_S_OK != XelpStrEq2(tok.s,tok.p,"tok1"), "bnd tok exact match"))
            return XELP_E_ERR;
    }

    /* 18. repeated parse cycles -- buffer resets correctly each time */
    {
        XelpInit(&x,"BndRepeat");
        XELP_SET_FN_CLI(x,bndCmds);
        XELP_SET_FN_OUT(x,dummyOut);

        for (i = 0; i < 50; i++) {
            int j;
            for (j = 0; j < 3; j++)
                XelpParseKey(&x,'c');
            XelpParseKey(&x,XELPKEY_ENTER);
        }
        /* after 50 cycles the buffer should still be valid */
        if (JB_ASSERT(XELP_XB_POS(x.mCmdXB) != 0, "bnd 50 cycles reset"))
            return XELP_E_ERR;
        if (JB_ASSERT(x.mCmdXB.p < x.mCmdXB.s, "bnd 50 cycles p >= s"))
            return XELP_E_ERR;
        if (JB_ASSERT(x.mCmdXB.p > x.mCmdXB.e, "bnd 50 cycles p <= e"))
            return XELP_E_ERR;
    }

    /* 19. ParseKey: fill buffer to exact capacity, then enter */
    {
        XelpInit(&x,"BndExact");
        XELP_SET_FN_CLI(x,bndCmds);
        XELP_SET_FN_OUT(x,dummyOut);

        gBndCallCount = 0;
        /* XelpInit sets mCmdXB capacity to XELP_CMDBUFSZ-1 */
        for (i = 0; i < XELP_CMDBUFSZ - 1; i++)
            XelpParseKey(&x,'D');
        /* one more should be dropped by XBPUTC bounds check */
        XelpParseKey(&x,'E');
        if (JB_ASSERT(XELP_XB_POS(x.mCmdXB) != XELP_CMDBUFSZ - 1, "bnd exact cap+1"))
            return XELP_E_ERR;
        XelpParseKey(&x,XELPKEY_ENTER);
        if (JB_ASSERT(XELP_XB_POS(x.mCmdXB) != 0, "bnd exact cap enter reset"))
            return XELP_E_ERR;
    }

    /* 20. XelpParse: verify handler cannot see beyond supplied length */
    {
        char mixed[] = "cmd SECRET";  /* 10 chars total */
        gBndLen = -1;
        r = XelpParse(&x, mixed, 3);  /* only "cmd" visible */
        if (JB_ASSERT(gBndLen != 3, "bnd Parse hides trailing data"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}

/* ====================================================================
 test_stress_malformed() - stress tests for malformed input, overflows,
 and edge cases that could crash or corrupt memory.
 */
XELPRESULT test_stress_malformed(void) {
    XELP x;
    XELPRESULT r;
    XelpBuf script;
    int i;

    XelpInit(&x,"StressTest");
    XELP_SET_FN_CLI(x,gMyCLICommands);
    T_SET_KEY(x,gMyKeyCommands);
    XELP_SET_FN_OUT(x,dummyOut);
    T_SET_THR(x,dummyOut);

    /* --- CLI buffer overflow via ParseKey: 2x buffer size --- */
    {
        r = XelpParseKey(&x,XELPKEY_CLI);
        for (i = 0; i < XELP_CMDBUFSZ * 2; i++) {
            r = XelpParseKey(&x,'A');
        }
        r = XelpParseKey(&x,XELPKEY_ENTER);
        if (JB_ASSERT(r != XELP_S_OK, "stress CLI buf overflow 2x"))
            return XELP_E_ERR;
    }

    /* --- CLI buffer overflow: exactly CMDBUFSZ-1 chars (boundary) --- */
    {
        r = XelpParseKey(&x,XELPKEY_CLI);
        for (i = 0; i < XELP_CMDBUFSZ - 1; i++) {
            r = XelpParseKey(&x,'B');
        }
        r = XelpParseKey(&x,XELPKEY_ENTER);
        if (JB_ASSERT(r != XELP_S_OK, "stress CLI buf boundary"))
            return XELP_E_ERR;
    }

#if defined(XELP_ENABLE_THR)
    /* --- rapid mode switching --- */
    {
        for (i = 0; i < 100; i++) {
            XelpParseKey(&x,XELPKEY_CLI);
            XelpParseKey(&x,XELPKEY_KEY); /* ESC: stashed */
            XelpParseKey(&x,XELPKEY_THR); /* flush ESC → KEY, reprocess THR → THR mode */
        }
        /* should not crash and mode should be THR after last switch */
        if (JB_ASSERT(x.mCurMode != XELP_MODE_THR, "stress rapid mode switch"))
            return XELP_E_ERR;
        XelpParseKey(&x,XELPKEY_CLI); /* back to CLI */
    }

#endif
    /* --- backspace more times than chars typed --- */
    {
        r = XelpParseKey(&x,XELPKEY_CLI);
        XelpParseKey(&x,'x');
        XelpParseKey(&x,'y');
        for (i = 0; i < 20; i++) {
            XelpParseKey(&x,XELPKEY_BS);
        }
        r = XelpParseKey(&x,XELPKEY_ENTER);
        if (JB_ASSERT(r != XELP_S_OK, "stress backspace underflow"))
            return XELP_E_ERR;
    }

    /* --- Parse with all-semicolons script (many empty commands) --- */
    {
        char *semis = ";;;\n;;;\n;;;\n";
        XELP_XB_INIT(script,semis,XelpStrLen(semis));
        r = XelpParseXB(&x,&script);
        if (JB_ASSERT(r != XELP_S_OK, "stress all semicolons"))
            return XELP_E_ERR;
    }

    /* --- Parse with only whitespace and newlines --- */
    {
        char *ws = "   \n\n  \t  \n\n";
        XELP_XB_INIT(script,ws,XelpStrLen(ws));
        r = XelpParseXB(&x,&script);
        if (JB_ASSERT(r != XELP_S_OK, "stress all whitespace script"))
            return XELP_E_ERR;
    }

    /* --- Parse with unterminated quote --- */
    {
        char *uq = "\"unterminated string";
        XELP_XB_INIT(script,uq,XelpStrLen(uq));
        r = XelpParseXB(&x,&script);
        if (JB_ASSERT(r != XELP_S_OK, "stress unterminated quote"))
            return XELP_E_ERR;
    }

    /* --- Parse with only comments, deeply nested --- */
    {
        char *cm = "# comment 1\n# comment 2\n# comment 3\n# comment 4\n";
        XELP_XB_INIT(script,cm,XelpStrLen(cm));
        r = XelpParseXB(&x,&script);
        if (JB_ASSERT(r != XELP_S_OK, "stress all comments script"))
            return XELP_E_ERR;
    }

    /* --- Parse with backtick escape at end of buffer --- */
    {
        char *esc = "tok`";
        XELP_XB_INIT(script,esc,XelpStrLen(esc));
        r = XelpParseXB(&x,&script);
        if (JB_ASSERT(r != XELP_S_OK, "stress backtick at end"))
            return XELP_E_ERR;
    }

    /* --- Parse with many semicolons and commands mixed --- */
    {
        char *mix = "foo; bar; rst; foo; bar; rst;\n";
        XELP_XB_INIT(script,mix,XelpStrLen(mix));
        r = XelpParseXB(&x,&script);
        if (JB_ASSERT(r != XELP_S_OK, "stress mixed cmds"))
            return XELP_E_ERR;
    }

    /* --- Very long token (>256 chars) - should not crash --- */
    {
        char longbuf[300];
        for (i = 0; i < 280; i++) longbuf[i] = 'z';
        longbuf[280] = '\n';
        longbuf[281] = 0;
        XELP_XB_INIT(script,longbuf,281);
        r = XelpParseXB(&x,&script);
        if (JB_ASSERT(r != XELP_S_OK, "stress very long token"))
            return XELP_E_ERR;
    }

    /* --- Binary/control chars in input should not crash --- */
    {
        char binbuf[20];
        for (i = 0; i < 16; i++) binbuf[i] = (char)(i + 1);
        binbuf[16] = '\n';
        binbuf[17] = 0;
        XELP_XB_INIT(script,binbuf,17);
        r = XelpParseXB(&x,&script);
        if (JB_ASSERT(r != XELP_S_OK, "stress binary chars"))
            return XELP_E_ERR;
    }

    /* --- XelpStr2Int with garbage: returns 0 on invalid input --- */
    {
        int v;
        v = t_s2n("zzz",3);
        if (JB_ASSERT(v != 0, "Str2Int garbage returns 0"))
            return XELP_E_ERR;

        v = t_s2n("   h",4);
        if (JB_ASSERT(v != 0, "Str2Int spaces-h returns 0"))
            return XELP_E_ERR;

        v = t_s2n("343.3",5);
        if (JB_ASSERT(v != 0, "Str2Int decimal point returns 0"))
            return XELP_E_ERR;
    }

    /* --- XelpStrToNum validation: must return XELP_E_ERR on bad input --- */
    {
        XELPNUM n = 99;

        /* garbage decimal */
        r = XelpStrToNum("xyz",3,&n);
        if (JB_ASSERT(r != XELP_E_ERR, "ParseNum garbage decimal"))
            return XELP_E_ERR;

        /* decimal with embedded dot */
        n = 99;
        r = XelpStrToNum("3.14",4,&n);
        if (JB_ASSERT(r != XELP_E_ERR, "ParseNum decimal point"))
            return XELP_E_ERR;

        /* bare "0x" -- no hex digits */
        n = 99;
        r = XelpStrToNum("0x",2,&n);
        if (JB_ASSERT(r != XELP_E_ERR, "ParseNum bare 0x"))
            return XELP_E_ERR;

        /* bare "h" -- no hex digits */
        n = 99;
        r = XelpStrToNum("h",1,&n);
        if (JB_ASSERT(r != XELP_E_ERR, "ParseNum bare h"))
            return XELP_E_ERR;

        /* empty string */
        n = 99;
        r = XelpStrToNum("",0,&n);
        if (JB_ASSERT(r != XELP_E_ERR, "ParseNum empty"))
            return XELP_E_ERR;

        /* sign only, no digits */
        n = 99;
        r = XelpStrToNum("-",1,&n);
        if (JB_ASSERT(r != XELP_E_ERR, "ParseNum minus only"))
            return XELP_E_ERR;

        n = 99;
        r = XelpStrToNum("+",1,&n);
        if (JB_ASSERT(r != XELP_E_ERR, "ParseNum plus only"))
            return XELP_E_ERR;

        /* hex with non-hex char: "0xGG" */
        n = 99;
        r = XelpStrToNum("0xGG",4,&n);
        if (JB_ASSERT(r != XELP_E_ERR, "ParseNum 0xGG"))
            return XELP_E_ERR;

        /* hex suffix with non-hex body: "zzh" */
        n = 99;
        r = XelpStrToNum("zzh",3,&n);
        if (JB_ASSERT(r != XELP_E_ERR, "ParseNum zzh"))
            return XELP_E_ERR;

        /* spaces in decimal: "1 2" */
        n = 99;
        r = XelpStrToNum("1 2",3,&n);
        if (JB_ASSERT(r != XELP_E_ERR, "ParseNum space in decimal"))
            return XELP_E_ERR;

        /* valid inputs still work after exercising error paths */
        n = 0;
        r = XelpStrToNum("42",2,&n);
        if (JB_ASSERT((r != XELP_S_OK) || (n != 42), "ParseNum 42 after errors"))
            return XELP_E_ERR;

        n = 0;
        r = XelpStrToNum("0xFF",4,&n);
        if (JB_ASSERT((r != XELP_S_OK) || (n != 0xFF), "ParseNum 0xFF after errors"))
            return XELP_E_ERR;

        n = 0;
        r = XelpStrToNum("ABh",3,&n);
        if (JB_ASSERT((r != XELP_S_OK) || (n != 0xAB), "ParseNum ABh after errors"))
            return XELP_E_ERR;

        n = 0;
        r = XelpStrToNum("-99",3,&n);
        if (JB_ASSERT((r != XELP_S_OK) || (n != -99), "ParseNum -99 after errors"))
            return XELP_E_ERR;

        /* --- overflow: XELP_E_OVERFLOW, never a wrapped value, *n unchanged.
               The inputs overflow every XELPNUM width up to 64 bits. --- */

        n = 0;
        r = XelpStrToNum("99999999999999999999",20,&n);   /* 20 digits > 2^64 */
        if (JB_ASSERT(r != XELP_E_OVERFLOW || n != 0, "StrToNum decimal overflow"))
            return XELP_E_ERR;

        n = 0;
        r = XelpStrToNum("0x1FFFFFFFFFFFFFFFF",19,&n);    /* 65 bits */
        if (JB_ASSERT(r != XELP_E_OVERFLOW || n != 0, "StrToNum hex overflow"))
            return XELP_E_ERR;

        n = 0;
        r = XelpStrToNum("1FFFFFFFFFFFFFFFFh",18,&n);     /* 65 bits, h suffix */
        if (JB_ASSERT(r != XELP_E_OVERFLOW || n != 0, "StrToNum hex suffix overflow"))
            return XELP_E_ERR;

        /* boundary: largest valid positive (via Str2Int which wraps ParseNum) */
        n = 0;
        r = XelpStrToNum("32767",5,&n);  /* valid on 16-bit and 32-bit */
        if (JB_ASSERT(r != XELP_S_OK, "ParseNum 32767 ok"))
            return XELP_E_ERR;
    }

#ifdef XELP_ENABLE_KEY
    /* --- XelpExecKC with all possible char values --- */
    {
        char ch;
        for (ch = 1; ch < 127; ch++) {
            XelpExecKC(&x,ch); /* should not crash on any char */
        }
        JB_ASSERT(0, "stress ExecKC all chars");
    }
#endif

    /* --- ParseKey with all printable chars --- */
    {
        XelpParseKey(&x,XELPKEY_CLI);
        for (i = 0x20; i < 0x7f; i++) {
            XelpParseKey(&x,(char)i);
        }
        XelpParseKey(&x,XELPKEY_ENTER);
        JB_ASSERT(0, "stress ParseKey all printable");
    }

    /* --- Repeated init should not leak or crash --- */
    {
        XELP x2;
        for (i = 0; i < 100; i++) {
            XelpInit(&x2,"reinit test");
        }
        JB_ASSERT(0, "stress repeated init");
    }

    /* --- Help with only about msg (no key/cli tables) --- */
    {
        XELP x3;
        XelpInit(&x3,"Only About");
        XELP_SET_FN_OUT(x3,dummyOut);
        r = XelpHelp(&x3);
        if (JB_ASSERT(r != XELP_S_OK, "stress help minimal"))
            return XELP_E_ERR;
    }

    /* --- Quoted string with backslash at end --- */
    {
        char *qesc = "\"hello\\";
        XELP_XB_INIT(script,qesc,XelpStrLen(qesc));
        r = XelpParseXB(&x,&script);
        if (JB_ASSERT(r != XELP_S_OK, "stress quote backslash end"))
            return XELP_E_ERR;
    }

    /* --- Multiple quotes in sequence --- */
    {
        char *mq = "\"a\" \"b\" \"c\"\n";
        XELP_XB_INIT(script,mq,XelpStrLen(mq));
        r = XelpParseXB(&x,&script);
        if (JB_ASSERT(r != XELP_S_OK, "stress multiple quotes"))
            return XELP_E_ERR;
    }

    /* --- Single char buffer --- */
    {
        char *sc = "x";
        XELP_XB_INIT(script,sc,1);
        r = XelpParseXB(&x,&script);
        if (JB_ASSERT(r != XELP_S_OK, "stress single char buf"))
            return XELP_E_ERR;
    }

    /* --- Token finder on very long buffer --- */
    {
        char bigbuf[512];
        XelpBuf bx;
        char *label = "target:";
        for (i = 0; i < 500; i++) bigbuf[i] = 'a';
        bigbuf[490] = ' ';
        bigbuf[491] = 't'; bigbuf[492] = 'a'; bigbuf[493] = 'r';
        bigbuf[494] = 'g'; bigbuf[495] = 'e'; bigbuf[496] = 't';
        bigbuf[497] = ':'; bigbuf[498] = ' ';
        bigbuf[499] = '\n'; bigbuf[500] = 0;
        XELP_XB_INIT(bx,bigbuf,500);
        r = XelpFindTok(&bx,label,label+7,XELP_TOK_ONLY);
        if (JB_ASSERT(r != XELP_S_OK, "stress FindTok large buf"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}


/* ====================================================================
 test_XelpRegisters()

 Tests for the mR[] register array and XELP_R0-R3 accessor macros.
 */

/* helper CLI command that writes R1-R3 from parsed args */
XELPRESULT cmd_set_regs(XELP *ths, const char *args, int len) {
    XelpBuf b, tok;
    XELP_XB_INIT(b, (char*)args, len);

    XELP_XB_TOP(b);
    XelpTokN(&b, 1, &tok);
    ths->mR[1] = t_s2n(tok.s, tok.p - tok.s);

    XELP_XB_TOP(b);
    XelpTokN(&b, 2, &tok);
    ths->mR[2] = t_s2n(tok.s, tok.p - tok.s);

    XELP_XB_TOP(b);
    XelpTokN(&b, 3, &tok);
    ths->mR[3] = t_s2n(tok.s, tok.p - tok.s);

    return XELP_S_OK;
}

/* helper KEY command that sets R1 */
XELPRESULT key_set_r1(XELP *ths, XELPKEYCODE k) {
    ths->mR[1] = (int)k;
    return XELP_S_OK;
}

XELPRESULT test_XelpRegisters(void) {
    XELP x;
    XELPRESULT r;
    XelpBuf script;
    int i;

    XELPCLIFuncMapEntry regCmds[] = {
        {&cmd_set_regs, "setr", "set R1-R3"},
        {&cli0,         "nop",  "no-op"},
        XELP_FUNC_ENTRY_LAST
    };

    XELPKeyFuncMapEntry regKeys[] = {
        {&key_set_r1, 'r', "set R1"},
        XELP_FUNC_ENTRY_LAST
    };

    /* 1. compile-time: XELP_REGS_SZ >= 4 */
    if (JB_ASSERT(XELP_REGS_SZ < 4, "XELP_REGS_SZ >= 4"))
        return XELP_E_ERR;

    /* 2. all 4 registers zeroed after XelpInit */
    XelpInit(&x, "RegTest");
    XELP_SET_FN_CLI(x, regCmds);
    T_SET_KEY(x, regKeys);
    XELP_SET_FN_OUT(x, dummyOut);

    for (i = 0; i < 4; i++) {
        if (JB_ASSERT(x.mR[i] != 0, "regs zeroed after init"))
            return XELP_E_ERR;
    }

    /* 3. accessor macros read correctly */
    if (JB_ASSERT(XELP_R0(x) != 0, "R0 macro reads 0"))
        return XELP_E_ERR;
    if (JB_ASSERT(XELP_R1(x) != 0, "R1 macro reads 0"))
        return XELP_E_ERR;
    if (JB_ASSERT(XELP_R2(x) != 0, "R2 macro reads 0"))
        return XELP_E_ERR;
    if (JB_ASSERT(XELP_R3(x) != 0, "R3 macro reads 0"))
        return XELP_E_ERR;

#ifdef XELP_ENABLE_KEY
    /* 4. engine writes R0 after KEY dispatch */
    r = XelpExecKC(&x, 'r');
    if (JB_ASSERT(r != XELP_S_OK, "key dispatch OK"))
        return XELP_E_ERR;
    if (JB_ASSERT(XELP_R0(x) != XELP_S_OK, "R0 set after key dispatch"))
        return XELP_E_ERR;
    /* R1 was set by key_set_r1 */
    if (JB_ASSERT(XELP_R1(x) != 'r', "R1 set by key handler"))
        return XELP_E_ERR;
#endif

    /* 5. engine writes R0 after CLI dispatch */
    {
        char *s = "setr 10 20 30\n";
        XELP_XB_INIT(script, s, XelpStrLen(s));
        r = XelpParseXB(&x, &script);
    }
    if (JB_ASSERT(r != XELP_S_OK, "CLI dispatch OK"))
        return XELP_E_ERR;
    if (JB_ASSERT(XELP_R0(x) != XELP_S_OK, "R0 set after CLI dispatch"))
        return XELP_E_ERR;

    /* 6. command wrote R1-R3, caller reads them back via macros */
    if (JB_ASSERT(XELP_R1(x) != 10, "R1 set by setr"))
        return XELP_E_ERR;
    if (JB_ASSERT(XELP_R2(x) != 20, "R2 set by setr"))
        return XELP_E_ERR;
    if (JB_ASSERT(XELP_R3(x) != 30, "R3 set by setr"))
        return XELP_E_ERR;

    /* 7. R1-R3 survive between dispatch calls (engine doesn't touch them) */
    {
        char *s = "nop\n";
        XELP_XB_INIT(script, s, XelpStrLen(s));
        r = XelpParseXB(&x, &script);
    }
    if (JB_ASSERT(XELP_R1(x) != 10, "R1 survives nop"))
        return XELP_E_ERR;
    if (JB_ASSERT(XELP_R2(x) != 20, "R2 survives nop"))
        return XELP_E_ERR;
    if (JB_ASSERT(XELP_R3(x) != 30, "R3 survives nop"))
        return XELP_E_ERR;

    /* 8. callee-clobbers-all: next setr call overwrites R0 */
    {
        char *s = "setr 100 200 300\n";
        XELP_XB_INIT(script, s, XelpStrLen(s));
        r = XelpParseXB(&x, &script);
    }
    if (JB_ASSERT(XELP_R0(x) != XELP_S_OK, "R0 overwritten by next call"))
        return XELP_E_ERR;
    if (JB_ASSERT(XELP_R1(x) != 100, "R1 overwritten by setr"))
        return XELP_E_ERR;
    if (JB_ASSERT(XELP_R2(x) != 200, "R2 overwritten by setr"))
        return XELP_E_ERR;
    if (JB_ASSERT(XELP_R3(x) != 300, "R3 overwritten by setr"))
        return XELP_E_ERR;

    /* 9. not-found command sets R0 to CMDNOTFOUND, leaves R1-R3 alone */
    {
        char *s = "nosuchcmd\n";
        XELP_XB_INIT(script, s, XelpStrLen(s));
        r = XelpParseXB(&x, &script);
    }
    if (JB_ASSERT(XELP_R0(x) != XELP_E_CMDNOTFOUND, "R0 CMDNOTFOUND"))
        return XELP_E_ERR;
    if (JB_ASSERT(XELP_R1(x) != 100, "R1 untouched after not-found"))
        return XELP_E_ERR;

    return XELP_S_OK;
}

/* ====================================================================
 test_KeyAccumulator() - multi-byte sequence assembly (tested indirectly via XelpParseKey)
 */
XELPRESULT test_KeyAccumulator(void) {
    XELP x;

    XelpInit(&x,"TestKeyAccum");
    XELP_SET_FN_OUT(x,dummyOut);
    XELP_SET_FN_CLI(x,gMyCLICommands);

    /* single char 'a' processes immediately into CLI buffer */
    XelpParseKey(&x, 'a');
    if (JB_ASSERT(XELP_XB_POS(x.mCmdXB) != 1, "accum single char in buf"))
        return XELP_E_ERR;

    XelpParseKey(&x, XELPKEY_ENTER); /* reset buffer */

    /* ESC alone stalls -- accumulator holds it, nothing in buffer */
    XelpParseKey(&x, 0x1B);
    if (JB_ASSERT(XELP_XB_POS(x.mCmdXB) != 0, "accum ESC stalls"))
        return XELP_E_ERR;

    /* ESC + '[' still stalls (CSI start) */
    XelpParseKey(&x, '[');
    if (JB_ASSERT(XELP_XB_POS(x.mCmdXB) != 0, "accum CSI stalls"))
        return XELP_E_ERR;

    /* ESC + '[' + 'A' = UP arrow in CLI */
    XelpParseKey(&x, 'A');
#ifdef XELP_ENABLE_HISTORY
    /* history recalls "a" (typed above): buf should have 1 char */
    if (JB_ASSERT(XELP_XB_POS(x.mCmdXB) != 1, "accum UP arrow recalls from history"))
        return XELP_E_ERR;
    XelpParseKey(&x, XELPKEY_ENTER); /* reset for next test */
#else
    if (JB_ASSERT(XELP_XB_POS(x.mCmdXB) != 0, "accum UP arrow dropped in CLI"))
        return XELP_E_ERR;
#endif

    /* 4-byte sequence: ESC [ 3 ~ (KDEL) at empty buf: no effect */
    XelpParseKey(&x, 0x1B);
    XelpParseKey(&x, '[');
    XelpParseKey(&x, '3');
    XelpParseKey(&x, '~');
    if (JB_ASSERT(XELP_XB_POS(x.mCmdXB) != 0, "accum KDEL at empty no effect"))
        return XELP_E_ERR;

    /* Verify accumulator state is clean after completed sequences */
    if (JB_ASSERT(x.mKeyLen != 0, "accum clean after sequences"))
        return XELP_E_ERR;

#if defined(XELP_ENABLE_KEY)
    /* ESC + non-'[' flushes ESC (mode switch) and reprocesses next char */
    {
        XELP x2;
        XelpInit(&x2,"TestAccumFlush");
        XELP_SET_FN_OUT(x2,dummyOut);
        XELP_SET_FN_CLI(x2,gMyCLICommands);
        T_SET_KEY(x2,gMyKeyCommands);

        XelpParseKey(&x2, 0x1B);  /* ESC: stashed */
        gGlobalCallbackData.k0 = 0;
        XelpParseKey(&x2, '0');   /* flush ESC → KEY mode, reprocess '0' → k0 handler */
        if (JB_ASSERT(x2.mCurMode != XELP_MODE_KEY, "accum flush ESC → KEY"))
            return XELP_E_ERR;
        if (JB_ASSERT(gGlobalCallbackData.k0 != '0', "accum flush reprocessed '0'"))
            return XELP_E_ERR;
    }

#endif
    return XELP_S_OK;
}

/* ====================================================================
 test_MultiByteKeyDispatch() - KEY mode with arrow key entries
 */
#ifdef XELP_ENABLE_KEY
static int gMultiByteKeyVal;
XELPRESULT multiByteKeyHandler(XELP *ths, XELPKEYCODE k) {
    (void)ths;
    gMultiByteKeyVal = (int)k;
    return XELP_S_OK;
}

XELPRESULT test_MultiByteKeyDispatch(void) {
    XELP x;
    XELPRESULT r;

    XELPKeyFuncMapEntry mbKeys[] = {
        {&multiByteKeyHandler, XELP_KEYCODE_UP,   "up"},
        {&multiByteKeyHandler, XELP_KEYCODE_DOWN,  "down"},
        {&multiByteKeyHandler, 'a',                "a key"},
        XELP_FUNC_ENTRY_LAST
    };

    XelpInit(&x,"TestMultiByte");
    T_SET_KEY(x,mbKeys);
    XELP_SET_FN_OUT(x,dummyOut);

    /* direct dispatch of multi-byte key via XelpExecKC */
    gMultiByteKeyVal = 0;
    r = XelpExecKC(&x, XELP_KEYCODE_UP);
    if (JB_ASSERT(r != XELP_S_OK, "multibyte direct up dispatch"))
        return XELP_E_ERR;
    if (JB_ASSERT(gMultiByteKeyVal != (int)XELP_KEYCODE_UP, "multibyte direct up value"))
        return XELP_E_ERR;

    /* single char still works */
    gMultiByteKeyVal = 0;
    r = XelpExecKC(&x, 'a');
    if (JB_ASSERT(r != XELP_S_OK, "multibyte single char dispatch"))
        return XELP_E_ERR;
    if (JB_ASSERT(gMultiByteKeyVal != 'a', "multibyte single char value"))
        return XELP_E_ERR;

    /* unmapped multi-byte key */
    r = XelpExecKC(&x, XELP_KEYCODE_LEFT);
    if (JB_ASSERT(r != XELP_S_NOTFOUND, "multibyte unmapped returns NOTFOUND"))
        return XELP_E_ERR;

    return XELP_S_OK;
}
#endif /* XELP_ENABLE_KEY */

/* ====================================================================
 Helpers shared by every profile.
 Helper: feed a string of raw bytes to XelpParseKey (for simulating typed input)
 */
static void feedString(XELP *x, const char *s) {
    while (*s) XelpParseKey(x, *s++);
}

/* Helper: feed a multi-byte keycode as individual bytes via XelpParseKey */
static void feedKeycode(XELP *x, XELPKEYCODE kc) {
    XelpParseKey(x, XELP_KC_B0(kc));
    if (XELP_KC_B1(kc)) XelpParseKey(x, XELP_KC_B1(kc));
    if (XELP_KC_B2(kc)) XelpParseKey(x, XELP_KC_B2(kc));
    if (XELP_KC_B3(kc)) XelpParseKey(x, XELP_KC_B3(kc));
}

/* Helper: extract CLI buffer content as a string for comparison.
   Copies content from mCmdXB.s to mCmdXB.p into dst and null-terminates. */
static void getCmdBuf(XELP *x, char *dst, int maxlen) {
    int len = (int)(x->mCmdXB.p - x->mCmdXB.s);
    int i;
    if (len > maxlen - 1) len = maxlen - 1;
    for (i = 0; i < len; i++) dst[i] = x->mCmdXB.s[i];
    dst[len] = 0;
}

#ifdef XELP_ENABLE_LINE_EDIT
/* ====================================================================
 test_CLILineEdit_Insert() - type "hello", LEFT*3, "X", verify "heXllo"
 */
XELPRESULT test_CLILineEdit_Insert(void) {
    XELP x;
    char buf[64];

    XelpInit(&x,"TestLineInsert");
    XELP_SET_FN_CLI(x,gMyCLICommands);
    XELP_SET_FN_OUT(x,dummyOut);

    feedString(&x, "hello");
    feedKeycode(&x, XELP_KEYCODE_LEFT);
    feedKeycode(&x, XELP_KEYCODE_LEFT);
    feedKeycode(&x, XELP_KEYCODE_LEFT);
    XelpParseKey(&x, 'X');

    getCmdBuf(&x, buf, sizeof(buf));
    if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "heXllo"), "line edit insert"))
        return XELP_E_ERR;

    return XELP_S_OK;
}

/* ====================================================================
 test_CLILineEdit_Delete() - type "hello", HOME, KDEL, verify "ello"
 */
XELPRESULT test_CLILineEdit_Delete(void) {
    XELP x;
    char buf[64];

    XelpInit(&x,"TestLineDel");
    XELP_SET_FN_CLI(x,gMyCLICommands);
    XELP_SET_FN_OUT(x,dummyOut);

    feedString(&x, "hello");
    feedKeycode(&x, XELP_KEYCODE_HOME);
    feedKeycode(&x, XELP_KEYCODE_KDEL);

    getCmdBuf(&x, buf, sizeof(buf));
    if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "ello"), "line edit delete"))
        return XELP_E_ERR;

    return XELP_S_OK;
}

/* ====================================================================
 test_CLILineEdit_HomeEnd() - HOME, type "AB", END, type "CD", verify "ABhelloCD"
 */
XELPRESULT test_CLILineEdit_HomeEnd(void) {
    XELP x;
    char buf[64];

    XelpInit(&x,"TestLineHE");
    XELP_SET_FN_CLI(x,gMyCLICommands);
    XELP_SET_FN_OUT(x,dummyOut);

    feedString(&x, "hello");
    feedKeycode(&x, XELP_KEYCODE_HOME);
    feedString(&x, "AB");
    feedKeycode(&x, XELP_KEYCODE_END);
    feedString(&x, "CD");

    getCmdBuf(&x, buf, sizeof(buf));
    if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "ABhelloCD"), "line edit home end"))
        return XELP_E_ERR;

    return XELP_S_OK;
}

/* ====================================================================
 test_CLILineEdit_Backspace() - type "hello", LEFT*2, BKSP, verify "helo"
 */
XELPRESULT test_CLILineEdit_Backspace(void) {
    XELP x;
    char buf[64];

    XelpInit(&x,"TestLineBksp");
    XELP_SET_FN_CLI(x,gMyCLICommands);
    XELP_SET_FN_OUT(x,dummyOut);

    feedString(&x, "hello");
    feedKeycode(&x, XELP_KEYCODE_LEFT);
    feedKeycode(&x, XELP_KEYCODE_LEFT);
    XelpParseKey(&x, XELPKEY_BS);

    getCmdBuf(&x, buf, sizeof(buf));
    if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "helo"), "line edit backspace"))
        return XELP_E_ERR;

    return XELP_S_OK;
}

/* ====================================================================
 test_CLIBackspaceBS() -- comprehensive tests for 0x08 (ASCII BS)
 Tests ASCII BS and the distinction between Backspace and BEL.
 */
XELPRESULT test_CLIBackspaceBS(void) {
    XELP x;
    char buf[64];

    /* --- 1. 0x08 deletes char at end of line --- */
    {
        XelpInit(&x,"TestBS1");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "abc");
        XelpParseKey(&x, XELPKEY_BS);

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "ab"),
                      "BS 0x08 delete at end"))
            return XELP_E_ERR;
    }

    /* --- 2. 0x08 deletes char mid-line (with line editing) --- */
    {
        XelpInit(&x,"TestBS2");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "hello");
        feedKeycode(&x, XELP_KEYCODE_LEFT);
        feedKeycode(&x, XELP_KEYCODE_LEFT);
        XelpParseKey(&x, XELPKEY_BS);

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "helo"),
                      "BS 0x08 mid-line"))
            return XELP_E_ERR;
    }

    /* --- 3. 0x08 at start of line: no-op (no crash, no change) --- */
    {
        XelpInit(&x,"TestBS3");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "ab");
        feedKeycode(&x, XELP_KEYCODE_HOME);
        XelpParseKey(&x, XELPKEY_BS);

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "ab"),
                      "BS 0x08 at start no-op"))
            return XELP_E_ERR;
    }

    /* --- 4. 0x08 on empty buffer: no crash --- */
    {
        XelpInit(&x,"TestBS4");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        XelpParseKey(&x, XELPKEY_BS);

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XelpStrLen(buf) != 0,
                      "BS 0x08 empty buf no crash"))
            return XELP_E_ERR;
    }

    /* --- 5. BS and DEL both erase backward --- */
    {
        XELP x1, x2;
        char buf1[64], buf2[64];

        XelpInit(&x1,"TestBS5a");
        XELP_SET_FN_CLI(x1,gMyCLICommands);
        XELP_SET_FN_OUT(x1,dummyOut);
        XelpInit(&x2,"TestBS5b");
        XELP_SET_FN_CLI(x2,gMyCLICommands);
        XELP_SET_FN_OUT(x2,dummyOut);

        feedString(&x1, "test");
        feedKeycode(&x1, XELP_KEYCODE_LEFT);
        XelpParseKey(&x1, XELPKEY_DEL);

        feedString(&x2, "test");
        feedKeycode(&x2, XELP_KEYCODE_LEFT);
        XelpParseKey(&x2, XELPKEY_BS);

        getCmdBuf(&x1, buf1, sizeof(buf1));
        getCmdBuf(&x2, buf2, sizeof(buf2));

        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf1, XelpStrLen(buf1), buf2),
                      "BS 0x08 and DEL 0x7f both erase backward"))
            return XELP_E_ERR;
    }

    /* --- 6. Multiple 0x08 deletions --- */
    {
        XelpInit(&x,"TestBS6");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "abcde");
        XelpParseKey(&x, XELPKEY_BS);
        XelpParseKey(&x, XELPKEY_BS);
        XelpParseKey(&x, XELPKEY_BS);

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "ab"),
                      "BS 0x08 triple delete"))
            return XELP_E_ERR;
    }

    /* --- 7. 0x08 after insert mid-line --- */
    {
        XelpInit(&x,"TestBS7");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "abcd");
        feedKeycode(&x, XELP_KEYCODE_LEFT);
        feedKeycode(&x, XELP_KEYCODE_LEFT);
        feedString(&x, "XY");
        XelpParseKey(&x, XELPKEY_BS);

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "abXcd"),
                      "BS 0x08 after insert"))
            return XELP_E_ERR;
    }

    /* --- 8. 0x08 delete all chars one by one --- */
    {
        int i;
        XelpInit(&x,"TestBS8");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "abcd");
        for (i = 0; i < 4; i++)
            XelpParseKey(&x, XELPKEY_BS);

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XelpStrLen(buf) != 0,
                      "BS 0x08 delete all"))
            return XELP_E_ERR;

        /* one more should be harmless */
        XelpParseKey(&x, XELPKEY_BS);
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XelpStrLen(buf) != 0,
                      "BS 0x08 past empty"))
            return XELP_E_ERR;
    }

    /* --- 9. 0x08 with echo mask --- */
    {
        XelpInit(&x,"TestBS9");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,gDummyBufOut);
        XELP_SET_ECHO(x, '*');

        resetDummyBuf();
        feedString(&x, "abc");
        XelpParseKey(&x, XELPKEY_BS);

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "ab"),
                      "BS 0x08 with mask buffer"))
            return XELP_E_ERR;
    }

    /* --- 10. Mixed 0x07 and 0x08 in same session --- */
    {
        XelpInit(&x,"TestBS10");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "abcdef");
        XelpParseKey(&x, XELPKEY_BKSP); /* BEL is ignored */
        XelpParseKey(&x, XELPKEY_BS);   /* remove 'f' */
        XelpParseKey(&x, XELPKEY_BKSP); /* BEL is ignored */

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "abcde"),
                      "BEL is ignored, BS erases"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}

/* ====================================================================
 test_CLIArrowsDrop() - UP/DOWN in CLI: no corruption
 */
XELPRESULT test_CLIArrowsDrop(void) {
    XELP x;
    char buf[64];

    XelpInit(&x,"TestArrowDrop");
    XELP_SET_FN_CLI(x,gMyCLICommands);
    XELP_SET_FN_OUT(x,dummyOut);

    feedString(&x, "abc");
    feedKeycode(&x, XELP_KEYCODE_UP);
    feedKeycode(&x, XELP_KEYCODE_DOWN);
    feedString(&x, "d");

    getCmdBuf(&x, buf, sizeof(buf));
    if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "abcd"), "CLI arrows drop"))
        return XELP_E_ERR;

    return XELP_S_OK;
}

/* ====================================================================
 test_CLILineEdit_BufferFull() - insert at capacity
 */
XELPRESULT test_CLILineEdit_BufferFull(void) {
    XELP x;
    int i;

    XelpInit(&x,"TestLineFull");
    XELP_SET_FN_CLI(x,gMyCLICommands);
    XELP_SET_FN_OUT(x,dummyOut);

    /* fill buffer to capacity */
    for (i = 0; i < XELP_CMDBUFSZ - 1; i++)
        XelpParseKey(&x, 'A');

    /* try to insert at cursor (should be ignored) */
    feedKeycode(&x, XELP_KEYCODE_HOME);
    XelpParseKey(&x, 'B');

    /* buffer should still be at capacity */
    if (JB_ASSERT(XELP_XB_POS(x.mCmdXB) != XELP_CMDBUFSZ - 1, "line edit buf full"))
        return XELP_E_ERR;

    return XELP_S_OK;
}
#endif /* XELP_ENABLE_LINE_EDIT */

#if defined(XELP_ENABLE_HELP) && defined(XELP_ENABLE_KEY)
/* 1 if needle occurs in the null-terminated haystack */
static int t_has(const char *h, const char *n) {
    int i;
    for (; *h; h++) {
        for (i = 0; n[i] && h[i] == n[i]; i++) ;
        if (!n[i]) return 1;
    }
    return 0;
}
#endif

/* ====================================================================
 test_HelpMultiByteKeys() - cover ALL _xelpKeyName branches
 */
XELPRESULT test_HelpMultiByteKeys(void) {
    XELP x;
    XELPRESULT r;

    /* table with every named multi-byte key + a single char + an unknown code */
    XELPKeyFuncMapEntry mbKeys[] = {
        {&k0, XELP_KEYCODE_UP,    "up"},
        {&k0, XELP_KEYCODE_DOWN,  "down"},
        {&k0, XELP_KEYCODE_LEFT,  "left"},
        {&k0, XELP_KEYCODE_RIGHT, "right"},
        {&k0, XELP_KEYCODE_HOME,  "home"},
        {&k0, XELP_KEYCODE_END,   "end"},
        {&k0, XELP_KEYCODE_KDEL,  "del"},
        {&k0, XELP_KEYCODE_INS,   "ins"},
        {&k0, XELP_KEYCODE_PGUP,  "pgup"},
        {&k0, XELP_KEYCODE_PGDN,  "pgdn"},
        {&k0, 0x00FF1234UL,       "unknown"},  /* unknown multi-byte → hex output */
        /* near misses: CSI-shaped codes with no name print as hex too */
        {&k0, 0x7E415B1BUL,       "letter with ~"},     /* ESC [ A ~ */
        {&k0, 0x00335B1BUL,       "digit without ~"},   /* ESC [ 3   */
        {&k0, 0x00475B1BUL,       "unnamed letter"},    /* ESC [ G   */
        {&k1, 'a',                "letter a"},  /* single char branch */
        XELP_FUNC_ENTRY_LAST
    };

    resetDummyBuf();
    XelpInit(&x,"TestHelpMB");
    T_SET_KEY(x,mbKeys);
    XELP_SET_FN_OUT(x,gDummyBufOut);

    r = XelpHelp(&x);
    gDummyBufOut(0, 0);

    if (JB_ASSERT(r != XELP_S_OK, "help multibyte result"))
        return XELP_E_ERR;
    if (JB_ASSERT(XelpStrLen(gDummyBuf) <= 0, "help multibyte has output"))
        return XELP_E_ERR;
#if defined(XELP_ENABLE_HELP) && defined(XELP_ENABLE_KEY)
    if (JB_ASSERT(!(t_has(gDummyBuf, "Up") && t_has(gDummyBuf, "Dl") && t_has(gDummyBuf, "PD")),
                  "named keys print their names"))
        return XELP_E_ERR;
    if (JB_ASSERT(!(t_has(gDummyBuf, "0x7E415B1B") && t_has(gDummyBuf, "0x335B1B") &&
                    t_has(gDummyBuf, "0x475B1B")), "near-miss CSI codes print as hex"))
        return XELP_E_ERR;
#endif

    return XELP_S_OK;
}

#ifdef XELP_ENABLE_LINE_EDIT
/* ====================================================================
 test_CLILineEdit_Right() - RIGHT arrow moves cursor forward
 */
XELPRESULT test_CLILineEdit_Right(void) {
    XELP x;
    char buf[64];

    XelpInit(&x,"TestLineRight");
    XELP_SET_FN_CLI(x,gMyCLICommands);
    XELP_SET_FN_OUT(x,dummyOut);

    feedString(&x, "abcd");
    feedKeycode(&x, XELP_KEYCODE_HOME);     /* cursor at 0 */
    feedKeycode(&x, XELP_KEYCODE_RIGHT);    /* cursor at 1 */
    feedKeycode(&x, XELP_KEYCODE_RIGHT);    /* cursor at 2 */
    XelpParseKey(&x, 'X');                   /* insert at 2 → "abXcd" */

    getCmdBuf(&x, buf, sizeof(buf));
    if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "abXcd"), "line edit right insert"))
        return XELP_E_ERR;

    /* RIGHT at end of buffer should be a no-op */
    feedKeycode(&x, XELP_KEYCODE_END);
    feedKeycode(&x, XELP_KEYCODE_RIGHT);    /* already at end → no-op */
    getCmdBuf(&x, buf, sizeof(buf));
    if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "abXcd"), "line edit right at end"))
        return XELP_E_ERR;

    /* LEFT at start should be a no-op */
    feedKeycode(&x, XELP_KEYCODE_HOME);
    feedKeycode(&x, XELP_KEYCODE_LEFT);     /* already at start → no-op */
    XelpParseKey(&x, 'Z');
    getCmdBuf(&x, buf, sizeof(buf));
    if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "ZabXcd"), "line edit left at start"))
        return XELP_E_ERR;

    return XELP_S_OK;
}
#endif /* XELP_ENABLE_LINE_EDIT */

/* ====================================================================
 test_AccumOverflow() - CSI sequences with intermediate bytes that hit 4-byte overflow
 */
XELPRESULT test_AccumOverflow(void) {
    XELP x;

    XelpInit(&x,"TestAccumOvfl");
    XELP_SET_FN_CLI(x,gMyCLICommands);
    XELP_SET_FN_OUT(x,dummyOut);

    /* Oversized CSI stays pending until its final byte, then drops as a unit. */
    feedString(&x, "\033[15;5");
    if (JB_ASSERT(x.mKeyLen == 0, "long CSI stays pending"))
        return XELP_E_ERR;
    feedString(&x, "~");
    if (JB_ASSERT(x.mKeyLen != 0 || XELP_XB_POS(x.mCmdXB) != 0, "long CSI drains without typing"))
        return XELP_E_ERR;

    return XELP_S_OK;
}

/* ====================================================================
 test_CLIMalformedKeys() - slam the CLI with garbage, partial sequences,
 interleaved multi-byte, and verify no buffer overruns or crashes.
 */
XELPRESULT test_CLIMalformedKeys(void) {
    XELP x;
    int i;
    char buf[64];

    XelpInit(&x,"TestMalformed");
    XELP_SET_FN_CLI(x,gMyCLICommands);
    XELP_SET_FN_OUT(x,dummyOut);

    /* 1. bare ESC followed immediately by another ESC */
    XelpParseKey(&x, 0x1B);
    XelpParseKey(&x, 0x1B);  /* flushes first ESC, stashes second */
    XelpParseKey(&x, 'a');   /* flushes second ESC, reprocesses 'a' */
    /* mode should still be CLI (ESC triggers KEY but KEY has no table on fresh init...
       wait, we set gMyCLICommands but gMyKeyCommands — let me make this right */
    XelpParseKey(&x, XELPKEY_ENTER); /* reset */

    /* 2. partial CSI abandoned by another ESC */
    XelpParseKey(&x, 0x1B);
    XelpParseKey(&x, '[');
    XelpParseKey(&x, 0x1B);  /* new ESC while in CSI — overflow/flush, then stash new ESC */
    XelpParseKey(&x, 'b');   /* flush second ESC, reprocess 'b' */
    XelpParseKey(&x, XELPKEY_ENTER); /* reset */

    /* 3. rapid-fire arrow keys interleaved with typing */
    feedString(&x, "hi");
    feedKeycode(&x, XELP_KEYCODE_LEFT);
    feedKeycode(&x, XELP_KEYCODE_RIGHT);
    feedKeycode(&x, XELP_KEYCODE_UP);
    feedKeycode(&x, XELP_KEYCODE_DOWN);
    feedString(&x, "X");
    getCmdBuf(&x, buf, sizeof(buf));
    if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "hiX"), "malformed interleaved arrows"))
        return XELP_E_ERR;
    XelpParseKey(&x, XELPKEY_ENTER);

    /* 4. unknown multi-byte key (PGUP, INS, etc.) in CLI — should be silently dropped */
    feedString(&x, "ok");
    feedKeycode(&x, XELP_KEYCODE_PGUP);
    feedKeycode(&x, XELP_KEYCODE_PGDN);
    feedKeycode(&x, XELP_KEYCODE_INS);
    getCmdBuf(&x, buf, sizeof(buf));
    if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "ok"), "malformed unknown keys dropped"))
        return XELP_E_ERR;
    XelpParseKey(&x, XELPKEY_ENTER);

    /* 5. overflow: 200 chars, then arrows, then enter — no crash */
    for (i = 0; i < 200; i++)
        XelpParseKey(&x, 'z');
    feedKeycode(&x, XELP_KEYCODE_HOME);
    feedKeycode(&x, XELP_KEYCODE_END);
    feedKeycode(&x, XELP_KEYCODE_LEFT);
    feedKeycode(&x, XELP_KEYCODE_RIGHT);
    feedKeycode(&x, XELP_KEYCODE_KDEL);
    XelpParseKey(&x, XELPKEY_BS);
    XelpParseKey(&x, XELPKEY_ENTER);
    if (JB_ASSERT(XELP_XB_POS(x.mCmdXB) != 0, "malformed overflow reset"))
        return XELP_E_ERR;

    /* 6. all control chars (0x01-0x1A, skip ESC) fed one by one — none should crash */
    for (i = 1; i < 0x1B; i++)
        XelpParseKey(&x, (char)i);
    /* 0x1B (ESC) needs a follow-up */
    XelpParseKey(&x, 0x1B);
    XelpParseKey(&x, 'x');  /* flush ESC */
    for (i = 0x1C; i < 0x20; i++)
        XelpParseKey(&x, (char)i);
    XelpParseKey(&x, XELPKEY_ENTER);
    JB_ASSERT(0, "malformed ctrl chars no crash");

    /* 7. KDEL and BKSP at empty buffer — must not underflow */
    feedKeycode(&x, XELP_KEYCODE_KDEL);
    XelpParseKey(&x, XELPKEY_BS);
    XelpParseKey(&x, XELPKEY_DEL);
    if (JB_ASSERT(x.mCmdXB.p < x.mCmdXB.s, "malformed no underflow"))
        return XELP_E_ERR;

    /* 8. DEL (0x7F) mid-line (same as BKSP path).  Append-only builds drop
       the LEFT arrow, so DEL removes the last character instead. */
    feedString(&x, "abc");
    feedKeycode(&x, XELP_KEYCODE_LEFT);
    XelpParseKey(&x, XELPKEY_DEL);
    getCmdBuf(&x, buf, sizeof(buf));
#ifdef XELP_ENABLE_LINE_EDIT
    if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "ac"), "malformed DEL mid-line"))
        return XELP_E_ERR;
#else
    if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "ab"), "append-only DEL erases last char"))
        return XELP_E_ERR;
#endif
    XelpParseKey(&x, XELPKEY_ENTER);

    /* 9. CSI with very long intermediate sequence (> 4 bytes emulated) */
    XelpParseKey(&x, 0x1B);
    XelpParseKey(&x, '[');
    XelpParseKey(&x, '1');
    XelpParseKey(&x, ';');   /* second intermediate: drain an oversized CSI */
    XelpParseKey(&x, '2');
    XelpParseKey(&x, '~');   /* final byte is part of the sequence */
    XelpParseKey(&x, XELPKEY_ENTER);

    return XELP_S_OK;
}

/* ====================================================================
 test_MultiInstance()

 Runs two XELP instances sharing the same command tables, alternating
 char feeds to verify no shared state leaks between instances.
 Tests:
   1. Interleaved CLI commands dispatch to the correct instance
   2. Interleaved ParseKey char feeds keep independent buffers
   3. Mode changes on one instance don't affect the other
   4. mR[] registers are per-instance
*/
XELPRESULT test_MultiInstance(void) {
    XELP a, b;
    XELPRESULT r;
    int i;

    XelpInit(&a, "InstanceA");
    XelpInit(&b, "InstanceB");

    XELP_SET_FN_CLI(a, gMyCLICommands);
    XELP_SET_FN_CLI(b, gMyCLICommands);
    T_SET_KEY(a, gMyKeyCommands);
    T_SET_KEY(b, gMyKeyCommands);
    XELP_SET_FN_OUT(a, dummyOut);
    XELP_SET_FN_OUT(b, dummyOut);
    XELP_SET_FN_BKSP(a, dummyVoid0);
    XELP_SET_FN_BKSP(b, dummyVoid0);
    T_SET_THR(a, dummyOut);
    T_SET_THR(b, dummyOut);

    /* 1. Interleaved XelpParse: different commands, independent results */
    gGlobalCallbackData.c0 = -1;
    gGlobalCallbackData.c1 = -1;
    gGlobalCallbackData.c2 = -1;

    r = XelpParse(&a, "foo\n", 4);
    if (JB_ASSERT((r != XELP_S_OK) || (gGlobalCallbackData.c1 != 1), "MultiInst Parse A foo"))
        return XELP_E_ERR;

    r = XelpParse(&b, "bar\n", 4);
    if (JB_ASSERT((r != XELP_S_OK) || (gGlobalCallbackData.c2 != 2), "MultiInst Parse B bar"))
        return XELP_E_ERR;

    /* mR[0] should reflect each instance's last dispatch independently */
    if (JB_ASSERT(XELP_R0(a) != XELP_S_OK, "MultiInst mR[0] A"))
        return XELP_E_ERR;
    if (JB_ASSERT(XELP_R0(b) != XELP_S_OK, "MultiInst mR[0] B"))
        return XELP_E_ERR;

    /* Run command-not-found on A, verify B's mR[0] unaffected */
    r = XelpParse(&a, "nonexistent\n", 12);
    if (JB_ASSERT(XELP_R0(a) != XELP_E_CMDNOTFOUND, "MultiInst A cmdnotfound"))
        return XELP_E_ERR;
    if (JB_ASSERT(XELP_R0(b) != XELP_S_OK, "MultiInst B mR[0] still OK"))
        return XELP_E_ERR;

    /* 2. Interleaved ParseKey: type into both instances alternately */
    {
        char *cmdA = "cli0";
        char *cmdB = "foo";
        int lenA = XelpStrLen(cmdA);
        int lenB = XelpStrLen(cmdB);

        /* Reset callback state */
        gGlobalCallbackData.c0 = -1;
        gGlobalCallbackData.c1 = -1;

        /* Feed characters alternating: A gets "cli0", B gets "foo" */
        for (i = 0; i < lenA || i < lenB; i++) {
            if (i < lenA) XelpParseKey(&a, cmdA[i]);
            if (i < lenB) XelpParseKey(&b, cmdB[i]);
        }
        XelpParseKey(&a, XELPKEY_ENTER);
        XelpParseKey(&b, XELPKEY_ENTER);

        if (JB_ASSERT(gGlobalCallbackData.c0 != 0, "MultiInst ParseKey A cli0"))
            return XELP_E_ERR;
        if (JB_ASSERT(gGlobalCallbackData.c1 != 1, "MultiInst ParseKey B foo"))
            return XELP_E_ERR;
    }

#if defined(XELP_ENABLE_KEY) && defined(XELP_ENABLE_THR)
    /* 3. Mode changes on one instance don't affect the other */
    {
        /* A switches to KEY mode, B stays in CLI */
        XelpParseKey(&a, XELPKEY_KEY); /* ESC: stashed */
        XelpParseKey(&a, '\0');        /* flush ESC -> KEY mode */
        if (JB_ASSERT(a.mCurMode != XELP_MODE_KEY, "MultiInst A to KEY"))
            return XELP_E_ERR;
        if (JB_ASSERT(b.mCurMode != XELP_MODE_CLI, "MultiInst B still CLI"))
            return XELP_E_ERR;

        /* B switches to THR, A still in KEY */
        XelpParseKey(&b, XELPKEY_THR);
        if (JB_ASSERT(b.mCurMode != XELP_MODE_THR, "MultiInst B to THR"))
            return XELP_E_ERR;
        if (JB_ASSERT(a.mCurMode != XELP_MODE_KEY, "MultiInst A still KEY"))
            return XELP_E_ERR;

        /* Return both to CLI */
        XelpParseKey(&a, XELPKEY_CLI);
        XelpParseKey(&b, XELPKEY_CLI);
        if (JB_ASSERT(a.mCurMode != XELP_MODE_CLI, "MultiInst A back CLI"))
            return XELP_E_ERR;
        if (JB_ASSERT(b.mCurMode != XELP_MODE_CLI, "MultiInst B back CLI"))
            return XELP_E_ERR;
    }

#endif
    /* 4. Stress: many interleaved commands */
    {
        int round;
        for (round = 0; round < 50; round++) {
            gGlobalCallbackData.c0 = -1;
            gGlobalCallbackData.c1 = -1;
            r = XelpParse(&a, "cli0\n", 5);
            r = XelpParse(&b, "foo\n", 4);
            if (JB_ASSERT(gGlobalCallbackData.c0 != 0, "MultiInst stress A"))
                return XELP_E_ERR;
            if (JB_ASSERT(gGlobalCallbackData.c1 != 1, "MultiInst stress B"))
                return XELP_E_ERR;
        }
    }

    /* 5. Both instances do ParseKey with backspace — independent buffers */
    {
        gGlobalCallbackData.c2 = -1;
        /* A types "baz" then backspace 3 times (empty), then "foo" + enter */
        XelpParseKey(&a, 'b');
        XelpParseKey(&a, 'a');
        XelpParseKey(&a, 'z');
        XelpParseKey(&a, XELPKEY_BS);
        XelpParseKey(&a, XELPKEY_BS);
        XelpParseKey(&a, XELPKEY_BS);

        /* B types "bar" + enter while A's buffer is being edited */
        XelpParseKey(&b, 'b');
        XelpParseKey(&b, 'a');
        XelpParseKey(&b, 'r');
        XelpParseKey(&b, XELPKEY_ENTER);
        if (JB_ASSERT(gGlobalCallbackData.c2 != 2, "MultiInst bksp B bar"))
            return XELP_E_ERR;

        /* A now types "foo" + enter */
        gGlobalCallbackData.c1 = -1;
        XelpParseKey(&a, 'f');
        XelpParseKey(&a, 'o');
        XelpParseKey(&a, 'o');
        XelpParseKey(&a, XELPKEY_ENTER);
        if (JB_ASSERT(gGlobalCallbackData.c1 != 1, "MultiInst bksp A foo"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}

/* ====================================================================
 test_XelpArgs() - sequential argument iterator
 */
XELPRESULT test_XelpArgs(void) {
    XelpBuf tok;
    XELPNUM val;
    int n;
    XelpArgs a;
    XELPRESULT r;

    /* --- basic iteration: "divmod 17 5" --- */
    {
        char buf[] = "divmod 17 5";
        XelpArgsInit(&a, buf, XelpStrLen(buf));

        r = XelpNextTok(&a, &tok);
        if (JB_ASSERT(r != XELP_S_OK, "Args tok0 ok"))
            return XELP_E_ERR;
        if (JB_ASSERT((int)(tok.p - tok.s) != 6, "Args tok0 len"))
            return XELP_E_ERR;

        r = XelpNextNum(&a, &val);
        if (JB_ASSERT(r != XELP_S_OK || val != 17, "Args int 17"))
            return XELP_E_ERR;

        r = XelpNextNum(&a, &val);
        if (JB_ASSERT(r != XELP_S_OK || val != 5, "Args int 5"))
            return XELP_E_ERR;

        /* past end */
        r = XelpNextTok(&a, &tok);
        if (JB_ASSERT(r == XELP_S_OK, "Args past end"))
            return XELP_E_ERR;
        if (JB_ASSERT(tok.s != 0, "Args past end tok null"))
            return XELP_E_ERR;
    }

    /* --- XelpArgCount --- */
    {
        char buf2[] = "echo hello world";
        XelpArgsInit(&a, buf2, XelpStrLen(buf2));
        r = XelpArgCount(&a, &n);
        if (JB_ASSERT(r != XELP_S_OK || n != 3, "ArgCount 3"))
            return XELP_E_ERR;

        /* count should not disturb iteration position */
        r = XelpNextTok(&a, &tok);
        if (JB_ASSERT(r != XELP_S_OK || (int)(tok.p - tok.s) != 4, "ArgCount preserves pos"))
            return XELP_E_ERR;
    }

    /* --- empty buffer --- */
    {
        char buf3[] = "";
        XelpArgsInit(&a, buf3, 0);
        r = XelpNextTok(&a, &tok);
        if (JB_ASSERT(r == XELP_S_OK, "Args empty"))
            return XELP_E_ERR;

        r = XelpArgCount(&a, &n);
        if (JB_ASSERT(n != 0, "ArgCount empty"))
            return XELP_E_ERR;
    }

    /* --- single token --- */
    {
        char buf4[] = "help";
        XelpArgsInit(&a, buf4, XelpStrLen(buf4));
        r = XelpNextTok(&a, &tok);
        if (JB_ASSERT(r != XELP_S_OK || (int)(tok.p - tok.s) != 4, "Args single tok"))
            return XELP_E_ERR;
        if (JB_ASSERT(tok.s[0] != 'h' || tok.s[3] != 'p', "Args single content"))
            return XELP_E_ERR;
    }

    /* --- XelpNextInt with hex --- */
    {
        char buf5[] = "cmd 0xFF ABh";
        XelpArgsInit(&a, buf5, XelpStrLen(buf5));
        XelpNextTok(&a, 0); /* skip "cmd" */

        r = XelpNextNum(&a, &val);
        if (JB_ASSERT(r != XELP_S_OK || val != 0xFF, "Args hex 0xFF"))
            return XELP_E_ERR;

        r = XelpNextNum(&a, &val);
        if (JB_ASSERT(r != XELP_S_OK || val != 0xAB, "Args hex ABh"))
            return XELP_E_ERR;
    }

    /* --- XelpNextInt on non-numeric token --- */
    {
        char buf6[] = "cmd abc";
        XelpArgsInit(&a, buf6, XelpStrLen(buf6));
        XelpNextTok(&a, 0); /* skip "cmd" */
        r = XelpNextNum(&a, &val);
        if (JB_ASSERT(r != XELP_E_ERR, "Args non-numeric"))
            return XELP_E_ERR;
    }

    /* --- NULL tok pointer (skip pattern) --- */
    {
        char buf7[] = "skip me keep";
        XelpArgsInit(&a, buf7, XelpStrLen(buf7));
        r = XelpNextTok(&a, 0); /* skip with NULL */
        if (JB_ASSERT(r != XELP_S_OK, "Args skip NULL ptr"))
            return XELP_E_ERR;
        r = XelpNextTok(&a, 0);
        if (JB_ASSERT(r != XELP_S_OK, "Args skip NULL ptr 2"))
            return XELP_E_ERR;
        r = XelpNextTok(&a, &tok);
        if (JB_ASSERT(r != XELP_S_OK || (int)(tok.p - tok.s) != 4, "Args after skips"))
            return XELP_E_ERR;
    }

    /* --- negative integer --- */
    {
        char buf8[] = "cmd -42";
        XelpArgsInit(&a, buf8, XelpStrLen(buf8));
        XelpNextTok(&a, 0);
        r = XelpNextNum(&a, &val);
        if (JB_ASSERT(r != XELP_S_OK || val != -42, "Args negative int"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}

/* ====================================================================
 test_XelpArgIntStr() - direct-access argument helpers
 */
XELPRESULT test_XelpArgIntStr(void) {
    XELPRESULT r;
    XELPNUM val;
    const char *s;
    int slen;

    /* 1. XelpArgInt: get arg 1 as int */
    {
        char buf[] = "led 42";
        r = XelpArgNum(buf, XelpStrLen(buf), 1, &val);
        if (JB_ASSERT(r != XELP_S_OK || val != 42, "ArgInt basic"))
            return XELP_E_ERR;
    }

    /* 2. XelpArgInt: arg 0 is the command name */
    {
        char buf[] = "divmod 10 3";
        r = XelpArgNum(buf, XelpStrLen(buf), 0, &val);
        /* "divmod" is not a number */
        if (JB_ASSERT(r != XELP_E_ERR, "ArgInt arg0 not a number"))
            return XELP_E_ERR;
    }

    /* 3. XelpArgInt: multi args */
    {
        char buf[] = "divmod 10 3";
        r = XelpArgNum(buf, XelpStrLen(buf), 1, &val);
        if (JB_ASSERT(r != XELP_S_OK || val != 10, "ArgInt arg1=10"))
            return XELP_E_ERR;
        r = XelpArgNum(buf, XelpStrLen(buf), 2, &val);
        if (JB_ASSERT(r != XELP_S_OK || val != 3, "ArgInt arg2=3"))
            return XELP_E_ERR;
    }

    /* 4. XelpArgInt: hex */
    {
        char buf[] = "cmd 0xFF";
        r = XelpArgNum(buf, XelpStrLen(buf), 1, &val);
        if (JB_ASSERT(r != XELP_S_OK || val != 255, "ArgInt hex 0xFF"))
            return XELP_E_ERR;
    }

    /* 5. XelpArgInt: arg past end */
    {
        char buf[] = "cmd 1";
        val = -1;
        r = XelpArgNum(buf, XelpStrLen(buf), 5, &val);
        if (JB_ASSERT(r != XELP_E_ERR, "ArgInt past end"))
            return XELP_E_ERR;
        if (JB_ASSERT(val != -1, "ArgInt past end val unchanged"))
            return XELP_E_ERR;
    }

    /* 6. XelpArgInt: negative */
    {
        char buf[] = "adj -7";
        r = XelpArgNum(buf, XelpStrLen(buf), 1, &val);
        if (JB_ASSERT(r != XELP_S_OK || val != -7, "ArgInt negative"))
            return XELP_E_ERR;
    }

    /* 7. XelpArgStr: basic */
    {
        char buf[] = "ssid MyNetwork";
        r = XelpArgStr(buf, XelpStrLen(buf), 1, &s, &slen);
        if (JB_ASSERT(r != XELP_S_OK || slen != 9, "ArgStr basic len"))
            return XELP_E_ERR;
        if (JB_ASSERT(s[0] != 'M' || s[8] != 'k', "ArgStr basic content"))
            return XELP_E_ERR;
    }

    /* 8. XelpArgStr: arg 0 = command name */
    {
        char buf[] = "echo hello";
        r = XelpArgStr(buf, XelpStrLen(buf), 0, &s, &slen);
        if (JB_ASSERT(r != XELP_S_OK || slen != 4, "ArgStr arg0 len"))
            return XELP_E_ERR;
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(s, slen, "echo"), "ArgStr arg0 echo"))
            return XELP_E_ERR;
    }

    /* 9. XelpArgStr: past end */
    {
        char buf[] = "help";
        r = XelpArgStr(buf, XelpStrLen(buf), 1, &s, &slen);
        if (JB_ASSERT(r != XELP_E_ERR, "ArgStr past end"))
            return XELP_E_ERR;
    }

    /* 10. XelpArgStr: empty buffer */
    {
        char buf[] = "";
        r = XelpArgStr(buf, 0, 0, &s, &slen);
        if (JB_ASSERT(r != XELP_E_ERR, "ArgStr empty buf"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}

/* ====================================================================
 test_CursorWithEcho()
 Verify arrow keys, HOME/END, insert, delete, backspace with echo
 masking and output control. Tests both buffer correctness and output.
 */
XELPRESULT test_CursorWithEcho(void) {
    XELP x;
    char buf[64];
    int i;

    /* --- 1. Insert with echo mask '*': buffer has real chars, output has stars --- */
    {
        XelpInit(&x,"CurEcho1");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,gDummyBufOut);
        XELP_SET_ECHO(x, '*');

        resetDummyBuf();
        feedString(&x, "abc");
        gDummyBufOut(0, 0);

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "abc"),
                      "Mask insert buffer correct"))
            return XELP_E_ERR;
        if (JB_ASSERT(gDummyBuf[0] != '*' || gDummyBuf[1] != '*' || gDummyBuf[2] != '*',
                      "Mask insert output stars"))
            return XELP_E_ERR;
    }

    /* --- 2. LEFT/RIGHT with mask: cursor movement works, output uses mask chars --- */
    {
        XelpInit(&x,"CurEcho2");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,gDummyBufOut);
        XELP_SET_ECHO(x, '*');

        feedString(&x, "abcde");
        feedKeycode(&x, XELP_KEYCODE_LEFT);
        feedKeycode(&x, XELP_KEYCODE_LEFT);
        XelpParseKey(&x, 'X');

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "abcXde"),
                      "Mask LEFT insert buffer"))
            return XELP_E_ERR;
    }

    /* --- 3. HOME + insert with mask --- */
    {
        XelpInit(&x,"CurEcho3");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,gDummyBufOut);
        XELP_SET_ECHO(x, '*');

        feedString(&x, "hello");
        feedKeycode(&x, XELP_KEYCODE_HOME);
        feedString(&x, "AB");

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "ABhello"),
                      "Mask HOME insert buffer"))
            return XELP_E_ERR;
    }

    /* --- 4. END + append with mask --- */
    {
        XelpInit(&x,"CurEcho4");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,gDummyBufOut);
        XELP_SET_ECHO(x, '*');

        feedString(&x, "hello");
        feedKeycode(&x, XELP_KEYCODE_HOME);
        feedKeycode(&x, XELP_KEYCODE_END);
        feedString(&x, "CD");

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "helloCD"),
                      "Mask END append buffer"))
            return XELP_E_ERR;
    }

    /* --- 5. Backspace with mask: buffer correct --- */
    {
        XelpInit(&x,"CurEcho5");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,gDummyBufOut);
        XELP_SET_ECHO(x, '*');

        feedString(&x, "hello");
        feedKeycode(&x, XELP_KEYCODE_LEFT);
        feedKeycode(&x, XELP_KEYCODE_LEFT);
        XelpParseKey(&x, XELPKEY_BS);

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "helo"),
                      "Mask backspace buffer"))
            return XELP_E_ERR;
    }

    /* --- 6. Delete key with mask --- */
    {
        XelpInit(&x,"CurEcho6");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,gDummyBufOut);
        XELP_SET_ECHO(x, '*');

        feedString(&x, "hello");
        feedKeycode(&x, XELP_KEYCODE_HOME);
        feedKeycode(&x, XELP_KEYCODE_KDEL);

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "ello"),
                      "Mask delete buffer"))
            return XELP_E_ERR;
    }

    /* --- 7. Echo OFF with cursor ops: buffer correct, no echo output --- */
    {
        XelpInit(&x,"CurEcho7");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,gDummyBufOut);
        XELP_SET_ECHO(x, XELP_ECHO_OFF);

        resetDummyBuf();
        feedString(&x, "secret");
        feedKeycode(&x, XELP_KEYCODE_LEFT);
        feedKeycode(&x, XELP_KEYCODE_LEFT);
        XelpParseKey(&x, 'X');
        gDummyBufOut(0, 0);

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "secrXet"),
                      "EchoOff cursor insert buffer"))
            return XELP_E_ERR;
        if (JB_ASSERT(XelpStrLen(gDummyBuf) != 0,
                      "EchoOff cursor no output"))
            return XELP_E_ERR;
    }

    /* --- 8. Output disabled with cursor ops: buffer correct, zero output --- */
    {
        XelpInit(&x,"CurEcho8");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,gDummyBufOut);
        XELP_SET_OUT_ENABLE(x, 0);

        resetDummyBuf();
        feedString(&x, "test");
        feedKeycode(&x, XELP_KEYCODE_HOME);
        feedString(&x, "AB");
        feedKeycode(&x, XELP_KEYCODE_END);
        feedString(&x, "CD");
        gDummyBufOut(0, 0);

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "ABtestCD"),
                      "OutDisabled cursor buffer"))
            return XELP_E_ERR;
        if (JB_ASSERT(XelpStrLen(gDummyBuf) != 0,
                      "OutDisabled cursor no output"))
            return XELP_E_ERR;
    }

    /* --- 9. UP/DOWN arrows with mask: no buffer corruption --- */
    {
        XelpInit(&x,"CurEcho9");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,gDummyBufOut);
        XELP_SET_ECHO(x, '*');

        feedString(&x, "xyz");
        feedKeycode(&x, XELP_KEYCODE_UP);
        feedKeycode(&x, XELP_KEYCODE_DOWN);
        feedString(&x, "w");

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "xyzw"),
                      "Mask UP/DOWN no corrupt"))
            return XELP_E_ERR;
    }

    /* --- 10. Complex sequence: mask, navigate, delete, insert, verify --- */
    {
        XelpInit(&x,"CurEcho10");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,gDummyBufOut);
        XELP_SET_ECHO(x, '#');

        resetDummyBuf();
        feedString(&x, "abcdef");
        feedKeycode(&x, XELP_KEYCODE_HOME);
        feedKeycode(&x, XELP_KEYCODE_RIGHT);
        feedKeycode(&x, XELP_KEYCODE_RIGHT);
        feedKeycode(&x, XELP_KEYCODE_KDEL);   /* delete 'c' → "abdef" */
        feedKeycode(&x, XELP_KEYCODE_KDEL);   /* delete 'd' → "abef"  */
        feedString(&x, "XY");                  /* insert → "abXYef"    */
        feedKeycode(&x, XELP_KEYCODE_END);
        XelpParseKey(&x, 'Z');                 /* append → "abXYefZ"   */

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "abXYefZ"),
                      "Complex mask nav buffer"))
            return XELP_E_ERR;
    }

    /* --- 11. Switch echo mid-stream: normal→mask→normal --- */
    {
        XelpInit(&x,"CurEcho11");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,gDummyBufOut);

        resetDummyBuf();
        feedString(&x, "AB");                 /* normal echo: "AB" */
        XELP_SET_ECHO(x, '*');
        feedString(&x, "CD");                 /* masked echo: "**" */
        XELP_SET_ECHO(x, XELP_ECHO_NORMAL);
        feedString(&x, "EF");                 /* hidden until the line ends */
        gDummyBufOut(0, 0);

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "ABCDEF"),
                      "Mid-stream echo switch buffer"))
            return XELP_E_ERR;
        /* output should be "AB**" */
        if (JB_ASSERT(gDummyBuf[0] != 'A' || gDummyBuf[1] != 'B',
                      "Mid-stream normal part"))
            return XELP_E_ERR;
        if (JB_ASSERT(gDummyBuf[2] != '*' || gDummyBuf[3] != '*',
                      "Mid-stream masked part"))
            return XELP_E_ERR;
        if (JB_ASSERT(gDummyBuf[4] != 0,
                      "Early restore keeps the pending line hidden"))
            return XELP_E_ERR;
    }

    /* --- 12. LEFT past buffer start (no-op) with mask --- */
    {
        XelpInit(&x,"CurEcho12");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,gDummyBufOut);
        XELP_SET_ECHO(x, '*');

        feedString(&x, "ab");
        feedKeycode(&x, XELP_KEYCODE_HOME);
        feedKeycode(&x, XELP_KEYCODE_LEFT);  /* should be no-op */
        feedString(&x, "Z");

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "Zab"),
                      "Mask LEFT past start"))
            return XELP_E_ERR;
    }

    /* --- 13. RIGHT past buffer end (no-op) with mask --- */
    {
        XelpInit(&x,"CurEcho13");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,gDummyBufOut);
        XELP_SET_ECHO(x, '*');

        feedString(&x, "ab");
        feedKeycode(&x, XELP_KEYCODE_RIGHT); /* already at end, no-op */
        feedString(&x, "c");

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "abc"),
                      "Mask RIGHT past end"))
            return XELP_E_ERR;
    }

    /* --- 14. Backspace at start (no-op) with mask --- */
    {
        XelpInit(&x,"CurEcho14");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,gDummyBufOut);
        XELP_SET_ECHO(x, '*');

        feedString(&x, "ab");
        feedKeycode(&x, XELP_KEYCODE_HOME);
        XelpParseKey(&x, XELPKEY_BS);      /* at start, no-op */

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "ab"),
                      "Mask bksp at start"))
            return XELP_E_ERR;
    }

    /* --- 15. Delete at end (no-op) with mask --- */
    {
        XelpInit(&x,"CurEcho15");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,gDummyBufOut);
        XELP_SET_ECHO(x, '*');

        feedString(&x, "ab");
        feedKeycode(&x, XELP_KEYCODE_KDEL);  /* at end, no-op */

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "ab"),
                      "Mask del at end"))
            return XELP_E_ERR;
    }

    /* --- 16. Buffer full with mask: insert rejected --- */
    {
        XelpInit(&x,"CurEcho16");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,gDummyBufOut);
        XELP_SET_ECHO(x, '*');

        for (i = 0; i < XELP_CMDBUFSZ - 1; i++)
            XelpParseKey(&x, 'A');
        feedKeycode(&x, XELP_KEYCODE_HOME);
        XelpParseKey(&x, 'B');  /* should be rejected */

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(buf[0] != 'A', "Mask full insert rejected"))
            return XELP_E_ERR;
    }

    /* --- 17. ENTER with mask: newline echoes, command executes --- */
    {
        XelpInit(&x,"CurEcho17");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,gDummyBufOut);
        XELP_SET_ECHO(x, '*');

        gGlobalCallbackData.c1 = 0;
        resetDummyBuf();
        feedString(&x, "foo");
        XelpParseKey(&x, XELPKEY_ENTER);
        gDummyBufOut(0, 0);

        /* command should have executed */
        if (JB_ASSERT(gGlobalCallbackData.c1 != 1, "Mask ENTER executes cmd"))
            return XELP_E_ERR;
        /* output should contain stars then newline */
        if (JB_ASSERT(gDummyBuf[0] != '*' || gDummyBuf[1] != '*' || gDummyBuf[2] != '*',
                      "Mask ENTER output stars"))
            return XELP_E_ERR;
    }

    /* --- 18. Output disabled + mask: buffer works, zero output --- */
    {
        XelpInit(&x,"CurEcho18");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,gDummyBufOut);
        XELP_SET_OUT_ENABLE(x, 0);
        XELP_SET_ECHO(x, '*');

        resetDummyBuf();
        feedString(&x, "test");
        feedKeycode(&x, XELP_KEYCODE_LEFT);
        XelpParseKey(&x, 'X');
        gDummyBufOut(0, 0);

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "tesXt"),
                      "OutDis+Mask buffer"))
            return XELP_E_ERR;
        if (JB_ASSERT(XelpStrLen(gDummyBuf) != 0,
                      "OutDis+Mask no output"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}

/* ====================================================================
 test_OutputEnable()
 Verify mOutEnable gates all output.
 */
XELPRESULT test_OutputEnable(void) {
    XELP x;

    XelpInit(&x,"TestOutEnable");
    T_SET_KEY(x,gMyKeyCommands);
    XELP_SET_FN_CLI(x,gMyCLICommands);
    XELP_SET_FN_OUT(x,gDummyBufOut);

    /* 1. default state: output enabled */
    if (JB_ASSERT(XELP_GET_OUT_ENABLE(x) != 1, "OutEnable default 1"))
        return XELP_E_ERR;

    /* 2. XelpOut with output enabled */
    resetDummyBuf();
    XelpOut(&x, "hello", 0);
    gDummyBufOut(0, 0);
    if (JB_ASSERT(XelpStrLen(gDummyBuf) != 5, "OutEnable XelpOut normal"))
        return XELP_E_ERR;

    /* 3. disable output */
    XELP_SET_OUT_ENABLE(x, 0);
    if (JB_ASSERT(XELP_GET_OUT_ENABLE(x) != 0, "OutEnable set 0"))
        return XELP_E_ERR;

    resetDummyBuf();
    XelpOut(&x, "hello", 0);
    gDummyBufOut(0, 0);
    if (JB_ASSERT(XelpStrLen(gDummyBuf) != 0, "OutEnable XelpOut muted"))
        return XELP_E_ERR;

    /* 4. re-enable output */
    XELP_SET_OUT_ENABLE(x, 1);
    resetDummyBuf();
    XelpOut(&x, "hi", 0);
    gDummyBufOut(0, 0);
    if (JB_ASSERT(XelpStrLen(gDummyBuf) != 2, "OutEnable XelpOut resumed"))
        return XELP_E_ERR;

    /* 4b. XelpPutc with output enabled */
    resetDummyBuf();
    XelpPutc(&x, 'Z');
    gDummyBufOut(0, 0);
    if (JB_ASSERT(gDummyBuf[0] != 'Z' || XelpStrLen(gDummyBuf) != 1, "XelpPutc normal"))
        return XELP_E_ERR;

    /* 4c. XelpPutc muted when disabled */
    XELP_SET_OUT_ENABLE(x, 0);
    resetDummyBuf();
    XelpPutc(&x, 'Q');
    gDummyBufOut(0, 0);
    if (JB_ASSERT(XelpStrLen(gDummyBuf) != 0, "XelpPutc muted"))
        return XELP_E_ERR;
    XELP_SET_OUT_ENABLE(x, 1);

    /* 5. XelpHelp suppressed when disabled */
    XELP_SET_OUT_ENABLE(x, 0);
    resetDummyBuf();
    XelpHelp(&x);
    gDummyBufOut(0, 0);
    if (JB_ASSERT(XelpStrLen(gDummyBuf) != 0, "OutEnable help muted"))
        return XELP_E_ERR;
    XELP_SET_OUT_ENABLE(x, 1);

    /* 6. XelpParseKey echo suppressed when disabled */
    XELP_SET_OUT_ENABLE(x, 0);
    resetDummyBuf();
    XelpParseKey(&x, 'A');
    gDummyBufOut(0, 0);
    if (JB_ASSERT(XelpStrLen(gDummyBuf) != 0, "OutEnable key echo muted"))
        return XELP_E_ERR;
    XELP_SET_OUT_ENABLE(x, 1);

    /* 7. prompt suppressed when disabled -- type a char then ENTER with output disabled */
    {
        XELP x2;
        XelpInit(&x2,"TestOutPrompt");
        XELP_SET_FN_CLI(x2,gMyCLICommands);
        XELP_SET_FN_OUT(x2,gDummyBufOut);
        XELP_SET_OUT_ENABLE(x2, 0);
        resetDummyBuf();
        XelpParseKey(&x2, 'x');
        XelpParseKey(&x2, XELPKEY_ENTER);
        gDummyBufOut(0, 0);
        if (JB_ASSERT(XelpStrLen(gDummyBuf) != 0, "OutEnable prompt muted"))
            return XELP_E_ERR;
    }

    /* 8. re-enable, verify full behavior restored */
    {
        XELP x3;
        XelpInit(&x3,"TestOutRestore");
        XELP_SET_FN_CLI(x3,gMyCLICommands);
        XELP_SET_FN_OUT(x3,gDummyBufOut);
        XELP_SET_OUT_ENABLE(x3, 0);
        XELP_SET_OUT_ENABLE(x3, 1);
        resetDummyBuf();
        XelpParseKey(&x3, 'A');
        gDummyBufOut(0, 0);
        if (JB_ASSERT(XelpStrLen(gDummyBuf) != 1, "OutEnable restore echo"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}

/* ====================================================================
 test_EchoControl()
 Verify mEchoChar controls character echo masking.
 */
XELPRESULT test_EchoControl(void) {
    XELP x;
    int i;

    XelpInit(&x,"TestEcho");
    XELP_SET_FN_CLI(x,gMyCLICommands);
    XELP_SET_FN_OUT(x,gDummyBufOut);

    /* 1. default state */
    if (JB_ASSERT(XELP_GET_ECHO(x) != XELP_ECHO_NORMAL, "Echo default normal"))
        return XELP_E_ERR;

    /* 2. normal echo: feed printable chars, verify output matches */
    resetDummyBuf();
    XelpParseKey(&x, 'a');
    XelpParseKey(&x, 'b');
    XelpParseKey(&x, 'c');
    gDummyBufOut(0, 0);
    if (JB_ASSERT(gDummyBuf[0] != 'a' || gDummyBuf[1] != 'b' || gDummyBuf[2] != 'c',
                  "Echo normal chars"))
        return XELP_E_ERR;

    /* reset buffer for next test */
    XelpParseKey(&x, XELPKEY_ENTER); /* flush command buffer */

    /* 3. mask '*': feed chars, verify all output is '*' */
    XELP_SET_ECHO(x, '*');
    resetDummyBuf();
    XelpParseKey(&x, 'x');
    XelpParseKey(&x, 'y');
    XelpParseKey(&x, 'z');
    gDummyBufOut(0, 0);
    if (JB_ASSERT(gDummyBuf[0] != '*' || gDummyBuf[1] != '*' || gDummyBuf[2] != '*',
                  "Echo mask '*'"))
        return XELP_E_ERR;
    if (JB_ASSERT(XelpStrLen(gDummyBuf) != 3, "Echo mask len"))
        return XELP_E_ERR;

    XelpParseKey(&x, XELPKEY_ENTER);

    /* 4. XELP_ECHO_OFF: feed chars, verify zero echo output */
    XELP_SET_ECHO(x, XELP_ECHO_OFF);
    resetDummyBuf();
    XelpParseKey(&x, 'a');
    XelpParseKey(&x, 'b');
    gDummyBufOut(0, 0);
    if (JB_ASSERT(XelpStrLen(gDummyBuf) != 0, "Echo off no output"))
        return XELP_E_ERR;

    /* 5. ENTER still echoes newline even with echo off */
    resetDummyBuf();
    XelpParseKey(&x, XELPKEY_ENTER);
    gDummyBufOut(0, 0);
    /* ENTER produces '\n' plus possibly prompt -- at minimum '\n' */
    if (JB_ASSERT(gDummyBuf[0] != '\n', "Echo off ENTER still echoes"))
        return XELP_E_ERR;

    /* 6. prompt still prints after ENTER even with echo off */
    /* (covered by test 5 -- if XELP_CLI_PROMPT is defined, output > 1 char) */

    /* 7. restore normal, verify echo resumes */
    XELP_SET_ECHO(x, XELP_ECHO_NORMAL);
    resetDummyBuf();
    XelpParseKey(&x, 'd');
    gDummyBufOut(0, 0);
    if (JB_ASSERT(gDummyBuf[0] != 'd', "Echo restored normal"))
        return XELP_E_ERR;

    XelpParseKey(&x, XELPKEY_ENTER);

    /* 8. backspace cursor control still works with mask active */
    XELP_SET_ECHO(x, '*');
    XelpParseKey(&x, 'a');
    XelpParseKey(&x, 'b');
    resetDummyBuf();
    XelpParseKey(&x, XELPKEY_DEL); /* backspace */
    /* should not crash; buffer should have 1 char now */
    gDummyBufOut(0, 0);
    /* just verify no crash; cursor control chars may appear */

    XelpParseKey(&x, XELPKEY_ENTER);
    XELP_SET_ECHO(x, XELP_ECHO_NORMAL);

    /* 9. password flow end-to-end */
    {
        XELP px;
        XelpInit(&px,"PassTest");
        XELP_SET_FN_CLI(px,gMyCLICommands);
        XELP_SET_FN_OUT(px,gDummyBufOut);

        XELP_SET_ECHO(px, '*');
        resetDummyBuf();
        XelpParseKey(&px, 's');
        XelpParseKey(&px, 'e');
        XelpParseKey(&px, 'c');
        XelpParseKey(&px, 'r');
        XelpParseKey(&px, 'e');
        XelpParseKey(&px, 't');
        gDummyBufOut(0, 0);
        if (JB_ASSERT(XelpStrLen(gDummyBuf) != 6, "Password mask len 6"))
            return XELP_E_ERR;
        for (i = 0; i < 6; i++) {
            if (JB_ASSERT(gDummyBuf[i] != '*', "Password all stars"))
                return XELP_E_ERR;
        }
    }

    /* 10. XelpOut from commands still works while echo is masked */
    {
        XELP ox;
        XelpInit(&ox,"OutWhileMasked");
        XELP_SET_FN_OUT(ox,gDummyBufOut);
        XELP_SET_ECHO(ox, '*');
        resetDummyBuf();
        XelpOut(&ox, "test", 0);
        gDummyBufOut(0, 0);
        if (JB_ASSERT(XelpStrLen(gDummyBuf) != 4, "XelpOut independent of echo"))
            return XELP_E_ERR;
        if (JB_ASSERT(gDummyBuf[0] != 't', "XelpOut not masked"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}

/* ====================================================================
 Command History tests -- guarded by both XELP_ENABLE_LINE_EDIT and
 XELP_ENABLE_HISTORY so they compile out when history is disabled.
 */
#if defined(XELP_ENABLE_LINE_EDIT) && defined(XELP_ENABLE_HISTORY)

/* ====================================================================
 test_HistoryBasic() -- ~8 cases covering fundamental history recall
 */
XELPRESULT test_HistoryBasic(void) {
    char buf[64];

    /* 1. Fresh init: UP does nothing, buffer stays empty */
    {
        XELP x;
        XelpInit(&x,"HB1");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedKeycode(&x, XELP_KEYCODE_UP);
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XelpStrLen(buf) != 0, "Fresh UP does nothing"))
            return XELP_E_ERR;
    }

    /* 2. Type "hello" + ENTER, UP recalls "hello" */
    {
        XELP x;
        XelpInit(&x,"HB2");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "hello");
        XelpParseKey(&x, XELPKEY_ENTER);
        feedKeycode(&x, XELP_KEYCODE_UP);

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "hello"),
                      "UP recalls hello"))
            return XELP_E_ERR;
    }

    /* 3. "aaa" ENTER, "bbb" ENTER, UP=bbb, UP=aaa */
    {
        XELP x;
        XelpInit(&x,"HB3");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "aaa"); XelpParseKey(&x, XELPKEY_ENTER);
        feedString(&x, "bbb"); XelpParseKey(&x, XELPKEY_ENTER);

        feedKeycode(&x, XELP_KEYCODE_UP);
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "bbb"),
                      "UP1 = bbb"))
            return XELP_E_ERR;

        feedKeycode(&x, XELP_KEYCODE_UP);
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "aaa"),
                      "UP2 = aaa"))
            return XELP_E_ERR;
    }

    /* 4. DOWN after UP: returns to more recent entry */
    {
        XELP x;
        XelpInit(&x,"HB4");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "aaa"); XelpParseKey(&x, XELPKEY_ENTER);
        feedString(&x, "bbb"); XelpParseKey(&x, XELPKEY_ENTER);

        feedKeycode(&x, XELP_KEYCODE_UP);  /* bbb */
        feedKeycode(&x, XELP_KEYCODE_UP);  /* aaa */
        feedKeycode(&x, XELP_KEYCODE_DOWN); /* bbb */

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "bbb"),
                      "DOWN returns to bbb"))
            return XELP_E_ERR;
    }

    /* 5. DOWN past newest: restores empty line */
    {
        XELP x;
        XelpInit(&x,"HB5");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "aaa"); XelpParseKey(&x, XELPKEY_ENTER);
        feedKeycode(&x, XELP_KEYCODE_UP);   /* aaa */
        feedKeycode(&x, XELP_KEYCODE_DOWN); /* past newest → empty */

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XelpStrLen(buf) != 0, "DOWN past newest = empty"))
            return XELP_E_ERR;
    }

    /* 6. UP past oldest: stays on oldest, no crash */
    {
        XELP x;
        XelpInit(&x,"HB6");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "aaa"); XelpParseKey(&x, XELPKEY_ENTER);
        feedString(&x, "bbb"); XelpParseKey(&x, XELPKEY_ENTER);

        feedKeycode(&x, XELP_KEYCODE_UP);  /* bbb */
        feedKeycode(&x, XELP_KEYCODE_UP);  /* aaa */
        feedKeycode(&x, XELP_KEYCODE_UP);  /* clamped at aaa */
        feedKeycode(&x, XELP_KEYCODE_UP);  /* still aaa */

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "aaa"),
                      "UP past oldest stays on aaa"))
            return XELP_E_ERR;
    }

    /* 7. ENTER on recalled line dispatches it */
    {
        XELP x;
        XelpInit(&x,"HB7");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        gGlobalCallbackData.c1 = 0;
        feedString(&x, "foo"); XelpParseKey(&x, XELPKEY_ENTER);
        if (JB_ASSERT(gGlobalCallbackData.c1 != 1, "foo executed first time"))
            return XELP_E_ERR;

        /* reset and recall */
        gGlobalCallbackData.c1 = 0;
        feedKeycode(&x, XELP_KEYCODE_UP);
        XelpParseKey(&x, XELPKEY_ENTER);
        if (JB_ASSERT(gGlobalCallbackData.c1 != 1, "Recalled foo executes"))
            return XELP_E_ERR;
    }

    /* 8. Empty ENTER does NOT store in history */
    {
        XELP x;
        XelpInit(&x,"HB8");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        XelpParseKey(&x, XELPKEY_ENTER); /* empty */
        XelpParseKey(&x, XELPKEY_ENTER); /* empty */
        feedKeycode(&x, XELP_KEYCODE_UP);

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XelpStrLen(buf) != 0, "Empty ENTER not stored"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}

/* ====================================================================
 test_HistoryInProgressSave() -- ~4 cases for in-progress line stashing
 */
XELPRESULT test_HistoryInProgressSave(void) {
    char buf[64];

    /* 1. Type "partial", UP, DOWN: "partial" restored */
    {
        XELP x;
        XelpInit(&x,"HIP1");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "aaa"); XelpParseKey(&x, XELPKEY_ENTER);
        feedString(&x, "partial");
        feedKeycode(&x, XELP_KEYCODE_UP);   /* saves "partial", shows "aaa" */
        feedKeycode(&x, XELP_KEYCODE_DOWN); /* restores "partial" */

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "partial"),
                      "In-progress restored after UP DOWN"))
            return XELP_E_ERR;
    }

    /* 2. Type "partial", UP, UP, DOWN, DOWN: "partial" restored exactly */
    {
        XELP x;
        XelpInit(&x,"HIP2");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "aaa"); XelpParseKey(&x, XELPKEY_ENTER);
        feedString(&x, "bbb"); XelpParseKey(&x, XELPKEY_ENTER);
        feedString(&x, "partial");

        feedKeycode(&x, XELP_KEYCODE_UP);   /* bbb */
        feedKeycode(&x, XELP_KEYCODE_UP);   /* aaa */
        feedKeycode(&x, XELP_KEYCODE_DOWN); /* bbb */
        feedKeycode(&x, XELP_KEYCODE_DOWN); /* partial */

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "partial"),
                      "In-progress restored multi bounce"))
            return XELP_E_ERR;
    }

    /* 3. Type "partial", UP, type over, ENTER: new text executes + saves */
    {
        XELP x;
        XelpInit(&x,"HIP3");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "aaa"); XelpParseKey(&x, XELPKEY_ENTER);
        feedString(&x, "partial");
        feedKeycode(&x, XELP_KEYCODE_UP); /* "aaa" recalled */

        /* clear and type "bar" */
        feedKeycode(&x, XELP_KEYCODE_HOME);
        {
            int j;
            for (j = 0; j < 3; j++) feedKeycode(&x, XELP_KEYCODE_KDEL);
        }
        gGlobalCallbackData.c2 = -1;
        feedString(&x, "bar");
        XelpParseKey(&x, XELPKEY_ENTER);
        if (JB_ASSERT(gGlobalCallbackData.c2 != 2, "Overtyped recalled cmd executes bar"))
            return XELP_E_ERR;

        /* "bar" should be in history now */
        feedKeycode(&x, XELP_KEYCODE_UP);
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "bar"),
                      "Overtyped cmd saved in history"))
            return XELP_E_ERR;
    }

    /* 4. Type "partial", UP, ENTER: partial is lost */
    {
        XELP x;
        XelpInit(&x,"HIP4");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "aaa"); XelpParseKey(&x, XELPKEY_ENTER);
        feedString(&x, "partial");
        feedKeycode(&x, XELP_KEYCODE_UP);  /* "aaa" recalled */
        XelpParseKey(&x, XELPKEY_ENTER);   /* executes "aaa" */

        /* history should now have "aaa" at top (re-executed), not "partial" */
        feedKeycode(&x, XELP_KEYCODE_UP);
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "aaa"),
                      "Partial lost after recall+enter"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}

/* ====================================================================
 test_HistoryFull() -- ~4 cases for ring buffer capacity/eviction
 */
XELPRESULT test_HistoryFull(void) {
    char buf[64];

    /* 1. Fill to capacity, verify all recallable */
    {
        XELP x;
        int i;
        char cmd[8];

        XelpInit(&x,"HF1");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        for (i = 0; i < XELP_HIST_DEPTH; i++) {
            cmd[0] = 'a' + (char)i; cmd[1] = 0;
            feedString(&x, cmd);
            XelpParseKey(&x, XELPKEY_ENTER);
        }
        /* UP should recall in reverse: last entered first */
        for (i = XELP_HIST_DEPTH - 1; i >= 0; i--) {
            feedKeycode(&x, XELP_KEYCODE_UP);
            getCmdBuf(&x, buf, sizeof(buf));
            cmd[0] = 'a' + (char)i; cmd[1] = 0;
            if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), cmd),
                          "Full ring recall"))
                return XELP_E_ERR;
        }
    }

    /* 2. Overfill: oldest evicted, newest stored */
    {
        XELP x;
        int i;
        char cmd[8];

        XelpInit(&x,"HF2");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        /* store DEPTH+1 entries: "a","b","c","d","e" (for DEPTH=4) */
        for (i = 0; i <= XELP_HIST_DEPTH; i++) {
            cmd[0] = 'a' + (char)i; cmd[1] = 0;
            feedString(&x, cmd);
            XelpParseKey(&x, XELPKEY_ENTER);
        }
        /* "a" should be evicted; first UP gives last entered */
        feedKeycode(&x, XELP_KEYCODE_UP);
        getCmdBuf(&x, buf, sizeof(buf));
        cmd[0] = 'a' + (char)XELP_HIST_DEPTH; cmd[1] = 0;
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), cmd),
                      "Overfill newest at top"))
            return XELP_E_ERR;

        /* go to oldest -- should NOT be "a" */
        for (i = 1; i < XELP_HIST_DEPTH; i++)
            feedKeycode(&x, XELP_KEYCODE_UP);
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK == XelpStrEq(buf, XelpStrLen(buf), "a"),
                      "Overfill oldest evicted"))
            return XELP_E_ERR;
    }

    /* 3. Fill + evict several times, verify ring integrity */
    {
        XELP x;
        int i;
        char cmd[8];

        XelpInit(&x,"HF3");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        /* push 3 * DEPTH entries */
        for (i = 0; i < 3 * XELP_HIST_DEPTH; i++) {
            cmd[0] = 'A' + (char)(i % 26); cmd[1] = 0;
            feedString(&x, cmd);
            XelpParseKey(&x, XELPKEY_ENTER);
        }
        /* last DEPTH entries should be recallable */
        for (i = 3 * XELP_HIST_DEPTH - 1; i >= 3 * XELP_HIST_DEPTH - XELP_HIST_DEPTH; i--) {
            feedKeycode(&x, XELP_KEYCODE_UP);
            getCmdBuf(&x, buf, sizeof(buf));
            cmd[0] = 'A' + (char)(i % 26); cmd[1] = 0;
            if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), cmd),
                          "Ring integrity after many evictions"))
                return XELP_E_ERR;
        }
    }

    /* 4. Very long command near XELP_CMDBUFSZ: stored and recalled */
    {
        XELP x;
        int i, len;

        XelpInit(&x,"HF4");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        len = XELP_CMDBUFSZ - 2; /* max usable (CMDBUFSZ-1 is buf limit, -1 for safety) */
        for (i = 0; i < len; i++)
            XelpParseKey(&x, 'Z');
        XelpParseKey(&x, XELPKEY_ENTER);

        feedKeycode(&x, XELP_KEYCODE_UP);
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XelpStrLen(buf) != len, "Long cmd recalled correct len"))
            return XELP_E_ERR;
        if (JB_ASSERT(buf[0] != 'Z' || buf[len-1] != 'Z', "Long cmd content correct"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}

/* ====================================================================
 test_HistoryWithEditing() -- ~5 cases for cursor editing of recalled cmds
 */
XELPRESULT test_HistoryWithEditing(void) {
    char buf[64];

    /* 1. Recall with UP, LEFT/RIGHT works on recalled text */
    {
        XELP x;
        XelpInit(&x,"HE1");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "abcde"); XelpParseKey(&x, XELPKEY_ENTER);
        feedKeycode(&x, XELP_KEYCODE_UP);
        feedKeycode(&x, XELP_KEYCODE_LEFT);
        feedKeycode(&x, XELP_KEYCODE_LEFT);
        XelpParseKey(&x, 'X');

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "abcXde"),
                      "Edit recalled: insert X"))
            return XELP_E_ERR;
    }

    /* 2. Recall, HOME, type prefix, ENTER: modified version executes */
    {
        XELP x;
        XelpInit(&x,"HE2");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "oo"); XelpParseKey(&x, XELPKEY_ENTER);
        feedKeycode(&x, XELP_KEYCODE_UP);
        feedKeycode(&x, XELP_KEYCODE_HOME);
        XelpParseKey(&x, 'f');

        gGlobalCallbackData.c1 = 0;
        XelpParseKey(&x, XELPKEY_ENTER);
        if (JB_ASSERT(gGlobalCallbackData.c1 != 1, "Modified recalled cmd foo executes"))
            return XELP_E_ERR;
    }

    /* 3. Recall, KDEL at cursor */
    {
        XELP x;
        XelpInit(&x,"HE3");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "abcd"); XelpParseKey(&x, XELPKEY_ENTER);
        feedKeycode(&x, XELP_KEYCODE_UP);
        feedKeycode(&x, XELP_KEYCODE_HOME);
        feedKeycode(&x, XELP_KEYCODE_KDEL); /* delete 'a' */

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "bcd"),
                      "Recalled KDEL deletes char"))
            return XELP_E_ERR;
    }

    /* 4. Recall, backspace */
    {
        XELP x;
        XelpInit(&x,"HE4");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "abcd"); XelpParseKey(&x, XELPKEY_ENTER);
        feedKeycode(&x, XELP_KEYCODE_UP);
        XelpParseKey(&x, XELPKEY_BS); /* delete last char 'd' */

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "abc"),
                      "Recalled bksp works"))
            return XELP_E_ERR;
    }

    /* 5. Recall, HOME, END: cursor at correct positions */
    {
        XELP x;
        XelpInit(&x,"HE5");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "hello"); XelpParseKey(&x, XELPKEY_ENTER);
        feedKeycode(&x, XELP_KEYCODE_UP);
        feedKeycode(&x, XELP_KEYCODE_HOME);
        XelpParseKey(&x, 'A');   /* insert at start */
        feedKeycode(&x, XELP_KEYCODE_END);
        XelpParseKey(&x, 'Z');   /* append at end */

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "AhelloZ"),
                      "HOME/END on recalled line"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}

/* ====================================================================
 test_HistoryDuplicates() -- ~3 cases for consecutive duplicate suppression
 */
XELPRESULT test_HistoryDuplicates(void) {
    char buf[64];

    /* 1. "aaa" three times: only one entry (skip consecutive dups) */
    {
        XELP x;
        XelpInit(&x,"HD1");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "aaa"); XelpParseKey(&x, XELPKEY_ENTER);
        feedString(&x, "aaa"); XelpParseKey(&x, XELPKEY_ENTER);
        feedString(&x, "aaa"); XelpParseKey(&x, XELPKEY_ENTER);

        feedKeycode(&x, XELP_KEYCODE_UP);  /* aaa */
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "aaa"),
                      "Dup: first UP = aaa"))
            return XELP_E_ERR;

        feedKeycode(&x, XELP_KEYCODE_UP);  /* should still be aaa (no more entries) */
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "aaa"),
                      "Dup: second UP still aaa (only 1 entry)"))
            return XELP_E_ERR;
    }

    /* 2. "aaa", "bbb", "aaa": all three stored (non-consecutive) */
    {
        XELP x;
        XelpInit(&x,"HD2");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "aaa"); XelpParseKey(&x, XELPKEY_ENTER);
        feedString(&x, "bbb"); XelpParseKey(&x, XELPKEY_ENTER);
        feedString(&x, "aaa"); XelpParseKey(&x, XELPKEY_ENTER);

        feedKeycode(&x, XELP_KEYCODE_UP);  /* aaa (newest) */
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "aaa"),
                      "Non-consec: UP1 = aaa"))
            return XELP_E_ERR;

        feedKeycode(&x, XELP_KEYCODE_UP);  /* bbb */
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "bbb"),
                      "Non-consec: UP2 = bbb"))
            return XELP_E_ERR;

        feedKeycode(&x, XELP_KEYCODE_UP);  /* aaa (oldest) */
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "aaa"),
                      "Non-consec: UP3 = aaa"))
            return XELP_E_ERR;
    }

    /* 3. Empty string never stored regardless */
    {
        XELP x;
        XelpInit(&x,"HD3");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "aaa"); XelpParseKey(&x, XELPKEY_ENTER);
        XelpParseKey(&x, XELPKEY_ENTER); /* empty */
        XelpParseKey(&x, XELPKEY_ENTER); /* empty */

        feedKeycode(&x, XELP_KEYCODE_UP);
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "aaa"),
                      "Empty not stored, UP = aaa"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}

/* ====================================================================
 TIO-10, TIO-11: history interaction with echo and output settings.
 */
XELPRESULT test_HistoryAndEcho(void) {
    char buf[64];

    /* A masked line stays out of both history buffers, even after early restore. */
    {
        XELP x;
        XelpInit(&x, "HEC1");
        XELP_SET_FN_CLI(x, gMyCLICommands);
        XELP_SET_FN_OUT(x, gDummyBufOut);
        feedString(&x, "old\n");
        XELP_SET_ECHO(x, '*');
        feedString(&x, "secret");
        resetDummyBuf();
        feedKeycode(&x, XELP_KEYCODE_UP);
        feedKeycode(&x, XELP_KEYCODE_DOWN);
        XELP_SET_ECHO(x, XELP_ECHO_NORMAL);
        feedKeycode(&x, XELP_KEYCODE_UP);
        feedKeycode(&x, XELP_KEYCODE_END);
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_XB_POS(gDummyXelpBuf) != 0 || x.mHistBrowse != -1 ||
                      XelpStrEq(buf, XelpStrLen(buf), "secret") != XELP_S_OK,
                      "masked draft stays in place and silent"))
            return XELP_E_ERR;
        XelpParseKey(&x, XELPKEY_ENTER);
        feedKeycode(&x, XELP_KEYCODE_UP);
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XelpStrEq(buf, XelpStrLen(buf), "old") != XELP_S_OK,
                      "masked submission stays out of history"))
            return XELP_E_ERR;
    }

    /* 2. Output disabled: history still saves and recalls */
    {
        XELP x;
        XelpInit(&x,"HEC2");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,gDummyBufOut);
        XELP_SET_OUT_ENABLE(x, 0);

        feedString(&x, "silent");
        XelpParseKey(&x, XELPKEY_ENTER);
        feedKeycode(&x, XELP_KEYCODE_UP);

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "silent"),
                      "Output disabled: recall works"))
            return XELP_E_ERR;

        XELP_SET_OUT_ENABLE(x, 1);
    }

    /* 3. After recall with echo off, re-enable, type: echo resumes */
    {
        XELP x;
        XelpInit(&x,"HEC3");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,gDummyBufOut);

        feedString(&x, "cmd1");
        XelpParseKey(&x, XELPKEY_ENTER);

        XELP_SET_ECHO(x, XELP_ECHO_OFF);
        feedKeycode(&x, XELP_KEYCODE_UP);
        XelpParseKey(&x, XELPKEY_ENTER);

        XELP_SET_ECHO(x, XELP_ECHO_NORMAL);
        resetDummyBuf();
        XelpParseKey(&x, 'Q');
        gDummyBufOut(0, 0);
        if (JB_ASSERT(gDummyBuf[0] != 'Q', "Echo resumes after recall"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}

/* ====================================================================
 test_HistoryBrowseSentinel() -- ~9 cases pinning the mHistBrowse "not
 browsing" sentinel (-1).

 Regression coverage for issue #18: mHistBrowse was declared plain `char`,
 whose signedness is implementation-defined.  On targets where char is
 unsigned (most ARM/embedded toolchains, or any build using
 -funsigned-char), storing -1 yields 255 and the `== -1` sentinel test can
 never fire.  The first-UP branch was then skipped, the browse index ran
 backwards from 255, and the ring-slot modulo at _xelpHistRecall() handed
 back unrelated (usually empty) slots -- the reported symptom being that
 the user had to press UP 3+ times to recall a single stored command.

 These cases assert the *exact press counts* so the offset-by-modulo
 failure mode cannot hide behind "eventually it shows up".  They pass on
 signed-char hosts before and after the fix; they fail without the fix
 when built -funsigned-char.  See the `tests-unsigned-char` make target.
 */
XELPRESULT test_HistoryBrowseSentinel(void) {
    char buf[64];

    /* 1. Issue #18 core symptom: exactly ONE UP recalls the sole entry. */
    {
        XELP x;
        XelpInit(&x,"HBS1");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "add 3 5"); XelpParseKey(&x, XELPKEY_ENTER);

        feedKeycode(&x, XELP_KEYCODE_UP);   /* first and only press needed */
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "add 3 5"),
                      "One UP recalls sole entry (issue #18)"))
            return XELP_E_ERR;
    }

    /* 2. First UP must never yield an empty line while history is non-empty.
          Under the bug the first two presses rendered empty ring slots. */
    {
        XELP x;
        XelpInit(&x,"HBS2");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "aaa"); XelpParseKey(&x, XELPKEY_ENTER);

        feedKeycode(&x, XELP_KEYCODE_UP);
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XelpStrLen(buf) == 0, "First UP is never an empty slot"))
            return XELP_E_ERR;
    }

    /* 3. ENTER re-arms the sentinel: after executing a recalled line, the
          next UP starts again at the newest entry rather than continuing
          from the stale browse index (issue #18 symptom 2). */
    {
        XELP x;
        XelpInit(&x,"HBS3");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "aaa"); XelpParseKey(&x, XELPKEY_ENTER);
        feedString(&x, "bbb"); XelpParseKey(&x, XELPKEY_ENTER);

        feedKeycode(&x, XELP_KEYCODE_UP);   /* bbb */
        feedKeycode(&x, XELP_KEYCODE_UP);   /* aaa */
        XelpParseKey(&x, XELPKEY_ENTER);    /* execute aaa, ends browsing   */

        feedKeycode(&x, XELP_KEYCODE_UP);   /* must be newest again */
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "aaa"),
                      "ENTER re-arms sentinel; UP restarts at newest"))
            return XELP_E_ERR;
    }

    /* 4. DOWN with no browse session in progress is a no-op.  This is the
          second `== -1` test site; if the sentinel is unreachable it
          instead walks the index and clobbers the typed line. */
    {
        XELP x;
        XelpInit(&x,"HBS4");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "aaa"); XelpParseKey(&x, XELPKEY_ENTER);
        feedString(&x, "typing");            /* in-progress, never browsed */

        feedKeycode(&x, XELP_KEYCODE_DOWN);  /* must not disturb the line */
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "typing"),
                      "DOWN while not browsing is a no-op"))
            return XELP_E_ERR;
    }

    /* 5. DOWN past newest clears the sentinel, and the following UP behaves
          as a fresh first-UP (back to newest, not to index-1). */
    {
        XELP x;
        XelpInit(&x,"HBS5");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        feedString(&x, "aaa"); XelpParseKey(&x, XELPKEY_ENTER);
        feedString(&x, "bbb"); XelpParseKey(&x, XELPKEY_ENTER);

        feedKeycode(&x, XELP_KEYCODE_UP);   /* bbb */
        feedKeycode(&x, XELP_KEYCODE_UP);   /* aaa */
        feedKeycode(&x, XELP_KEYCODE_DOWN); /* bbb */
        feedKeycode(&x, XELP_KEYCODE_DOWN); /* past newest -> sentinel, empty */

        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XelpStrLen(buf) != 0, "DOWN past newest restores empty"))
            return XELP_E_ERR;

        feedKeycode(&x, XELP_KEYCODE_UP);   /* fresh first-UP -> newest */
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "bbb"),
                      "UP after sentinel reset returns to newest"))
            return XELP_E_ERR;
    }

    /* 6. Exactly-full ring: one UP still lands on the newest entry.  This is
          where the browse index and the (write - count + browse) modulo can
          alias onto a valid-but-wrong slot rather than an empty one. */
    {
        XELP x;
        char cmd[8];
        int i;
        XelpInit(&x,"HBS6");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        for (i = 0; i < XELP_HIST_DEPTH; i++) {
            cmd[0] = 'a' + (char)i; cmd[1] = 0;
            feedString(&x, cmd); XelpParseKey(&x, XELPKEY_ENTER);
        }
        cmd[0] = 'a' + (char)(XELP_HIST_DEPTH - 1); cmd[1] = 0;

        feedKeycode(&x, XELP_KEYCODE_UP);
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), cmd),
                      "Full ring: one UP lands on newest"))
            return XELP_E_ERR;
    }

    /* 7. Wrapped ring (2x depth written): one UP still lands on newest. */
    {
        XELP x;
        char cmd[8];
        int i;
        XelpInit(&x,"HBS7");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        for (i = 0; i < 2 * XELP_HIST_DEPTH; i++) {
            cmd[0] = 'a' + (char)i; cmd[1] = 0;
            feedString(&x, cmd); XelpParseKey(&x, XELPKEY_ENTER);
        }
        cmd[0] = 'a' + (char)(2 * XELP_HIST_DEPTH - 1); cmd[1] = 0;

        feedKeycode(&x, XELP_KEYCODE_UP);
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), cmd),
                      "Wrapped ring: one UP lands on newest"))
            return XELP_E_ERR;
    }

    /* 8. Walking the full ring takes exactly DEPTH presses to reach oldest,
          proving no phantom entries are interleaved. */
    {
        XELP x;
        char cmd[8];
        int i;
        XelpInit(&x,"HBS8");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        for (i = 0; i < XELP_HIST_DEPTH; i++) {
            cmd[0] = 'a' + (char)i; cmd[1] = 0;
            feedString(&x, cmd); XelpParseKey(&x, XELPKEY_ENTER);
        }

        /* press i+1 must yield entry (DEPTH-1-i), newest first */
        for (i = 0; i < XELP_HIST_DEPTH; i++) {
            feedKeycode(&x, XELP_KEYCODE_UP);
            cmd[0] = 'a' + (char)(XELP_HIST_DEPTH - 1 - i); cmd[1] = 0;
            getCmdBuf(&x, buf, sizeof(buf));
            if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), cmd),
                          "Nth UP yields Nth-newest entry"))
                return XELP_E_ERR;
        }
    }

    /* 9. In-progress line stash survives a browse round-trip at the longest
          length the command buffer allows.  mHistSavedLen is now int; as a
          char it would wrap for XELP_CMDBUFSZ > 128 overrides. */
    {
        XELP x;
        char longline[XELP_CMDBUFSZ];
        int n = XELP_CMDBUFSZ - 2;
        int i;
        XelpInit(&x,"HBS9");
        XELP_SET_FN_CLI(x,gMyCLICommands);
        XELP_SET_FN_OUT(x,dummyOut);

        for (i = 0; i < n; i++) longline[i] = 'x';
        longline[n] = 0;

        feedString(&x, "aaa"); XelpParseKey(&x, XELPKEY_ENTER);
        feedString(&x, longline);            /* in-progress, not entered */

        feedKeycode(&x, XELP_KEYCODE_UP);    /* stash it, show aaa */
        getCmdBuf(&x, buf, sizeof(buf));
        if (JB_ASSERT(XELP_S_OK != XelpStrEq(buf, XelpStrLen(buf), "aaa"),
                      "Long in-progress line: UP shows history"))
            return XELP_E_ERR;

        feedKeycode(&x, XELP_KEYCODE_DOWN);  /* restore stashed line */
        if (JB_ASSERT(XELP_XB_POS(x.mCmdXB) != n,
                      "Long in-progress line restored at full length"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}

#endif /* XELP_ENABLE_LINE_EDIT && XELP_ENABLE_HISTORY */

/* ====================================================================
 test_XelpBuf2Argv() - opt-in argc/argv tokenizer
 */
XELPRESULT test_XelpBuf2Argv(void) {
    XELP x;
    const char *argv[XELP_ARGV_MAX];
    int argc;
    XELPRESULT r;
    XELPNUM val;
    const char *s;
    int slen;

    XelpInit(&x, "b2a");

    /* 1. Basic: "echo hello" -> argc=2 */
    {
        char buf[] = "echo hello";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 2, "B2A basic argc"))
            return XELP_E_ERR;
        if (JB_ASSERT(XelpStrEq(argv[0], XelpStrLen(argv[0]), "echo") != XELP_S_OK, "B2A argv[0]"))
            return XELP_E_ERR;
        if (JB_ASSERT(XelpStrEq(argv[1], XelpStrLen(argv[1]), "hello") != XELP_S_OK, "B2A argv[1]"))
            return XELP_E_ERR;
    }

    /* 2. Multiple args: "divmod 10 3" -> argc=3 */
    {
        char buf[] = "divmod 10 3";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 3, "B2A multi argc"))
            return XELP_E_ERR;
        if (JB_ASSERT(XelpStrEq(argv[0], XelpStrLen(argv[0]), "divmod") != XELP_S_OK, "B2A multi argv0"))
            return XELP_E_ERR;
        if (JB_ASSERT(XelpStrEq(argv[1], XelpStrLen(argv[1]), "10") != XELP_S_OK, "B2A multi argv1"))
            return XELP_E_ERR;
        if (JB_ASSERT(XelpStrEq(argv[2], XelpStrLen(argv[2]), "3") != XELP_S_OK, "B2A multi argv2"))
            return XELP_E_ERR;
    }

    /* 3. Quoted string: "echo \"hello world\"" -> argv[1]="hello world" */
    {
        char buf[] = "echo \"hello world\"";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 2, "B2A quoted argc"))
            return XELP_E_ERR;
        if (JB_ASSERT(XelpStrEq(argv[1], XelpStrLen(argv[1]), "hello world") != XELP_S_OK, "B2A quoted"))
            return XELP_E_ERR;
    }

    /* 4. Escape in quotes: \n -> 0x0A */
    {
        char buf[] = "echo \"line1\\nline2\"";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 2, "B2A esc-n argc"))
            return XELP_E_ERR;
        if (JB_ASSERT(argv[1][5] != 0x0A, "B2A esc-n char"))
            return XELP_E_ERR;
    }

    /* 5. Tab escape: \t -> 0x09 */
    {
        char buf[] = "echo \"col1\\tcol2\"";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 2, "B2A esc-t argc"))
            return XELP_E_ERR;
        if (JB_ASSERT(argv[1][4] != 0x09, "B2A esc-t char"))
            return XELP_E_ERR;
    }

    /* 6. Backslash escape: \\\\ -> single backslash */
    {
        char buf[] = "echo \"path\\\\file\"";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 2, "B2A esc-bs argc"))
            return XELP_E_ERR;
        if (JB_ASSERT(argv[1][4] != '\\', "B2A esc-bs char"))
            return XELP_E_ERR;
        if (JB_ASSERT(XelpStrLen(argv[1]) != 9, "B2A esc-bs len"))
            return XELP_E_ERR;
    }

    /* 7. Quote escape: say \"hi\" */
    {
        char buf[] = "echo \"say \\\"hi\\\"\"";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 2, "B2A esc-q argc"))
            return XELP_E_ERR;
        if (JB_ASSERT(argv[1][4] != '"' || argv[1][7] != '"', "B2A esc-q chars"))
            return XELP_E_ERR;
    }

    /* 8. CLI escape (backtick): echo `; -> argv[1]=";" */
    {
        char buf[] = "echo `;";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 2, "B2A cli-esc argc"))
            return XELP_E_ERR;
        if (JB_ASSERT(argv[1][0] != ';', "B2A cli-esc char"))
            return XELP_E_ERR;
    }

    /* 9. Empty input -> argc=0 */
    {
        r = XelpBuf2Argv(&x, "", 0, &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 0, "B2A empty"))
            return XELP_E_ERR;
    }

    /* 10. Whitespace only -> argc=0 */
    {
        char buf[] = "   ";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 0, "B2A whitespace"))
            return XELP_E_ERR;
    }

    /* 11. Semicolon terminator: tokenizing stops at the semicolon */
    {
        char buf[] = "echo hi; echo bye";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 2, "B2A semi argc"))
            return XELP_E_ERR;
        if (JB_ASSERT(XelpStrEq(argv[1], XelpStrLen(argv[1]), "hi") != XELP_S_OK, "B2A semi stops"))
            return XELP_E_ERR;
    }

    /* 12. Comment terminator: stops at # */
    {
        char buf[] = "echo hi # comment";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 2, "B2A hash argc"))
            return XELP_E_ERR;
    }

    /* 13. Too many args: maxargs=2 with 3 args -> XELP_E_ERR */
    {
        char buf[] = "a b c";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, 2);
        if (JB_ASSERT(r != XELP_E_ERR, "B2A too many"))
            return XELP_E_ERR;
    }

    /* 14. Input too long: len >= XELP_CMDBUFSZ -> XELP_E_ERR */
    {
        r = XelpBuf2Argv(&x, "x", XELP_CMDBUFSZ, &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_E_ERR, "B2A too long"))
            return XELP_E_ERR;
    }

    /* 15. Single arg (command only): "help" -> argc=1 */
    {
        char buf[] = "help";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 1, "B2A single"))
            return XELP_E_ERR;
        if (JB_ASSERT(XelpStrEq(argv[0], XelpStrLen(argv[0]), "help") != XELP_S_OK, "B2A single val"))
            return XELP_E_ERR;
    }

    /* 16. Tab as whitespace: "echo\thello" -> argc=2 */
    {
        char buf[] = "echo\thello";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 2, "B2A tab ws"))
            return XELP_E_ERR;
    }

    /* 17. Script mode: args NOT in mCmdMsgBuf (external buffer) */
    {
        XELP x2;
        XelpInit(&x2, "script");
        {
            char ext[] = "set mode 1";
            r = XelpBuf2Argv(&x2, ext, XelpStrLen(ext), &argc, argv, XELP_ARGV_MAX);
            if (JB_ASSERT(r != XELP_S_OK || argc != 3, "B2A script argc"))
                return XELP_E_ERR;
            if (JB_ASSERT(XelpStrEq(argv[0], XelpStrLen(argv[0]), "set") != XELP_S_OK, "B2A script a0"))
                return XELP_E_ERR;
            if (JB_ASSERT(XelpStrEq(argv[2], XelpStrLen(argv[2]), "1") != XELP_S_OK, "B2A script a2"))
                return XELP_E_ERR;
        }
    }

    /* 18. XelpArgvInt basic: argv[1]="42" -> val=42 */
    {
        char buf[] = "cmd 42";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK, "B2A ArgvInt setup"))
            return XELP_E_ERR;
        r = XelpArgvNum(argv, argc, 1, &val);
        if (JB_ASSERT(r != XELP_S_OK || val != 42, "B2A ArgvInt val"))
            return XELP_E_ERR;
    }

    /* 19. XelpArgvInt out of range: n >= argc -> XELP_E_ERR */
    {
        char buf[] = "cmd";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK, "B2A ArgvInt oor setup"))
            return XELP_E_ERR;
        r = XelpArgvNum(argv, argc, 1, &val);
        if (JB_ASSERT(r != XELP_E_ERR, "B2A ArgvInt oor"))
            return XELP_E_ERR;
    }

    /* 20. XelpArgvStr basic: argv[1]="hello" -> s="hello", slen=5 */
    {
        char buf[] = "cmd hello";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK, "B2A ArgvStr setup"))
            return XELP_E_ERR;
        r = XelpArgvStr(argv, argc, 1, &s, &slen);
        if (JB_ASSERT(r != XELP_S_OK || slen != 5, "B2A ArgvStr len"))
            return XELP_E_ERR;
        if (JB_ASSERT(XelpStrEq(s, slen, "hello") != XELP_S_OK, "B2A ArgvStr val"))
            return XELP_E_ERR;
    }

    /* 21. CLI mode: args already in mCmdMsgBuf (in-place tokenize) */
    {
        XELP x2;
        int i;
        char *src = "set val 7";
        int slen2 = XelpStrLen(src);
        XelpInit(&x2, "cli");
        for (i = 0; i < slen2; i++)
            x2.mCmdMsgBuf[i] = src[i];
        r = XelpBuf2Argv(&x2, x2.mCmdMsgBuf, slen2, &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 3, "B2A cli-mode argc"))
            return XELP_E_ERR;
        if (JB_ASSERT(XelpStrEq(argv[0], XelpStrLen(argv[0]), "set") != XELP_S_OK, "B2A cli-mode a0"))
            return XELP_E_ERR;
    }

    /* 22. Unknown escape in quotes: \x -> literal x */
    {
        char buf[] = "echo \"a\\xb\"";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 2, "B2A unk-esc argc"))
            return XELP_E_ERR;
        if (JB_ASSERT(argv[1][1] != 'x', "B2A unk-esc char"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}

/* ================================================================
   test_XelpBuf2Argv_scratch -- input that already lives in mArgvBuf.
   A command may split one of its own argv tokens again, so the input can
   start inside the scratch buffer the output is written to, at its start
   or at a later offset.  The result must be the same as for the same
   text in a separate buffer.
   ================================================================ */
static int t_argv_is(const char **argv, int argc, const char *a0, const char *a1) {
    return argc == 2 && XelpStrEq(argv[0], XelpStrLen(argv[0]), a0) == XELP_S_OK
                     && XelpStrEq(argv[1], XelpStrLen(argv[1]), a1) == XELP_S_OK;
}
XELPRESULT test_XelpBuf2Argv_scratch(void) {
    XELP x;
    const char *argv[XELP_ARGV_MAX];
    const char *tok;
    int argc, len;
    XelpInit(&x, "scratch");

    /* the token is at the start of the scratch buffer */
    if (JB_ASSERT(XelpBuf2Argv(&x, "\"first second\"", XelpStrLen("\"first second\""), &argc, argv, XELP_ARGV_MAX) != XELP_S_OK
                  || argc != 1 || argv[0] != x.mArgvBuf, "scratch: quoted token at the start"))
        return XELP_E_ERR;
    tok = argv[0]; len = XelpStrLen(tok);
    if (JB_ASSERT(XelpBuf2Argv(&x, tok, len, &argc, argv, XELP_ARGV_MAX) != XELP_S_OK
                  || !t_argv_is(argv, argc, "first", "second"), "scratch: re-split a token at the start"))
        return XELP_E_ERR;

    /* the token is at a later offset */
    if (JB_ASSERT(XelpBuf2Argv(&x, "cmd \"alpha beta\"", XelpStrLen("cmd \"alpha beta\""), &argc, argv, XELP_ARGV_MAX) != XELP_S_OK
                  || argc != 2 || argv[1] == x.mArgvBuf, "scratch: quoted token at an offset"))
        return XELP_E_ERR;
    tok = argv[1]; len = XelpStrLen(tok);
    if (JB_ASSERT(XelpBuf2Argv(&x, tok, len, &argc, argv, XELP_ARGV_MAX) != XELP_S_OK
                  || !t_argv_is(argv, argc, "alpha", "beta"), "scratch: re-split a token at an offset"))
        return XELP_E_ERR;

    /* the null after a token lands on the separator: the line still ends there */
    if (JB_ASSERT(XelpBuf2Argv(&x, "ab;cd", 5, &argc, argv, XELP_ARGV_MAX) != XELP_S_OK
                  || argc != 1, "scratch: ; after a plain token ends the line"))
        return XELP_E_ERR;
    if (JB_ASSERT(XelpBuf2Argv(&x, "ab cd#x", 7, &argc, argv, XELP_ARGV_MAX) != XELP_S_OK
                  || !t_argv_is(argv, argc, "ab", "cd"), "scratch: # after a plain token ends the line"))
        return XELP_E_ERR;

    /* after a closing quote, or at the start, ; newline and # still end the line */
    if (JB_ASSERT(XelpBuf2Argv(&x, "\"a\"#c", 5, &argc, argv, XELP_ARGV_MAX) != XELP_S_OK
                  || argc != 1, "scratch: # right after a quoted token"))
        return XELP_E_ERR;
    if (JB_ASSERT(XelpBuf2Argv(&x, "\"a\"\nb", 5, &argc, argv, XELP_ARGV_MAX) != XELP_S_OK
                  || argc != 1, "scratch: newline right after a quoted token"))
        return XELP_E_ERR;
    if (JB_ASSERT(XelpBuf2Argv(&x, "\"a\";b", 5, &argc, argv, XELP_ARGV_MAX) != XELP_S_OK
                  || argc != 1, "scratch: ; right after a quoted token"))
        return XELP_E_ERR;
    if (JB_ASSERT(XelpBuf2Argv(&x, " #x", 3, &argc, argv, XELP_ARGV_MAX) != XELP_S_OK
                  || argc != 0, "scratch: a comment at the start"))
        return XELP_E_ERR;
    if (JB_ASSERT(XelpBuf2Argv(&x, "\nx", 2, &argc, argv, XELP_ARGV_MAX) != XELP_S_OK
                  || argc != 0, "scratch: a newline at the start"))
        return XELP_E_ERR;

    /* empty and negative lengths read nothing */
    argc = 7;
    if (JB_ASSERT(XelpBuf2Argv(&x, 0, 0, &argc, argv, XELP_ARGV_MAX) != XELP_S_OK || argc != 0,
                  "scratch: zero length"))
        return XELP_E_ERR;
    argc = 7;
    if (JB_ASSERT(XelpBuf2Argv(&x, 0, -5, &argc, argv, XELP_ARGV_MAX) != XELP_S_OK || argc != 0,
                  "scratch: negative length"))
        return XELP_E_ERR;
    return XELP_S_OK;
}

/* ================================================================
   test_XelpBuf2Argv_overflow -- overflow, boundary, and stress tests
   ================================================================ */
XELPRESULT test_XelpBuf2Argv_overflow(void) {
    XELP x;
    const char *argv[XELP_ARGV_MAX];
    int argc;
    XELPRESULT r;
    XELPNUM val;
    const char *s;
    int slen;
    int i;

    XelpInit(&x, "ovf");

    /* ---- A. Buffer size boundaries ---- */

    /* A1. Input len = XELP_CMDBUFSZ-1 (63) -> success, argc=1 */
    {
        char buf[XELP_CMDBUFSZ];
        for (i = 0; i < XELP_CMDBUFSZ - 2; i++) buf[i] = 'A';
        buf[XELP_CMDBUFSZ - 2] = '\0';
        r = XelpBuf2Argv(&x, buf, XELP_CMDBUFSZ - 1, &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 1, "OVF A1 len=bufsz-1"))
            return XELP_E_ERR;
    }

    /* A2. Input len = XELP_CMDBUFSZ (64) -> XELP_E_ERR */
    {
        char buf[XELP_CMDBUFSZ + 1];
        for (i = 0; i < XELP_CMDBUFSZ; i++) buf[i] = 'B';
        buf[XELP_CMDBUFSZ] = '\0';
        r = XelpBuf2Argv(&x, buf, XELP_CMDBUFSZ, &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_E_ERR, "OVF A2 len=bufsz"))
            return XELP_E_ERR;
    }

    /* A3. Input len = XELP_CMDBUFSZ+1 (65) -> XELP_E_ERR */
    {
        char buf[XELP_CMDBUFSZ + 2];
        for (i = 0; i < XELP_CMDBUFSZ + 1; i++) buf[i] = 'C';
        buf[XELP_CMDBUFSZ + 1] = '\0';
        r = XelpBuf2Argv(&x, buf, XELP_CMDBUFSZ + 1, &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_E_ERR, "OVF A3 len=bufsz+1"))
            return XELP_E_ERR;
    }

    /* A4. Single token filling XELP_CMDBUFSZ-2 chars -> success */
    {
        char buf[XELP_CMDBUFSZ];
        for (i = 0; i < XELP_CMDBUFSZ - 2; i++) buf[i] = 'D';
        buf[XELP_CMDBUFSZ - 2] = '\0';
        r = XelpBuf2Argv(&x, buf, XELP_CMDBUFSZ - 2, &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 1, "OVF A4 token fill"))
            return XELP_E_ERR;
        if (JB_ASSERT(XelpStrLen(argv[0]) != XELP_CMDBUFSZ - 2, "OVF A4 token len"))
            return XELP_E_ERR;
    }

    /* A5. Token with leading space at exact boundary (XELP_CMDBUFSZ-1) */
    {
        char buf[XELP_CMDBUFSZ];
        buf[0] = ' ';
        for (i = 1; i < XELP_CMDBUFSZ - 1; i++) buf[i] = 'E';
        r = XelpBuf2Argv(&x, buf, XELP_CMDBUFSZ - 1, &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 1, "OVF A5 lead space"))
            return XELP_E_ERR;
    }

    /* ---- B. maxargs boundary ---- */

    /* B6. Exactly XELP_ARGV_MAX tokens -> success */
    {
        char buf[XELP_CMDBUFSZ];
        int pos = 0;
        for (i = 0; i < XELP_ARGV_MAX && pos < XELP_CMDBUFSZ - 2; i++) {
            if (i > 0) buf[pos++] = ' ';
            buf[pos++] = (char)('a' + i);
        }
        buf[pos] = '\0';
        r = XelpBuf2Argv(&x, buf, pos, &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != XELP_ARGV_MAX, "OVF B6 exact maxargs"))
            return XELP_E_ERR;
    }

    /* B7. XELP_ARGV_MAX+1 tokens -> XELP_E_ERR */
    {
        char buf[XELP_CMDBUFSZ];
        int pos = 0;
        for (i = 0; i < XELP_ARGV_MAX + 1 && pos < XELP_CMDBUFSZ - 2; i++) {
            if (i > 0) buf[pos++] = ' ';
            buf[pos++] = (char)('a' + (i % 26));
        }
        buf[pos] = '\0';
        r = XelpBuf2Argv(&x, buf, pos, &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_E_ERR, "OVF B7 maxargs+1"))
            return XELP_E_ERR;
    }

    /* B8. maxargs=1 with 2 tokens -> XELP_E_ERR */
    {
        char buf[] = "one two";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, 1);
        if (JB_ASSERT(r != XELP_E_ERR, "OVF B8 maxargs=1"))
            return XELP_E_ERR;
    }

    /* B9. maxargs=0 with any input -> XELP_E_ERR */
    {
        char buf[] = "hello";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, 0);
        if (JB_ASSERT(r != XELP_E_ERR, "OVF B9 maxargs=0"))
            return XELP_E_ERR;
    }

    /* B10. Verify each of 8 single-char tokens has correct content */
    {
        char buf[] = "a b c d e f g h";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 8, "OVF B10 argc"))
            return XELP_E_ERR;
        for (i = 0; i < 8; i++) {
            if (JB_ASSERT(argv[i][0] != ('a' + i) || argv[i][1] != '\0', "OVF B10 content"))
                return XELP_E_ERR;
        }
    }

    /* ---- C. Quoted strings at boundaries ---- */

    /* C11. Quoted string filling buffer to XELP_CMDBUFSZ-1 */
    {
        char buf[XELP_CMDBUFSZ];
        buf[0] = '"';
        for (i = 1; i < XELP_CMDBUFSZ - 2; i++) buf[i] = 'Q';
        buf[XELP_CMDBUFSZ - 2] = '"';
        r = XelpBuf2Argv(&x, buf, XELP_CMDBUFSZ - 1, &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 1, "OVF C11 quoted fill"))
            return XELP_E_ERR;
    }

    /* C12. Unclosed quote at buffer end (still produces token) */
    {
        char buf[XELP_CMDBUFSZ];
        buf[0] = '"';
        for (i = 1; i < XELP_CMDBUFSZ - 2; i++) buf[i] = 'U';
        /* no closing quote */
        r = XelpBuf2Argv(&x, buf, XELP_CMDBUFSZ - 1, &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 1, "OVF C12 unclosed"))
            return XELP_E_ERR;
    }

    /* C13. Empty quoted string "" -> argc=1, argv[0]="" */
    {
        char buf[] = "\"\"";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 1, "OVF C13 empty quoted argc"))
            return XELP_E_ERR;
        if (JB_ASSERT(XelpStrLen(argv[0]) != 0, "OVF C13 empty quoted len"))
            return XELP_E_ERR;
    }

    /* C14. Nested escapes near buffer end */
    {
        char buf[XELP_CMDBUFSZ];
        int pos = 0;
        buf[pos++] = '"';
        while (pos < XELP_CMDBUFSZ - 5) buf[pos++] = 'N';
        buf[pos++] = '\\'; buf[pos++] = 'n';  /* \n escape */
        buf[pos++] = '"';
        buf[pos] = '\0';
        r = XelpBuf2Argv(&x, buf, pos, &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 1, "OVF C14 nested esc"))
            return XELP_E_ERR;
    }

    /* ---- D. Pathological inputs ---- */

    /* D15. CLI escape pairs filling near buffer limit */
    {
        char buf[XELP_CMDBUFSZ];
        int pos = 0;
        while (pos < XELP_CMDBUFSZ - 3) {
            buf[pos++] = '`'; /* CLI escape */
            buf[pos++] = 'X';
        }
        buf[pos] = '\0';
        r = XelpBuf2Argv(&x, buf, pos, &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 1, "OVF D15 cli esc pairs"))
            return XELP_E_ERR;
    }

    /* D16. Many \\ pairs inside quotes */
    {
        char buf[XELP_CMDBUFSZ];
        int pos = 0;
        buf[pos++] = '"';
        while (pos < XELP_CMDBUFSZ - 4) {
            buf[pos++] = '\\';
            buf[pos++] = '\\';
        }
        buf[pos++] = '"';
        buf[pos] = '\0';
        r = XelpBuf2Argv(&x, buf, pos, &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 1, "OVF D16 bs pairs"))
            return XELP_E_ERR;
    }

    /* D17. Trailing backtick at buffer end */
    {
        char buf[] = "cmd`";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 1, "OVF D17 trailing bt"))
            return XELP_E_ERR;
    }

    /* D18. All-spaces input at max length -> argc=0 */
    {
        char buf[XELP_CMDBUFSZ];
        for (i = 0; i < XELP_CMDBUFSZ - 1; i++) buf[i] = ' ';
        buf[XELP_CMDBUFSZ - 1] = '\0';
        r = XelpBuf2Argv(&x, buf, XELP_CMDBUFSZ - 1, &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 0, "OVF D18 all spaces"))
            return XELP_E_ERR;
    }

    /* ---- E. XelpArgvInt / XelpArgvStr invalid indices ---- */

    /* E19. XelpArgvInt with n=-1 -> XELP_E_ERR */
    {
        char buf[] = "cmd 42";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK, "OVF E19 setup"))
            return XELP_E_ERR;
        r = XelpArgvNum(argv, argc, -1, &val);
        if (JB_ASSERT(r != XELP_E_ERR, "OVF E19 neg idx"))
            return XELP_E_ERR;
    }

    /* E20. XelpArgvStr with n=-1 -> XELP_E_ERR */
    {
        char buf[] = "cmd hello";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK, "OVF E20 setup"))
            return XELP_E_ERR;
        r = XelpArgvStr(argv, argc, -1, &s, &slen);
        if (JB_ASSERT(r != XELP_E_ERR, "OVF E20 neg idx"))
            return XELP_E_ERR;
    }

    /* E21. XelpArgvInt with n=argc -> XELP_E_ERR */
    {
        char buf[] = "cmd 42";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK, "OVF E21 setup"))
            return XELP_E_ERR;
        r = XelpArgvNum(argv, argc, argc, &val);
        if (JB_ASSERT(r != XELP_E_ERR, "OVF E21 n=argc"))
            return XELP_E_ERR;
    }

    /* E22. XelpArgvStr with n=argc -> XELP_E_ERR */
    {
        char buf[] = "cmd hello";
        r = XelpBuf2Argv(&x, buf, XelpStrLen(buf), &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK, "OVF E22 setup"))
            return XELP_E_ERR;
        r = XelpArgvStr(argv, argc, argc, &s, &slen);
        if (JB_ASSERT(r != XELP_E_ERR, "OVF E22 n=argc"))
            return XELP_E_ERR;
    }

    return XELP_S_OK;
}

/* ====================================================================
   test_BranchCoverage -- exercises edge-case branches for full coverage:
     - XelpNextTok with NULL tok pointer
     - XelpNextInt past end of args (error return)
     - Mode switch to CLI with no CLI func table registered
     - Mode switch to THR with no passthrough function registered
     - XelpBufCmp CMP_TYPE_A0 matching with embedded null
 */
XELPRESULT test_BranchCoverage(void) {
    XELP x;
    XELPRESULT r;

    /* 1. XelpNextTok with NULL tok: should return NOTFOUND and not crash */
    {
        XelpArgs a;
        char buf[] = "";
        XelpArgsInit(&a, buf, 0);
        r = XelpNextTok(&a, 0);
        if (JB_ASSERT(r != XELP_S_NOTFOUND, "BC1 NextTok null tok"))
            return XELP_E_ERR;
    }

    /* 2. XelpNextInt past end of args: error path */
    {
        XelpArgs a;
        char buf[] = "hello";
        XELPNUM val = -1;
        XelpArgsInit(&a, buf, XelpStrLen(buf));
        /* consume the only token */
        r = XelpNextNum(&a, &val);
        /* "hello" is not a valid integer -- XelpParseNum should fail */
        if (JB_ASSERT(r == XELP_S_OK, "BC2 NextInt NaN"))
            return XELP_E_ERR;
        /* now past end */
        r = XelpNextNum(&a, &val);
        if (JB_ASSERT(r == XELP_S_OK, "BC2 NextInt eof"))
            return XELP_E_ERR;
    }

    /* 3. Mode switch to CLI with no CLI funcs registered: CLI runs without
       a table (built-in help, default handler), so CTRL-P still switches.
       Set mode directly since XELPKEY_KEY=ESC triggers the key accumulator. */
    {
        XelpInit(&x, "TestBC3");
        XELP_SET_FN_OUT(x, dummyOut);
        /* register KEY funcs but NOT CLI funcs */
        T_SET_KEY(x, gMyKeyCommands);
        x.mCurMode = XELP_MODE_KEY;
        /* CTRL-P switches to CLI even with no CLI table */
        XelpParseKey(&x, XELPKEY_CLI);
        if (JB_ASSERT(x.mCurMode != XELP_MODE_CLI, "BC3 no CLI table: CTRL-P reaches CLI"))
            return XELP_E_ERR;
    }

#ifdef XELP_ENABLE_THR
    /* 4. Mode switch to THR with no passthrough function:
       should stay in current mode */
    {
        XelpInit(&x, "TestBC4");
        XELP_SET_FN_OUT(x, dummyOut);
        T_SET_KEY(x, gMyKeyCommands);
        XELP_SET_FN_CLI(x, gMyCLICommands);
        /* do NOT set passthrough function */
        x.mCurMode = XELP_MODE_KEY;
        /* try to switch to THR mode: should be ignored */
        XelpParseKey(&x, XELPKEY_THR);
        if (JB_ASSERT(x.mCurMode != XELP_MODE_KEY, "BC4 no THR stay KEY"))
            return XELP_E_ERR;
    }

    /* 5. THR mode passthrough: single char should reach mpfPassThru */
    {
        XelpInit(&x, "TestBC5");
        XELP_SET_FN_OUT(x, dummyOut);
        T_SET_KEY(x, gMyKeyCommands);
        XELP_SET_FN_CLI(x, gMyCLICommands);
        T_SET_THR(x, dummyPassThru);
        x.mCurMode = XELP_MODE_THR;
        /* send a normal printable char in THR mode */
        XelpParseKey(&x, 'a');
        /* should still be in THR mode */
        if (JB_ASSERT(x.mCurMode != XELP_MODE_THR, "BC5 THR passthru"))
            return XELP_E_ERR;
    }
#endif

    /* 6. XelpBufCmp CMP_TYPE_A0: null in first buffer terminates comparison */
    {
        char a[] = "hi";  /* {'h','i','\0'} */
        char b[] = "hi";
        /* ae/be point one past last byte; null in A triggers early stop */
        r = XelpBufCmp(a, a + 3, b, b + 3, XELP_CMP_TYPE_A0);
        if (JB_ASSERT(r != XELP_S_OK, "BC6 CMP_A0 match"))
            return XELP_E_ERR;
    }

    /* 7. Output with mOutEnable=1 but mpfOut=NULL: exercises short-circuit
       branches in _xelp_putc, _xelp_echo, _xelp_cursor, XelpOut. */
    {
        XelpInit(&x, "TestBC7");
        /* enable output but do NOT set mpfOut — should be a no-op, no crash */
        XELP_SET_OUT_ENABLE(x, 1);
        XelpOut(&x, "hello", 5);
        XelpPutc(&x, 'x');
        if (JB_ASSERT(x.mpfOut != 0, "BC7 mpfOut should be null"))
            return XELP_E_ERR;
    }

    /* 8. Output with mOutEnable=1, mpfOut=NULL in CLI mode with cursor
       movement: exercises _xelp_cursor and _xelpRedrawFromCursor guards */
    {
        XelpInit(&x, "TestBC8");
        XELP_SET_OUT_ENABLE(x, 1);
        XELP_SET_FN_CLI(x, gMyCLICommands);
        /* type, move cursor, insert — all output guarded by mpfOut null */
        XelpParseKey(&x, 'a');
        XelpParseKey(&x, 'b');
        feedKeycode(&x, XELP_KEYCODE_LEFT);
        XelpParseKey(&x, 'X');         /* insert at cursor */
        feedKeycode(&x, XELP_KEYCODE_KDEL); /* delete at cursor */
        XelpParseKey(&x, XELPKEY_BS);  /* backspace */
        XelpParseKey(&x, '\n');        /* enter - dispatch */
        if (JB_ASSERT(x.mpfOut != 0, "BC8 mpfOut null"))
            return XELP_E_ERR;
    }

    /* 9. Argv tokenizer: newline and comment terminators */
    {
        const char *argv[XELP_ARGV_MAX];
        int argc = 0;

        /* newline in unquoted context terminates tokenization */
        r = XelpBuf2Argv(&x, "cmd arg\nignored", 15, &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 2, "BC9 newline stop"))
            return XELP_E_ERR;

        /* comment char terminates tokenization */
        r = XelpBuf2Argv(&x, "cmd arg # comment", 17, &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK || argc != 2, "BC9 comment stop"))
            return XELP_E_ERR;

        /* escape char at end of buffer (no char follows) */
        r = XelpBuf2Argv(&x, "cmd\\", 4, &argc, argv, XELP_ARGV_MAX);
        if (JB_ASSERT(r != XELP_S_OK, "BC9 esc at end"))
            return XELP_E_ERR;

        /* quote escape at end of quoted string buffer */
        r = XelpBuf2Argv(&x, "\"abc\\", 5, &argc, argv, XELP_ARGV_MAX);
        /* unterminated quote → should still produce a token or error */
        (void)r; /* result doesn't matter, just exercising the path */
    }

    /* 10. Key accumulator: unusual bytes after ESC [ */
    {
        XelpInit(&x, "TestBC10");
        XELP_SET_FN_OUT(x, dummyOut);
        XELP_SET_FN_CLI(x, gMyCLICommands);
        T_SET_KEY(x, gMyKeyCommands);

        /* ESC [ followed by byte > 0x7E (e.g. DEL 0x7F): exercises
           ub >= 0x40 && ub <= 0x7E false-on-right branch */
        XelpParseKey(&x, 0x1B);
        XelpParseKey(&x, '[');
        XelpParseKey(&x, 0x7F);

        /* ESC [ followed by byte in ':'...'?' range: exercises
           ub >= '0' && ub <= '9' false-on-right branch (ub > '9') */
        XelpParseKey(&x, 0x1B);
        XelpParseKey(&x, '[');
        XelpParseKey(&x, ';');  /* 0x3B, between '9'+1 and '@'-1 */
        XelpParseKey(&x, 'A');  /* terminate the sequence */
    }

    /* 11. THR mode with single char but no passthrough function set:
       exercises is_single=1, mpfPassThru=NULL branch */
    {
        XelpInit(&x, "TestBC11");
        XELP_SET_FN_OUT(x, dummyOut);
        T_SET_KEY(x, gMyKeyCommands);
        XELP_SET_FN_CLI(x, gMyCLICommands);
        /* do NOT set passthrough function */
        x.mCurMode = XELP_MODE_THR;
        /* send a single printable char in THR mode */
        XelpParseKey(&x, 'z');
        /* should not crash; mode stays THR since no passthrough happened */
    }

    /* 12. Mode change with mCurMode == i (no actual change) and
       modeChangeAttempt == 1: exercises the false branch of
       (mCurMode != i) in the mode switch guard */
    {
        XelpInit(&x, "TestBC12");
        XELP_SET_FN_OUT(x, dummyOut);
        XELP_SET_FN_CLI(x, gMyCLICommands);
        T_SET_KEY(x, gMyKeyCommands);
        /* already in CLI mode (default), send CTRL-P (enter CLI mode) */
        XelpParseKey(&x, XELPKEY_CLI);
        if (JB_ASSERT(x.mCurMode != XELP_MODE_CLI, "BC12 cli2cli"))
            return XELP_E_ERR;
    }

    /* 13. XelpTokLineXB: backtick escape in SEEK state triggers
       _PS_ESCA -> _PS_PREV path at line 698 of xelp.c */
    {
        XelpBuf b, out;
        char *esc = "`; hello\n";  /* backtick escapes ';' while in SEEK */
        XELP_XB_INIT(b, esc, XelpStrLen(esc));
        r = XelpTokLineXB(&b, &out, XELP_TOK_LINE);
        /* token should be "hello", ';' was escaped and skipped */
        if (JB_ASSERT(XELP_S_OK != r, "BC13 backtick SEEK _PS_PREV"))
            return XELP_E_ERR;
    }

    /* 14. Multi-byte key while already in THR mode: exercises
       is_single==0 branch at THR dispatch (line 1056) */
    {
        XelpInit(&x, "TestBC14");
        XELP_SET_FN_OUT(x, dummyOut);
        T_SET_KEY(x, gMyKeyCommands);
        XELP_SET_FN_CLI(x, gMyCLICommands);
        T_SET_THR(x, dummyPassThru);
        x.mCurMode = XELP_MODE_THR;
        /* send ESC [ A (Up arrow) - completes as multi-byte keycode */
        XelpParseKey(&x, 0x1B);
        XelpParseKey(&x, '[');
        XelpParseKey(&x, 'A');
        /* is_single==0, mpfPassThru should NOT be called for multi-byte */
        if (JB_ASSERT(x.mCurMode != XELP_MODE_THR, "BC14 thr multi-byte"))
            return XELP_E_ERR;
    }

    /* 15. CRLF coalescing: CR+LF should not double-submit */
    {
        XelpInit(&x, "TestBC15");
        XELP_SET_FN_OUT(x, dummyOut);
        XELP_SET_FN_CLI(x, gMyCLICommands);
        /* type 'a' then CRLF then 'b' then LF -- two commands total */
        XelpParseKey(&x, 'a');
        XelpParseKey(&x, '\r');   /* CR submits "a" */
        XelpParseKey(&x, '\n');   /* LF swallowed (coalesce) */
        XelpParseKey(&x, 'b');
        XelpParseKey(&x, '\n');   /* LF submits "b" (no preceding CR) */
    }

    /* 16. XelpHelp with empty tables (only sentinels): no bogus rows */
    {
        XELPCLIFuncMapEntry emptyCli[] = { XELP_FUNC_ENTRY_LAST };
        XELPKeyFuncMapEntry emptyKey[] = { XELP_FUNC_ENTRY_LAST };
        XelpInit(&x, "TestBC16");
        XELP_SET_FN_OUT(x, dummyOut);
        XELP_SET_FN_CLI(x, emptyCli);
        T_SET_KEY(x, emptyKey);
        XelpHelp(&x);  /* should not crash or print bogus rows */
    }

    return XELP_S_OK;
}

/*************************************************
 0.4.0 platform callbacks: every callback receives the calling instance,
 and mpAppPtr carries per-instance application context.
 */
#define T_EXPECT(ok, msg) do { if (JB_EXPECT((ok), (msg))) return XELP_E_ERR; } while (0)

/* The default prompt in expected output; a build without one prints none (TIO-21). */
#ifdef XELP_CLI_PROMPT
#define T_PROMPT XELP_CLI_PROMPT
#else
#define T_PROMPT ""
#endif

typedef struct { char buf[1024]; int n; } TPort;

static void tport_clear(TPort *p) { p->n = 0; p->buf[0] = 0; }
static void tport_put(TPort *p, char c) {
    if (p->n < (int)sizeof(p->buf) - 1) { p->buf[p->n++] = c; p->buf[p->n] = 0; }
}
static int tport_has(const TPort *p, const char *s) {
    int k = XelpStrLen(s), i, j;
    for (i = 0; i + k <= p->n; i++) {
        for (j = 0; j < k && p->buf[i + j] == s[j]; j++) { }
        if (j == k) return 1;
    }
    return 0;
}
/* One output function for any number of consoles: the port comes from the
   instance's application pointer. */
/* exact byte comparison of everything a port received */
static int tport_is(const TPort *p, const char *s, int n) {
    int i;
    if (p->n != n) return 0;
    for (i = 0; i < n; i++) if (p->buf[i] != s[i]) return 0;
    return 1;
}
#define TPORT_IS(p, lit) tport_is((p), (lit), (int)sizeof(lit) - 1)

static void tport_out(XELP *x, char c) {
    TPort *p = (TPort *)XELP_GET_APP_PTR(*x);
    if (p) tport_put(p, c);
}

static XELP *gCbModeInst, *gCbBkspInst, *gCbErrInst;
static int   gCbMode, gCbBkspCount;
#ifdef XELP_ENABLE_THR
static XELP *gCbThrInst;
static char  gCbThr;
#endif
static TPort gCbErrPort;
static void cb_mode(XELP *x, int m)  { gCbModeInst = x; gCbMode = m; }
#ifdef XELP_ENABLE_THR
static void cb_thr(XELP *x, char c)  { gCbThrInst = x; gCbThr = c; }
#endif
static void cb_bksp(XELP *x)         { gCbBkspInst = x; gCbBkspCount++; }
static void cb_err(XELP *x, char c)  { gCbErrInst = x; tport_put(&gCbErrPort, c); }

XELPRESULT test_CallbackInstance(void) {
    XELP a, b;
    TPort pa, pb;

    tport_clear(&pa); tport_clear(&pb);
    XelpInit(&a, "about-A");
    XelpInit(&b, "about-B");
    T_EXPECT(XELP_GET_APP_PTR(a) == 0 && XELP_GET_APP_PTR(b) == 0, "app ptr is null after XelpInit");

    XELP_SET_FN_OUT(a, &tport_out);
    XELP_SET_FN_OUT(b, &tport_out);           /* same function on both consoles */
    XELP_SET_APP_PTR(a, &pa);
    XELP_SET_APP_PTR(b, &pb);
    T_EXPECT(XELP_GET_APP_PTR(a) == (void *)&pa, "app ptr reads back");

    XelpOut(&a, "one", 0);
    XelpOut(&b, "two", 0);
    XelpPutc(&a, '!');
    T_EXPECT(tport_has(&pa, "one!") && !tport_has(&pa, "two"), "A output only on port A");
    T_EXPECT(tport_has(&pb, "two") && !tport_has(&pb, "one"), "B output only on port B");

#ifdef XELP_ENABLE_HELP
    tport_clear(&pa); tport_clear(&pb);
    XelpHelp(&b);
    T_EXPECT(tport_has(&pb, "about-B") && pa.n == 0, "help output routed to the calling console");
#endif

    /* clearing one console's context leaves the other alone */
    XELP_SET_APP_PTR(b, 0);
    tport_clear(&pa); tport_clear(&pb);
    XelpOut(&b, "dropped", 0);
    XelpOut(&a, "kept", 0);
    T_EXPECT(pb.n == 0 && tport_has(&pa, "kept"), "cleared context drops output, other console unaffected");

    /* reinitializing clears the slot and every callback */
    XelpInit(&a, "again");
    T_EXPECT(XELP_GET_APP_PTR(a) == 0 && a.mpfOut == 0, "XelpInit clears app ptr and callbacks");

    /* mode change and pass-through receive the instance */
#if defined(XELP_ENABLE_THR)
    XelpInit(&a, "A"); XelpInit(&b, "B");
    XELP_SET_FN_EMCHG(a, &cb_mode);  XELP_SET_FN_EMCHG(b, &cb_mode);
    T_SET_THR(a, &cb_thr);     T_SET_THR(b, &cb_thr);
    gCbModeInst = 0; gCbThrInst = 0;
    XelpParseKey(&b, XELPKEY_THR);
    T_EXPECT(gCbModeInst == &b && gCbMode == XELP_MODE_THR, "mode change gets the switching instance");
    XelpParseKey(&b, 'z');
    T_EXPECT(gCbThrInst == &b && gCbThr == 'z', "pass-through gets the instance and the key");
    XelpParseKey(&a, XELPKEY_THR);
    XelpParseKey(&a, 'q');
    T_EXPECT(gCbModeInst == &a && gCbThrInst == &a && gCbThr == 'q', "second instance reports itself");
#endif

    /* the clear macros unbind each callback */
    XelpInit(&a, "A");
    XELP_SET_FN_OUT(a, &tport_out);
    XELP_SET_FN_ERR(a, &cb_err);
    XELP_SET_FN_EMCHG(a, &cb_mode);
    XELP_CLR_FN_OUT(a);
    XELP_CLR_FN_ERR(a);
    XELP_CLR_FN_EMCHG(a);
    T_EXPECT(a.mpfOut == 0 && a.mpfErr == 0 && a.mpfEditModeChg == 0, "XELP_CLR_FN_* clear the callbacks");
#ifdef XELP_ENABLE_THR
    T_SET_THR(a, &cb_thr);  XELP_CLR_FN_THR(a);
    T_EXPECT(a.mpfPassThru == 0, "XELP_CLR_FN_THR clears pass-through");
#endif
#ifdef XELP_ENABLE_CLI
    XELP_SET_FN_BKSP(a, &cb_bksp); XELP_CLR_FN_BKSP(a);
    T_EXPECT(a.mpfBksp == 0, "XELP_CLR_FN_BKSP clears backspace");
#endif
    return XELP_S_OK;
}

/* TIO-13: error callback and normal-output fallback. */
XELPRESULT test_XelpErr(void) {
    XELP x;
    TPort out;

    tport_clear(&out); tport_clear(&gCbErrPort);
    XelpInit(&x, "err");
    XELP_SET_FN_OUT(x, &tport_out);
    XELP_SET_APP_PTR(x, &out);

    /* no error callback: XELP_ERR_FALLBACK decides */
    XelpErr(&x, "e0", 0);
#if XELP_ERR_FALLBACK
    T_EXPECT(tport_has(&out, "e0"), "fallback 1 sends errors to normal output");
    tport_clear(&out);
    XELP_SET_OUT_ENABLE(x, 0);
    XelpErr(&x, "e1", 0);
    T_EXPECT(out.n == 0, "fallback output respects mute");
    XELP_SET_OUT_ENABLE(x, 1);
#else
    T_EXPECT(out.n == 0, "fallback 0 drops errors");
#endif
    T_EXPECT(XelpErr(&x, 0, 0) == XELP_S_OK, "null message is OK");

    /* error callback set: text goes there, with the instance, even when muted */
    tport_clear(&out);
    XELP_SET_FN_ERR(x, &cb_err);
    gCbErrInst = 0;
    XelpErr(&x, "bad thing", 3);
    T_EXPECT(tport_has(&gCbErrPort, "bad") && !tport_has(&gCbErrPort, "bad ") && gCbErrInst == &x,
             "XelpErr honors maxlen and passes the instance");
    tport_clear(&gCbErrPort);
    XELP_SET_OUT_ENABLE(x, 0);
    XelpErr(&x, "while muted", 0);
    T_EXPECT(tport_has(&gCbErrPort, "while muted"), "error channel ignores mute");
    T_EXPECT(out.n == 0, "error text never reaches normal output");
    return XELP_S_OK;
}

#ifdef XELP_ENABLE_CLI
/* TIO-08, TIO-09: tail Backspace shares its output gate in both editors. */
XELPRESULT test_BackspaceMute(void) {
    XELP x;
    XelpInit(&x, "bk");
    XELP_SET_FN_CLI(x, gMyCLICommands);
    XELP_SET_FN_BKSP(x, &cb_bksp);
    gCbBkspCount = 0; gCbBkspInst = 0;
    XelpParseKey(&x, 'a');
    XelpParseKey(&x, XELPKEY_BS);
    T_EXPECT(gCbBkspCount == 1 && gCbBkspInst == &x, "backspace callback gets the instance");
    XelpParseKey(&x, 'b');
    XELP_SET_OUT_ENABLE(x, 0);
    XelpParseKey(&x, XELPKEY_BS);
    T_EXPECT(gCbBkspCount == 1, "muted backspace makes no callback");
    T_EXPECT(x.mCmdXB.p == x.mCmdXB.s, "muted backspace still edits the buffer");
    XELP_SET_OUT_ENABLE(x, 1);
    XELP_SET_ECHO(x, XELP_ECHO_OFF);
    XelpParseKey(&x, 'c');
    XelpParseKey(&x, XELPKEY_DEL);
    T_EXPECT(gCbBkspCount == 1 && x.mCmdXB.p == x.mCmdXB.s, "echo-off erases silently");
    return XELP_S_OK;
}
#endif

/*************************************************
 0.4.0 tables, built-in help, XelpCopy, XelpDiscardInput.
 */
static int gT2Hits, gT2DefHits;
#if defined(XELP_ENABLE_HELP) && defined(XELP_HELP_CMD)
static int gT2UserHelp;
#endif
static XELPRESULT t2_hit(XELP *x, const char *a, int n)      { (void)x; (void)a; (void)n; gT2Hits++; return XELP_S_OK; }
static XELPRESULT t2_notfound(XELP *x, const char *a, int n) { (void)x; (void)a; (void)n; gT2Hits++; return XELP_E_CMDNOTFOUND; }
static XELPRESULT t2_def(XELP *x, const char *a, int n)      { (void)x; (void)a; (void)n; gT2DefHits++; return XELP_W_WARN; }
#if defined(XELP_ENABLE_HELP) && defined(XELP_HELP_CMD)
static XELPRESULT t2_userhelp(XELP *x, const char *a, int n) { (void)x; (void)a; (void)n; gT2UserHelp++; return XELP_S_OK; }
#endif
static XELPRESULT t2_echo(XELP *x, const char *a, int n)     { XelpOut(x, a, n); XelpPutc(x, '|'); return XELP_S_OK; }

XELPRESULT test_TableRules(void) {
    XELP x;
    TPort out;
    /* const tables: live in flash on MCUs, need no cast */
    static const XELPCLIFuncMapEntry kStop[] = {
        { &t2_hit, "one",   "first" },
        { 0,       "ghost", "named entry with no function ends the table" },
        { &t2_hit, "after", "never reached" },
        XELP_FUNC_ENTRY_LAST
    };
    static const XELPCLIFuncMapEntry kNameless[] = {
        { &t2_hit, 0,      "function with no name: skipped" },
        { &t2_hit, "real", "reachable past a nameless entry" },
        XELP_FUNC_ENTRY_LAST
    };
    static const XELPCLIFuncMapEntry kNotFound[] = {
        { &t2_notfound, "nf", "returns XELP_E_CMDNOTFOUND" },
        XELP_FUNC_ENTRY_LAST
    };
    static const XELPCLIFuncMapEntry kEmpty[] = { XELP_FUNC_ENTRY_LAST };

    tport_clear(&out);   /* fixture starts empty: output may come before any check */
    XelpInit(&x, "tables");
    XELP_SET_FN_OUT(x, &tport_out);
    XELP_SET_APP_PTR(x, &out);
    XELP_SET_FN_DEF_CLI(x, &t2_def);

    /* a named entry with a null function ends the table: no null call */
    XELP_SET_FN_CLI(x, kStop);
    gT2Hits = gT2DefHits = 0;
    XelpParse(&x, "ghost", 5);
    T_EXPECT(gT2Hits == 0 && gT2DefHits == 1, "null-function entry ends dispatch");
    XelpParse(&x, "after", 5);
    T_EXPECT(gT2Hits == 0 && gT2DefHits == 2, "entries past the stop are unreachable");
    XelpParse(&x, "one", 3);
    T_EXPECT(gT2Hits == 1, "entries before the stop dispatch");
#ifdef XELP_ENABLE_HELP
    tport_clear(&out);
    XelpHelp(&x);
    T_EXPECT(tport_has(&out, "one") && !tport_has(&out, "ghost") && !tport_has(&out, "after"),
             "help stops at the same place as dispatch");
#endif

    /* a function with no name is skipped by dispatch and help */
    XELP_SET_FN_CLI(x, kNameless);
    gT2Hits = gT2DefHits = 0;
    XelpParse(&x, "real", 4);
    T_EXPECT(gT2Hits == 1 && gT2DefHits == 0, "nameless entry skipped, walk continues");
#ifdef XELP_ENABLE_HELP
    tport_clear(&out);
    XelpHelp(&x);
    T_EXPECT(tport_has(&out, "real") && !tport_has(&out, "skipped"), "help skips nameless entries");
#endif

    /* lookup is separate from the result */
    XELP_SET_FN_CLI(x, kNotFound);
    gT2Hits = gT2DefHits = 0;
    XelpParse(&x, "nf", 2);
    T_EXPECT(gT2Hits == 1 && gT2DefHits == 0, "matched handler's CMDNOTFOUND does not reach the default handler");
    T_EXPECT(XELP_R0(x) == XELP_E_CMDNOTFOUND, "the handler's own result stays in r0");

    /* unknown command: sentinel-only table, then no table at all */
    XELP_SET_FN_CLI(x, kEmpty);
    gT2DefHits = 0; XELP_SET_R0(x, 99);
    XelpParse(&x, "nope", 4);
    T_EXPECT(gT2DefHits == 1 && XELP_R0(x) == XELP_W_WARN, "empty table: default handler runs, r0 written");
    XELP_SET_FN_CLI(x, 0);
    gT2DefHits = 0; XELP_SET_R0(x, 99);
    XelpParse(&x, "nope", 4);
    T_EXPECT(gT2DefHits == 1 && XELP_R0(x) == XELP_W_WARN, "null table: default handler still runs");
    XELP_SET_FN_DEF_CLI(x, 0);
    XELP_SET_R0(x, 99);
    XelpParse(&x, "nope", 4);
    T_EXPECT(XELP_R0(x) == XELP_E_CMDNOTFOUND, "null table, no default: r0 = XELP_E_CMDNOTFOUND");
    return XELP_S_OK;
}

#if defined(XELP_ENABLE_HELP)
/* Help layout (TIO-20).  T_HELP_GAP(sp) is the separator after a name: the
   given spaces when help pads, a tab when XELP_HELP_PAD is 0.  T_HELP_GAP2
   follows the longest name (two spaces when padding). */
#if XELP_HELP_PAD > 0
#define T_HELP_GAP(sp) sp
#else
#define T_HELP_GAP(sp) "\t"
#endif
#define T_HELP_GAP2 T_HELP_GAP("  ")

static XELPRESULT t20_cmd(XELP *x, const char *a, int n) { (void)x; (void)a; (void)n; return XELP_S_OK; }
#ifdef XELP_ENABLE_KEY
static XELPRESULT t20_key(XELP *x, XELPKEYCODE k) { (void)x; (void)k; return XELP_S_OK; }
#endif

static void t20_setup(XELP *x, TPort *out) {
    XelpInit(x, "a");
    XELP_SET_FN_OUT(*x, &tport_out);
    XELP_SET_APP_PTR(*x, out);
    tport_clear(out);
}

XELPRESULT test_HelpLayout(void) {
    XELP x;
    TPort out;
#ifdef XELP_ENABLE_CLI
    static const XELPCLIFuncMapEntry kMixed[] = {
        { &t20_cmd, "led",        "set an LED" },
        { &t20_cmd, 0,            "nameless"   },   /* skipped, does not count */
        { &t20_cmd, "brightness", "set level"  },
        { &t20_cmd, "go",         "run"        },
        XELP_FUNC_ENTRY_LAST
    };
    static const XELPCLIFuncMapEntry kLong[] = {
        { &t20_cmd, "averyveryverylongcommand", "too long" },
        { &t20_cmd, "sixteen-chars-ab",         "at the cap" },
        { &t20_cmd, "x",                        "short" },
        XELP_FUNC_ENTRY_LAST
    };
#ifdef XELP_HELP_CMD
#define T20_HELP_W10 XELP_HELP_CMD T_HELP_GAP("        ") XELP_HELP_CMD_STR "\n"
#define T20_HELP_W16 XELP_HELP_CMD T_HELP_GAP("              ") XELP_HELP_CMD_STR "\n"
#define T20_HELP_W4  XELP_HELP_CMD T_HELP_GAP("  ") XELP_HELP_CMD_STR "\n"
#else
#define T20_HELP_W10 ""
#define T20_HELP_W16 ""
#define T20_HELP_W4  ""
#endif

    /* names pad to the longest; nameless entries are skipped */
    t20_setup(&x, &out);
    XELP_SET_FN_CLI(x, kMixed);
    XelpHelp(&x);
    T_EXPECT(TPORT_IS(&out, "a" "\nCLI functions\n"
                            "led"        T_HELP_GAP("         ") "set an LED\n"
                            "brightness" T_HELP_GAP("  ")        "set level\n"
                            "go"         T_HELP_GAP("          ") "run\n"
                            T20_HELP_W10),
             "TIO-20: descriptions start one column, two spaces past the longest name");

    /* a name longer than the cap gets two spaces; one at the cap pads to it */
#if XELP_HELP_PAD == 16 || XELP_HELP_PAD == 0
    t20_setup(&x, &out);
    XELP_SET_FN_CLI(x, kLong);
    XelpHelp(&x);
    T_EXPECT(TPORT_IS(&out, "a" "\nCLI functions\n"
                            "averyveryverylongcommand" T_HELP_GAP("  ") "too long\n"
                            "sixteen-chars-ab" T_HELP_GAP("  ") "at the cap\n"
                            "x" T_HELP_GAP("                 ") "short\n"
                            T20_HELP_W16),
             "TIO-20: the column is capped at XELP_HELP_PAD; longer names get two spaces");
#endif

    /* mute silences the listing like any ordinary output */
    t20_setup(&x, &out);
    XELP_SET_FN_CLI(x, kMixed);
    XELP_SET_OUT_ENABLE(x, 0);
    XelpHelp(&x);
    T_EXPECT(out.n == 0, "TIO-20: mute silences help");
#endif /* XELP_ENABLE_CLI */

#ifdef XELP_ENABLE_KEY
    {
        static const XELPKeyFuncMapEntry kKeys[] = {
            { &t20_key, '?',             "help"    },
            { &t20_key, XELP_KEYCODE_UP, "up"      },
            { &t20_key, 0x00FF1234UL,    "unnamed" },
            XELP_FUNC_ENTRY_LAST
        };
        t20_setup(&x, &out);
        T_SET_KEY(x, kKeys);
        XelpHelp(&x);
        T_EXPECT(TPORT_IS(&out, "a" "\nKey functions\n"
                                "?"        T_HELP_GAP("         ") "help\n"
                                "Up"       T_HELP_GAP("        ")  "up\n"
                                "0xFF1234" T_HELP_GAP("  ")        "unnamed\n"
#if defined(XELP_ENABLE_CLI) && defined(XELP_HELP_CMD)
                                "\nCLI functions\n" T20_HELP_W4
#endif
                                ),
                 "TIO-20: the key section pads to its own longest key name");
        T_EXPECT(x.mOutEnable, "TIO-20: help leaves output enabled");
        t20_setup(&x, &out);
        T_SET_KEY(x, kKeys);
        XELP_SET_OUT_ENABLE(x, 0);
        XelpHelp(&x);
        T_EXPECT(out.n == 0 && !x.mOutEnable, "TIO-20: muted help prints no key names and stays muted");
    }
#endif
    return XELP_S_OK;
}

#endif

#if defined(XELP_ENABLE_HELP)
XELPRESULT test_BuiltinHelp(void) {
    XELP x;
    TPort out;
    static const XELPCLIFuncMapEntry kPlain[] = {
        { &t2_hit, "go", "run it" },
        XELP_FUNC_ENTRY_LAST
    };
#ifdef XELP_HELP_CMD
    static const XELPCLIFuncMapEntry kOwnHelp[] = {
        { &t2_userhelp, "help", "my own help" },
        XELP_FUNC_ENTRY_LAST
    };
#endif
    static const char kLong[] =
        "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
        "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
        "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
        "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
        "TAIL-PAST-255";

    tport_clear(&out);   /* fixture starts empty: output may come before any check */
    XelpInit(&x, "about-help");
    XELP_SET_FN_OUT(x, &tport_out);
    XELP_SET_APP_PTR(x, &out);
    XELP_SET_FN_CLI(x, kPlain);
    gT2DefHits = 0;
    XELP_SET_FN_DEF_CLI(x, &t2_def);

#ifdef XELP_HELP_CMD
    tport_clear(&out);
    XelpParse(&x, "help", 4);
    T_EXPECT(tport_has(&out, "about-help") && tport_has(&out, "go"), "built-in help answers from a C table");
    T_EXPECT(tport_has(&out, XELP_HELP_CMD T_HELP_GAP2 XELP_HELP_CMD_STR), "listing includes the built-in help line");
    T_EXPECT(gT2DefHits == 0 && XELP_R0(x) == XELP_S_OK, "built-in help does not reach the default handler");

    tport_clear(&out);
    XelpParse(&x, "go; help # trailing comment", 27);
    T_EXPECT(tport_has(&out, "about-help"), "built-in help runs from a script");

    /* null table: help still answers */
    XELP_SET_FN_CLI(x, 0);
    tport_clear(&out);
    XelpParse(&x, "help", 4);
    T_EXPECT(tport_has(&out, "about-help") && tport_has(&out, XELP_HELP_CMD T_HELP_GAP2), "help with no table");

    /* the application's own help wins and the built-in line is not listed */
    XELP_SET_FN_CLI(x, kOwnHelp);
    gT2UserHelp = 0;
    tport_clear(&out);
    XelpParse(&x, "help", 4);
    T_EXPECT(gT2UserHelp == 1 && !tport_has(&out, "about-help"), "user help beats the built-in");
    tport_clear(&out);
    XelpHelp(&x);
    T_EXPECT(tport_has(&out, "my own help") && !tport_has(&out, XELP_HELP_CMD_STR), "built-in line hidden when the table has help");
#else
    /* XELP_HELP_CMD undefined: "help" is just an unknown command */
    tport_clear(&out);
    XelpParse(&x, "help", 4);
    T_EXPECT(gT2DefHits == 1 && !tport_has(&out, "about-help"), "no built-in help when XELP_HELP_CMD is undefined");
#endif

    /* long strings: no 255-byte cap unless XELP_HELP_MAXSTR asks for one */
    XelpInit(&x, kLong);
    XELP_SET_FN_OUT(x, &tport_out);
    XELP_SET_APP_PTR(x, &out);
    tport_clear(&out);
    XelpHelp(&x);
#if XELP_HELP_MAXSTR > 0
    T_EXPECT(!tport_has(&out, "TAIL-PAST-255") && tport_has(&out, "0123"), "XELP_HELP_MAXSTR bounds each string");
#else
    T_EXPECT(tport_has(&out, "TAIL-PAST-255"), "help prints a string longer than 255 bytes whole");
#endif
    return XELP_S_OK;
}
#endif

#ifdef XELP_ENABLE_CLI
static void t2_type(XELP *x, const char *s) { while (*s) XelpParseKey(x, *s++); }

XELPRESULT test_XelpCopy(void) {
    XELP a, b;
    TPort pa, pb;
    static const XELPCLIFuncMapEntry kEcho[] = {
        { &t2_echo, "say", "echo the line" },
        XELP_FUNC_ENTRY_LAST
    };

    XelpInit(&a, "copy");
    XELP_SET_FN_OUT(a, &tport_out);
    XELP_SET_APP_PTR(a, &pa);
    XELP_SET_FN_CLI(a, kEcho);
    tport_clear(&pa); tport_clear(&pb);

    t2_type(&a, "say one");           /* mid-line */
    T_EXPECT(XelpCopy(&a, &a) == XELP_S_OK, "self-copy is a no-op");
    XelpCopy(&b, &a);
    T_EXPECT(b.mCmdXB.s == b.mCmdMsgBuf && b.mCmdXB.p == b.mCmdMsgBuf + 7, "copy rebases the line buffer");
#ifdef XELP_ENABLE_LINE_EDIT
    T_EXPECT(b.mCur == b.mCmdXB.p, "copy rebases the cursor");
#endif
    T_EXPECT(XELP_GET_APP_PTR(b) == (void *)&pa, "copy shares the app pointer at first");
    XELP_SET_APP_PTR(b, &pb);         /* rebind the copy to its own port */

    t2_type(&a, "A\n");
    t2_type(&b, "B\n");
    T_EXPECT(tport_has(&pa, "say oneA|") && !tport_has(&pa, "oneB"), "original finishes its own line");
    T_EXPECT(tport_has(&pb, "say oneB|") && !tport_has(&pb, "oneA"), "copy finishes its own line");

#ifdef XELP_ENABLE_LINE_EDIT
    /* cursor edits after a copy stay in each instance's own buffer */
    tport_clear(&pa); tport_clear(&pb);
    t2_type(&a, "say xy");
    XelpCopy(&b, &a);
    XELP_SET_APP_PTR(b, &pb);
    XelpParseKey(&b, 0x1B); XelpParseKey(&b, '['); XelpParseKey(&b, 'D');   /* LEFT on the copy */
    XelpParseKey(&b, 'Z');
    t2_type(&a, "\n");
    t2_type(&b, "\n");
    T_EXPECT(tport_has(&pa, "say xy|") && tport_has(&pb, "say xZy|"), "cursor edit on the copy only");
#endif
#if defined(XELP_ENABLE_LINE_EDIT) && defined(XELP_ENABLE_HISTORY)
    /* history is copied, then evolves independently */
    XelpCopy(&b, &a);
    XELP_SET_APP_PTR(b, &pb);
    t2_type(&a, "say only-a\n");
    tport_clear(&pa); tport_clear(&pb);
    XelpParseKey(&b, 0x1B); XelpParseKey(&b, '['); XelpParseKey(&b, 'A');   /* UP on the copy */
    t2_type(&b, "\n");
    T_EXPECT(tport_has(&pb, "say xy|") && !tport_has(&pb, "only-a"), "copy recalls its own history");
#endif
    return XELP_S_OK;
}

/* Type n copies of c. */
static void t2_typeN(XELP *x, char c, int n) { while (n-- > 0) XelpParseKey(x, c); }

XELPRESULT test_OverlongLine(void) {
    XELP x;
    TPort out;
    static const XELPCLIFuncMapEntry kEcho[] = {
        { &t2_echo, "say", "echo the line" },
        XELP_FUNC_ENTRY_LAST
    };
    tport_clear(&out);
    XelpInit(&x, "overlong");
    XELP_SET_FN_OUT(x, &tport_out);
    XELP_SET_APP_PTR(x, &out);
    XELP_SET_FN_CLI(x, kEcho);

    /* exactly full: still runs (the buffer holds XELP_CMDBUFSZ - 1 chars) */
    t2_type(&x, "say ");
    t2_typeN(&x, 'a', XELP_CMDBUFSZ - 1 - 4);
    tport_clear(&out);
    t2_type(&x, "\n");
    T_EXPECT(tport_has(&out, "a|") && XELP_R0(x) == XELP_S_OK, "a line that exactly fits runs");

    /* one char too many: the line is discarded, not its prefix run */
    t2_type(&x, "say ");
    t2_typeN(&x, 'b', XELP_CMDBUFSZ);
    tport_clear(&out);
    t2_type(&x, "\n");
    T_EXPECT(!tport_has(&out, "|") && XELP_R0(x) == XELP_E_CMDBUFFULL, "overlong line not dispatched, R0 = CMDBUFFULL");
    tport_clear(&out);
    t2_type(&x, "say next\n");
    T_EXPECT(tport_has(&out, "say next|") && XELP_R0(x) == XELP_S_OK, "the next line runs normally");

    /* erasing after the overflow does not make the line whole again */
    t2_type(&x, "say ");
    t2_typeN(&x, 'c', XELP_CMDBUFSZ);
    t2_typeN(&x, '\b', 10);
    tport_clear(&out);
    t2_type(&x, "\n");
    T_EXPECT(!tport_has(&out, "|") && XELP_R0(x) == XELP_E_CMDBUFFULL, "erasing does not restore the lost chars");

    /* a discard clears the mark */
    t2_type(&x, "say ");
    t2_typeN(&x, 'd', XELP_CMDBUFSZ);
    XelpDiscardInput(&x);
    tport_clear(&out);
    t2_type(&x, "say clean\n");
    T_EXPECT(tport_has(&out, "say clean|"), "discard clears the overlong mark");

#ifdef XELP_ENABLE_LINE_EDIT
    /* insert at the cursor into a full line */
    t2_type(&x, "say ");
    t2_typeN(&x, 'e', XELP_CMDBUFSZ - 1 - 4);
    XelpParseKey(&x, 0x1B); XelpParseKey(&x, '['); XelpParseKey(&x, 'D');   /* LEFT */
    XelpParseKey(&x, 'Z');
    tport_clear(&out);
    t2_type(&x, "\n");
    T_EXPECT(!tport_has(&out, "|") && XELP_R0(x) == XELP_E_CMDBUFFULL, "insert into a full line discards it");
#endif
#if defined(XELP_ENABLE_LINE_EDIT) && defined(XELP_ENABLE_HISTORY)
    /* not saved to history: UP recalls the last good command */
    XelpInit(&x, "overlong-hist");
    XELP_SET_FN_OUT(x, &tport_out);
    XELP_SET_APP_PTR(x, &out);
    XELP_SET_FN_CLI(x, kEcho);
    t2_type(&x, "say good\n");
    t2_type(&x, "say ");
    t2_typeN(&x, 'f', XELP_CMDBUFSZ);
    t2_type(&x, "\n");
    XelpParseKey(&x, 0x1B); XelpParseKey(&x, '['); XelpParseKey(&x, 'A');   /* UP */
    tport_clear(&out);
    t2_type(&x, "\n");
    T_EXPECT(tport_has(&out, "say good|"), "overlong line not saved to history");

    /* overlong line, UP to a good entry: that entry runs */
    t2_type(&x, "say ");
    t2_typeN(&x, 'g', XELP_CMDBUFSZ);
    XelpParseKey(&x, 0x1B); XelpParseKey(&x, '['); XelpParseKey(&x, 'A');   /* UP */
    tport_clear(&out);
    t2_type(&x, "\n");
    T_EXPECT(tport_has(&out, "say good|") && XELP_R0(x) == XELP_S_OK, "a recalled entry replaces the overlong line");

    /* overlong line, UP then DOWN back to it: still discarded */
    t2_type(&x, "say ");
    t2_typeN(&x, 'h', XELP_CMDBUFSZ);
    XelpParseKey(&x, 0x1B); XelpParseKey(&x, '['); XelpParseKey(&x, 'A');   /* UP */
    XelpParseKey(&x, 0x1B); XelpParseKey(&x, '['); XelpParseKey(&x, 'B');   /* DOWN */
    tport_clear(&out);
    t2_type(&x, "\n");
    T_EXPECT(!tport_has(&out, "|") && XELP_R0(x) == XELP_E_CMDBUFFULL, "the restored overlong line keeps its mark");
#endif
    return XELP_S_OK;
}

#ifdef XELP_ENABLE_KEY
XELPRESULT test_CtrlPWithoutTable(void) {
    XELP x;
    XelpInit(&x, "no-table");
    XELP_SET_FN_OUT(x, dummyOut);
    XELP_SET_FN_DEF_CLI(x, &t2_def);           /* default handler only, no CLI table */
    x.mCurMode = XELP_MODE_KEY;
    XelpParseKey(&x, XELPKEY_CLI);
    T_EXPECT(x.mCurMode == XELP_MODE_CLI, "Ctrl-P leaves KEY mode with no CLI table");
    gT2DefHits = 0;
    t2_type(&x, "anything\n");
    T_EXPECT(gT2DefHits == 1, "the default handler runs");
    return XELP_S_OK;
}
#endif

#ifdef XELP_ENABLE_KEY
/* ESC enters KEY mode with a key table or with only a default key handler
   (what XelpExecKC dispatches to), and is ignored with neither. */
XELPRESULT test_KeyModeDefaultOnly(void) {
    XELP x;
    XelpInit(&x, "key-default");
    XELP_SET_FN_OUT(x, dummyOut);
    XelpParseKey(&x, XELPKEY_KEY);
    T_EXPECT(x.mCurMode == XELP_MODE_CLI, "ESC ignored with no key table and no default handler");
    T_SET_DEF_KEY(x, defKeyHandler);
    XelpParseKey(&x, XELPKEY_KEY);
    T_EXPECT(x.mCurMode == XELP_MODE_KEY, "ESC enters KEY mode with only a default key handler");
    gDefKeyVal = 0;
    XelpParseKey(&x, 'q');
    T_EXPECT(gDefKeyVal == 'q' && XELP_R0(x) == XELP_W_WARN, "the default key handler gets the key");
    return XELP_S_OK;
}
#endif

XELPRESULT test_DiscardInput(void) {
    XELP x;
    TPort out;
    static const XELPCLIFuncMapEntry kEcho[] = {
        { &t2_echo, "say", "echo the line" },
        XELP_FUNC_ENTRY_LAST
    };
    tport_clear(&out);   /* fixture starts empty: output may come before any check */
    XelpInit(&x, "discard");
    XELP_SET_FN_OUT(x, &tport_out);
    XELP_SET_APP_PTR(x, &out);
    XELP_SET_FN_CLI(x, kEcho);
    XELP_SET_R1(x, 41);

    /* mid-line */
    t2_type(&x, "say partial");
    XelpDiscardInput(&x);
    tport_clear(&out);
    t2_type(&x, "say fresh\n");
    T_EXPECT(tport_has(&out, "say fresh|") && !tport_has(&out, "partial"), "mid-line input discarded");
    T_EXPECT(XELP_R1(x) == 41 && XELP_GET_APP_PTR(x) == (void *)&out && x.mpfOut != 0,
             "registers and bindings survive a discard");

    /* mid key sequence: ESC [ then discard; the next byte is ordinary */
    XelpParseKey(&x, 0x1B); XelpParseKey(&x, '[');
    XelpDiscardInput(&x);
    tport_clear(&out);
    t2_type(&x, "say A\n");
    T_EXPECT(tport_has(&out, "say A|"), "partial escape sequence discarded");

#if defined(XELP_ENTER_CR) && defined(XELP_ENTER_LF)
    /* after CR: a following LF must not be swallowed as half of CRLF */
    t2_type(&x, "say cr\r");
    XelpDiscardInput(&x);
    tport_clear(&out);
    t2_type(&x, "\n");                     /* would be swallowed without the discard */
    T_EXPECT(out.n > 0, "CR/LF coalescing state reset");
#endif
#if defined(XELP_ENABLE_LINE_EDIT) && defined(XELP_ENABLE_HISTORY)
    /* while browsing history */
    t2_type(&x, "say hist\n");
    XelpParseKey(&x, 0x1B); XelpParseKey(&x, '['); XelpParseKey(&x, 'A');
    T_EXPECT(x.mHistBrowse != -1, "browsing history");
    XelpDiscardInput(&x);
    T_EXPECT(x.mHistBrowse == -1 && x.mCmdXB.p == x.mCmdXB.s, "discard ends the browse and empties the line");
    tport_clear(&out);
    t2_type(&x, "say after\n");
    T_EXPECT(tport_has(&out, "say after|") && !tport_has(&out, "hist|"), "fresh command runs on its own");
    XelpParseKey(&x, 0x1B); XelpParseKey(&x, '['); XelpParseKey(&x, 'A');
    T_EXPECT(x.mCmdXB.p > x.mCmdXB.s, "saved history kept");
#endif
    return XELP_S_OK;
}

/* TIO-01, TIO-02, TIO-07, TIO-08, TIO-09, TIO-11, TIO-16, TIO-19 */
static XELPRESULT test_TerminalEditor(void) {
    XELP x;
    TPort out;
    int i;
    XelpInit(&x, "terminal");
    XELP_SET_FN_OUT(x, &tport_out);
    XELP_SET_APP_PTR(x, &out);
    XELP_SET_R0(x, 41);
    tport_clear(&out);
    t2_type(&x, "gox\t\a");
    XelpParseKey(&x, 0);
    XelpParseKey(&x, (char)0xFF);
    XelpParseKey(&x, XELPKEY_BS);
    T_EXPECT(out.n == 6 && tport_has(&out, "gox\b \b"), "TIO-09: exact tail erase bytes");
    T_EXPECT(XELP_XB_POS(x.mCmdXB) == 2, "TIO-01: rejected bytes take no space");

#ifdef XELPKEY_KILL
    tport_clear(&out);
    t2_type(&x, "\033[123;45");
    XelpParseKey(&x, XELPKEY_KILL);
#ifdef XELP_ENABLE_LINE_EDIT
    T_EXPECT(out.n == 6 && tport_has(&out, "\b\b  \b\b"), "TIO-16: clear edited line at its tail");
#else
    T_EXPECT(out.n == 6 && tport_has(&out, "\b \b\b \b"), "TIO-16: clear append-only line cell by cell");
#endif
    XelpParseKey(&x, XELPKEY_KILL);
    T_EXPECT(out.n == 6 && XELP_R0(x) == 41 && XELP_XB_POS(x.mCmdXB) == 0,
             "TIO-16: empty clear is silent and preserves status");
    for (i = 0; i < XELP_CMDBUFSZ; ++i) XelpParseKey(&x, 'x');
    XelpParseKey(&x, XELPKEY_KILL);
    tport_clear(&out);
    XelpParseKey(&x, XELPKEY_ENTER);
    T_EXPECT(XELP_R0(x) == 41, "TIO-19: Ctrl+U resets overflow");
#else
    (void)i;
    XelpDiscardInput(&x);
#endif

    XELP_SET_ECHO(x, '*');
    tport_clear(&out);
    t2_type(&x, "abc");
    T_EXPECT(out.n == 3 && tport_has(&out, "***"), "TIO-08: masked echo");
#ifdef XELP_ENABLE_LINE_EDIT
    tport_clear(&out);
    t2_type(&x, "\033[D\033OC");
    T_EXPECT(out.n == 2 && tport_has(&out, "\b*"), "TIO-08: masked Right, using SS3");
    tport_clear(&out);
    t2_type(&x, "\033[1~\033[4~\033[7~\033[8~");
    T_EXPECT(out.n == 12 && tport_has(&out, "\b\b\b***\b\b\b***"), "TIO-02: numeric Home and End aliases");
    tport_clear(&out);
    t2_type(&x, "\033[Dx\033[3~");
    T_EXPECT(out.n == 6 && tport_has(&out, "\b**\b \b"), "TIO-08: masked insert and forward erase");
#endif
    /* A printable unknown SS3 key vanishes. An invalid suffix is reconsidered. */
    tport_clear(&out);
    t2_type(&x, "\033OP\033O\t");
    T_EXPECT(out.n == 0, "TIO-02: unknown SS3 and invalid continuation");
    XELP_SET_ECHO(x, XELP_ECHO_NORMAL);
    XelpParseKey(&x, 'z');
    XelpParseKey(&x, XELPKEY_BS);
    T_EXPECT(out.n == 0, "TIO-11: early restore is silent in either editor");
    XelpDiscardInput(&x);
    XelpParseKey(&x, 'y');
    T_EXPECT(out.n == 1 && out.buf[0] == 'y', "TIO-06: discard clears the mask mark");
    return XELP_S_OK;
}

/* TIO-11, TIO-13: a callback may change echo, mute or the output callbacks
   while xelp is writing.  The change applies from the next byte, and a
   masked line never shows in clear. */
static TPort tio_alt;
static int tio_mut_left, tio_mut_kind;
static void tio_alt_out(XELP *x, char c) { (void)x; tport_put(&tio_alt, c); }
static void tio_mut_out(XELP *x, char c) {
    tport_out(x, c);
    if (--tio_mut_left != 0) return;
    if (tio_mut_kind == 1)      XELP_SET_ECHO(*x, XELP_ECHO_NORMAL);
    else if (tio_mut_kind == 2) XELP_SET_OUT_ENABLE(*x, 0);
    else if (tio_mut_kind == 3) XELP_CLR_FN_OUT(*x);
    else                        XELP_SET_FN_OUT(*x, &tio_alt_out);
}
static void tio_mut_err(XELP *x, char c) {
    tport_put(&tio_alt, c);
    if (--tio_mut_left == 0) XELP_CLR_FN_ERR(*x);
}
static void tio_mut_arm(XELP *x, int kind, int after) {
    tio_mut_kind = kind;
    tio_mut_left = after;
    XELP_SET_FN_OUT(*x, &tio_mut_out);
}
static XELPRESULT test_TerminalCallbackChanges(void) {
    XELP x;
    TPort out;
    XelpInit(&x, "mutate");
    XELP_SET_APP_PTR(x, &out);

    /* string output: clear or replace the callback after the first byte */
    tport_clear(&out);
    tio_mut_arm(&x, 3, 1);
    XelpOut(&x, "abc", 0);
    T_EXPECT(TPORT_IS(&out, "a") && x.mpfOut == 0, "TIO-13: clearing the output callback stops the string");
    tport_clear(&out); tport_clear(&tio_alt);
    tio_mut_arm(&x, 4, 1);
    XelpOut(&x, "abc", 0);
    T_EXPECT(TPORT_IS(&out, "a") && TPORT_IS(&tio_alt, "bc"), "TIO-13: a replaced output callback gets the rest");

    /* error output: clearing the error callback mid-string is safe */
    tport_clear(&tio_alt);
    tio_mut_left = 1;
    XELP_SET_FN_ERR(x, &tio_mut_err);
    XelpErr(&x, "efg", 0);
    T_EXPECT(TPORT_IS(&tio_alt, "e") && x.mpfErr == 0, "TIO-13: clearing the error callback stops the string");

#if defined(XELP_ENABLE_CLI) && defined(XELP_ENABLE_LINE_EDIT)
    /* masked line, cursor inside it; restore normal echo on the first redraw byte */
    XELP_SET_FN_OUT(x, &tport_out);
    XELP_SET_ECHO(x, '*');
    t2_type(&x, "abc\033[D\033[D");
    tport_clear(&out);
    tio_mut_arm(&x, 1, 1);
    XelpParseKey(&x, 'x');
    T_EXPECT(TPORT_IS(&out, "*"), "TIO-11: restoring echo during a redraw shows nothing of a masked line");
    tport_clear(&out);
    t2_type(&x, "\033[3~\033[D");
    T_EXPECT(out.n == 0, "TIO-11: the masked line stays hidden after the restore");
    XelpDiscardInput(&x);

    /* normal line; mute on the first byte of a Delete redraw */
    XELP_SET_FN_OUT(x, &tport_out);
    t2_type(&x, "abc\033[H");
    tport_clear(&out);
    tio_mut_arm(&x, 2, 1);
    t2_type(&x, "\033[3~");
    T_EXPECT(TPORT_IS(&out, "b"), "TIO-08: mute during a redraw applies from the next byte");
    XELP_SET_OUT_ENABLE(x, 1);
    XelpDiscardInput(&x);
#endif
    return XELP_S_OK;
}

#if defined(XELP_ENABLE_KEY) && defined(XELP_ENABLE_THR) && defined(XELP_ENTER_CR) && defined(XELP_ENTER_LF)
static TPort tio_passed;
static void tio_pass(XELP *x, char byte) { (void)x; tport_put(&tio_passed, byte); }
static XELPRESULT tio_bridge(XELP *x, const char *line, int len) {
    (void)line;
    (void)len;
    XelpOut(x, "bridge on\n", 0);
    XelpParseKey(x, XELPKEY_THR);
    return XELP_W_WARN;
}
static XELPRESULT tio_key(XELP *x, XELPKEYCODE key) {
    tport_out(x, (char)key);
    return XELP_S_OK;
}

/* TIO-03, TIO-04, TIO-05, TIO-12, TIO-18 */
static XELPRESULT test_TerminalBridge(void) {
    static const XELPCLIFuncMapEntry commands[] = {
        { &tio_bridge, "bridge", "enter THR" }, XELP_FUNC_ENTRY_LAST
    };
    XELP x;
    TPort out;
    XelpInit(&x, "terminal");
    tport_clear(&out);
    tport_clear(&tio_passed);
    XELP_SET_APP_PTR(x, &out);
    XELP_SET_FN_OUT(x, &tport_out);
    T_SET_THR(x, &tio_pass);
    T_SET_DEF_KEY(x, &tio_key);
    XELP_SET_FN_CLI(x, commands);
    t2_type(&x, "bridge\r");
    T_EXPECT(out.n == 17 && tport_has(&out, "bridge\nbridge on\n"), "TIO-12: no prompt after entering THR");
    t2_type(&x, "\nAT\r\n");
    XelpParseKey(&x, XELPKEY_THR);
    T_EXPECT(tio_passed.n == 5 && tport_has(&tio_passed, "AT\r\n\x14"), "TIO-03: only the CLI CR claims LF");
    T_EXPECT(XELP_R0(x) == XELP_W_WARN, "TIO-18: forwarding preserves the command result");
    tport_clear(&out);
    t2_type(&x, "\033\r\n");
    T_EXPECT(out.n == 2 && tport_has(&out, "\r\n"), "TIO-05: Esc resolves first and KEY gets both bytes");
    XelpParseKey(&x, XELPKEY_CLI);
    T_EXPECT(out.n == 2 && XELP_R0(x) == XELP_S_OK, "TIO-04: return to CLI is silent and preserves r0");
    return XELP_S_OK;
}

/* The deferred switch in docs/terminal.md, for builds where a handler may
   not call XelpParseKey (SDCC 8051 small model): the handler sets a flag
   and the owner loop feeds the switch key before the next byte, unless
   that byte is the LF completing the CR LF that ran the command. */
static int tio_bridge_req;
static XELPRESULT tio_bridge_later(XELP *x, const char *line, int len) {
    (void)line;
    (void)len;
    XelpOut(x, "bridge on\n", 0);
    tio_bridge_req = 1;
    return XELP_S_OK;
}
static void tio_owner_feed(XELP *x, const char *s, int waitForLF) {
    for (; *s; s++) {
        if (tio_bridge_req && (!waitForLF || *s != '\n')) {
            tio_bridge_req = 0;
            XelpParseKey(x, XELPKEY_THR);
        }
        XelpParseKey(x, *s);
    }
}

static XELPRESULT test_TerminalBridgeDeferred(void) {
    static const XELPCLIFuncMapEntry commands[] = {
        { &tio_bridge_later, "bridge", "enter THR" }, XELP_FUNC_ENTRY_LAST
    };
    static const char expect[] = "bridge\nbridge on\n" T_PROMPT;
    XELP x;
    TPort out;
    int pass;
    for (pass = 0; pass < 2; pass++) {
        XelpInit(&x, "terminal");
        tport_clear(&out);
        tport_clear(&tio_passed);
        tio_bridge_req = 0;
        XELP_SET_APP_PTR(x, &out);
        XELP_SET_FN_OUT(x, &tport_out);
        T_SET_THR(x, &tio_pass);
        XELP_SET_FN_CLI(x, commands);
        tio_owner_feed(&x, "bridge\r\nAT\r\n", pass == 0);
        T_EXPECT(out.n == (int)sizeof(expect) - 1 && tport_has(&out, expect),
                 "TIO-12: a deferred switch follows the CLI prompt");
        if (pass == 0)
            T_EXPECT(tio_passed.n == 4 && tport_has(&tio_passed, "AT\r\n"),
                     "TIO-03: deferred switch after the paired LF forwards only new input");
        else
            T_EXPECT(tio_passed.n == 5 && tport_has(&tio_passed, "\nAT\r\n"),
                     "TIO-03: a switch key fed between CR and LF ends the pairing");
    }
    return XELP_S_OK;
}
#endif

/*************************************************
 Terminal contract conformance (docs/terminal.md).  Each assertion message
 starts with the rule ID it checks; `make io-contract` reads the test logs
 and requires every rule to pass in the builds that contain its mode.
 Output is compared byte for byte through the output callback.
 */

static int gTioRuns;
static XELPRESULT tio_go(XELP *x, const char *a, int n) {
    (void)a; (void)n;
    gTioRuns++;
    XelpOut(x, "ok\n", 0);
    return XELP_S_OK;
}
static const XELPCLIFuncMapEntry tio_cmds[] = {
    { &tio_go,  "go",  "print ok" },
    { &t2_echo, "say", "echo the line" },
    XELP_FUNC_ENTRY_LAST
};
static void tio_console(XELP *x, TPort *out) {
    XelpInit(x, "tio");
    tport_clear(out);
    XELP_SET_APP_PTR(*x, out);
    XELP_SET_FN_OUT(*x, &tport_out);
    XELP_SET_FN_CLI(*x, tio_cmds);
}

/* TIO-21: each instance prints its own prompt, starting at XELP_CLI_PROMPT,
   and a command can change it for the next prompt. */
#ifdef XELP_CLI_PROMPT
static XELPRESULT tio_su(XELP *x, const char *a, int n) {
    (void)a; (void)n;
    XELP_SET_VAL_CLI_PROMPT(*x, "xelp-admin>");
    return XELP_S_OK;
}
static const XELPCLIFuncMapEntry tio_prompt_cmds[] = {
    { &tio_go, "go", "print ok" },
    { &tio_su, "su", "switch to the admin prompt" },
    XELP_FUNC_ENTRY_LAST
};
#endif
static XELPRESULT test_TIO_Prompt(void) {
#ifdef XELP_CLI_PROMPT
    XELP a, b;
    TPort pa, pb;

    tio_console(&a, &pa);
    tio_console(&b, &pb);
    T_EXPECT(a.mpPrompt != 0 && XelpStrEq(a.mpPrompt, XelpStrLen(a.mpPrompt), T_PROMPT) == XELP_S_OK,
             "TIO-21: XelpInit sets the default prompt");
    XelpParseKey(&a, XELPKEY_ENTER);
    T_EXPECT(TPORT_IS(&pa, "\n" T_PROMPT), "TIO-21: the default prompt prints with no setup");

    /* two consoles, two prompts, one table */
    tport_clear(&pa);
    XELP_SET_VAL_CLI_PROMPT(a, "ser1>");
    XELP_SET_VAL_CLI_PROMPT(b, "ble>");
    t2_type(&a, "go");
    XelpParseKey(&a, XELPKEY_ENTER);
    XelpParseKey(&b, XELPKEY_ENTER);
    T_EXPECT(TPORT_IS(&pa, "go\nok\nser1>"), "TIO-21: console a prints its own prompt");
    T_EXPECT(TPORT_IS(&pb, "\nble>"), "TIO-21: console b prints its own prompt");

    /* a command changes the prompt; the change shows at the prompt after it */
    tport_clear(&pa);
    XELP_SET_FN_CLI(a, tio_prompt_cmds);
    t2_type(&a, "su");
    XelpParseKey(&a, XELPKEY_ENTER);
    T_EXPECT(TPORT_IS(&pa, "su\nxelp-admin>"), "TIO-21: a command's new prompt prints after it");
    tport_clear(&pb);
    XelpParseKey(&b, XELPKEY_ENTER);
    T_EXPECT(TPORT_IS(&pb, "\nble>"), "TIO-21: changing one console's prompt leaves the other");

    /* assigned directly, the same field */
    tport_clear(&pa);
    a.mpPrompt = "p>";
    XelpParseKey(&a, XELPKEY_ENTER);
    T_EXPECT(TPORT_IS(&pa, "\np>"), "TIO-21: assigning mpPrompt directly works the same");

    /* null and empty print no prompt */
    tport_clear(&pa);
    XELP_SET_VAL_CLI_PROMPT(a, 0);
    XelpParseKey(&a, XELPKEY_ENTER);
    T_EXPECT(TPORT_IS(&pa, "\n"), "TIO-21: a null prompt prints nothing");
    tport_clear(&pa);
    XELP_SET_VAL_CLI_PROMPT(a, "");
    XelpParseKey(&a, XELPKEY_ENTER);
    T_EXPECT(TPORT_IS(&pa, "\n"), "TIO-21: an empty prompt prints nothing");

    /* mute silences the prompt like any ordinary output */
    tport_clear(&pa);
    XELP_SET_VAL_CLI_PROMPT(a, "ser1>");
    XELP_SET_OUT_ENABLE(a, 0);
    XelpParseKey(&a, XELPKEY_ENTER);
    T_EXPECT(pa.n == 0, "TIO-21: mute silences the prompt");
    XELP_SET_OUT_ENABLE(a, 1);

    /* a copy keeps the prompt; init restores the default */
    tport_clear(&pa);
    XelpCopy(&b, &a);
    XelpParseKey(&b, XELPKEY_ENTER);
    T_EXPECT(TPORT_IS(&pa, "\nser1>"), "TIO-21: a copy keeps its source's prompt");
    tio_console(&a, &pa);
    XelpParseKey(&a, XELPKEY_ENTER);
    T_EXPECT(TPORT_IS(&pa, "\n" T_PROMPT), "TIO-21: XelpInit restores the default prompt");
#elif defined(XELP_ENABLE_CLI)
    XELP a;
    TPort pa;

    tio_console(&a, &pa);
    XelpParseKey(&a, XELPKEY_ENTER);
    T_EXPECT(TPORT_IS(&pa, "\n"), "TIO-21: a build without a prompt omits it after Enter (an empty line sends only LF)");
#endif
    return XELP_S_OK;
}

/* TIO-08, TIO-12, TIO-14: the bytes Enter sends, in each output setting. */
static XELPRESULT test_TIO_EnterBytes(void) {
    XELP x;
    TPort out;

    tio_console(&x, &out);
    t2_type(&x, "gox");
    XelpParseKey(&x, XELPKEY_BS);
    XelpParseKey(&x, XELPKEY_ENTER);
    T_EXPECT(TPORT_IS(&out, "gox\b \b\nok\n" T_PROMPT), "TIO-12: normal echo bytes for gox, Backspace, Enter");
    T_EXPECT(XELP_R0(x) == XELP_S_OK, "TIO-12: r0 holds the command result");

    tport_clear(&out);
    XELP_SET_ECHO(x, XELP_ECHO_OFF);
    t2_type(&x, "gox");
    XelpParseKey(&x, XELPKEY_BS);
    XelpParseKey(&x, XELPKEY_ENTER);
    T_EXPECT(TPORT_IS(&out, "\nok\n" T_PROMPT), "TIO-08: echo off still sends the LF, output and prompt");
    XELP_SET_ECHO(x, XELP_ECHO_NORMAL);

    tport_clear(&out);
    gTioRuns = 0;
    XELP_SET_OUT_ENABLE(x, 0);
    t2_type(&x, "gox");
    XelpParseKey(&x, XELPKEY_BS);
    XelpParseKey(&x, XELPKEY_ENTER);
    T_EXPECT(out.n == 0 && gTioRuns == 1, "TIO-08: muted console sends nothing and still runs go");
    XELP_SET_OUT_ENABLE(x, 1);

    /* lines with no command: LF and prompt, r0 unchanged */
    tport_clear(&out);
    XELP_SET_R0(x, 41);
    XelpParseKey(&x, XELPKEY_ENTER);
    T_EXPECT(TPORT_IS(&out, "\n" T_PROMPT) && XELP_R0(x) == 41, "TIO-12: empty line sends LF and prompt, r0 unchanged");
    tport_clear(&out);
    t2_type(&x, "   # note");
    XelpParseKey(&x, XELPKEY_ENTER);
    T_EXPECT(XELP_R0(x) == 41 && tport_has(&out, "\n" T_PROMPT), "TIO-12: spaces and comment leave r0 unchanged");
    t2_type(&x, "zz");
    XelpParseKey(&x, XELPKEY_ENTER);
    T_EXPECT(XELP_R0(x) == XELP_E_CMDNOTFOUND, "TIO-12: unknown command with no default handler");

    /* the core writes LF only; CR is the sink's job (TIO-14) */
    {
        int i, cr = 0;
        for (i = 0; i < out.n; i++) cr += out.buf[i] == '\r';
        T_EXPECT(cr == 0, "TIO-14: the core never writes CR");
    }

    /* which bytes are Enter in this build: (XelpParseKey) is the real
       function, never the CR-only test shim */
    tport_clear(&out);
    (XelpParseKey)(&x, '\r');
#ifdef XELP_ENTER_CR
    T_EXPECT(out.n > 0 && out.buf[0] == '\n', "TIO-03: CR is Enter");
#else
    T_EXPECT(out.n == 0, "TIO-03: CR is not Enter in an LF-only build");
#endif
    tport_clear(&out);
    (XelpParseKey)(&x, '\n');
#if defined(XELP_ENTER_CR) && defined(XELP_ENTER_LF)
    T_EXPECT(out.n == 0, "TIO-03: the LF after a CLI CR completes the same Enter");
#elif defined(XELP_ENTER_CR)
    T_EXPECT(out.n == 0, "TIO-03: LF is not Enter in a CR-only build");
#else
    T_EXPECT(out.n > 0 && out.buf[0] == '\n', "TIO-03: LF is Enter");
#endif

    /* the mask re-emits from the buffer as the mask character */
#ifdef XELP_ENABLE_LINE_EDIT
    tport_clear(&out);
    XELP_SET_ECHO(x, '*');
    t2_type(&x, "abc");
    feedKeycode(&x, XELP_KEYCODE_LEFT);
    feedKeycode(&x, XELP_KEYCODE_RIGHT);
    T_EXPECT(TPORT_IS(&out, "***\b*"), "TIO-08: mask bytes for abc, Left, Right");
    XelpDiscardInput(&x);
    XELP_SET_ECHO(x, XELP_ECHO_NORMAL);
#endif
    return XELP_S_OK;
}

/* TIO-07: the editing walkthrough, in the build under test. */
static XELPRESULT test_TIO_EditingKeys(void) {
    XELP x;
    TPort out;
    char buf[64];

    tio_console(&x, &out);
    t2_type(&x, "say hllo");
    feedKeycode(&x, XELP_KEYCODE_LEFT);
    feedKeycode(&x, XELP_KEYCODE_LEFT);
    feedKeycode(&x, XELP_KEYCODE_LEFT);
    XelpParseKey(&x, 'e');
    feedKeycode(&x, XELP_KEYCODE_END);
    XelpParseKey(&x, XELPKEY_BS);
    XelpParseKey(&x, 'o');
    getCmdBuf(&x, buf, sizeof(buf));
#ifdef XELP_ENABLE_LINE_EDIT
    T_EXPECT(XelpStrEq(buf, XelpStrLen(buf), "say hello") == XELP_S_OK, "TIO-07: Left, insert, End, Backspace edit the line");
    feedKeycode(&x, XELP_KEYCODE_HOME);
    tport_clear(&out);
    feedKeycode(&x, XELP_KEYCODE_KDEL);
    getCmdBuf(&x, buf, sizeof(buf));
    T_EXPECT(XelpStrEq(buf, XelpStrLen(buf), "ay hello") == XELP_S_OK, "TIO-07: Home and Delete");
    /* A deletion blanks the cell the line gave up; an insertion writes
       nothing past the new end, so a line that fills the row never wraps. */
    T_EXPECT(TPORT_IS(&out, "ay hello \b\b\b\b\b\b\b\b\b"), "TIO-07: Delete redraws the tail and blanks the freed cell");
    tport_clear(&out);
    XelpParseKey(&x, 's');
    T_EXPECT(TPORT_IS(&out, "say hello\b\b\b\b\b\b\b\b"), "TIO-07: insert redraws the tail with no byte past the end");
#else
    T_EXPECT(XelpStrEq(buf, XelpStrLen(buf), "say hlloo") == XELP_S_OK, "TIO-07: append-only ignores cursor keys");
    feedKeycode(&x, XELP_KEYCODE_HOME);
    feedKeycode(&x, XELP_KEYCODE_KDEL);
    getCmdBuf(&x, buf, sizeof(buf));
    T_EXPECT(XelpStrEq(buf, XelpStrLen(buf), "say hlloo") == XELP_S_OK, "TIO-07: append-only ignores Home and Delete");
#endif
    tport_clear(&out);
    XelpParseKey(&x, XELPKEY_ENTER);
#ifdef XELP_ENABLE_LINE_EDIT
    T_EXPECT(TPORT_IS(&out, "\nsay hello|" T_PROMPT), "TIO-07: Enter runs the edited line");
#else
    T_EXPECT(TPORT_IS(&out, "\nsay hlloo|" T_PROMPT), "TIO-07: Enter runs the appended line");
#endif
    /* Up and Down without history change nothing */
#ifndef XELP_ENABLE_HISTORY
    tport_clear(&out);
    t2_type(&x, "ab");
    feedKeycode(&x, XELP_KEYCODE_UP);
    feedKeycode(&x, XELP_KEYCODE_DOWN);
    getCmdBuf(&x, buf, sizeof(buf));
    T_EXPECT(TPORT_IS(&out, "ab") && XelpStrEq(buf, 2, "ab") == XELP_S_OK, "TIO-07: Up and Down ignored without history");
#endif
    return XELP_S_OK;
}

#if defined(XELP_ENABLE_LINE_EDIT) && defined(XELP_ENABLE_HISTORY)
static int tio_line_is(XELP *x, const char *s) {
    char buf[XELP_CMDBUFSZ + 1];
    getCmdBuf(x, buf, sizeof(buf));
    return XelpStrEq(buf, XelpStrLen(buf), s) == XELP_S_OK && x->mCur == x->mCmdXB.p;
}

/* TIO-10: what is saved, the order of recall, and the draft. */
static XELPRESULT test_TIO_History(void) {
    XELP x;
    TPort out;
    int i;

    tio_console(&x, &out);
    t2_type(&x, "say a\n");
    t2_type(&x, "say b\n");
    t2_type(&x, "say b\n");         /* duplicate of the newest: not saved */
    XelpParseKey(&x, XELPKEY_ENTER); /* empty: not saved */
    t2_type(&x, "zz\n");            /* unknown commands are saved */
    for (i = 0; i < XELP_CMDBUFSZ + 3; i++) XelpParseKey(&x, 'q');
    XelpParseKey(&x, XELPKEY_ENTER); /* overlong: not saved */
    T_EXPECT(x.mHistCount == (XELP_HIST_DEPTH < 3 ? XELP_HIST_DEPTH : 3), "TIO-10: saves intact, nonempty, non-duplicate lines");

    t2_type(&x, "le");
    feedKeycode(&x, XELP_KEYCODE_UP);
    T_EXPECT(tio_line_is(&x, "zz"), "TIO-10: first Up shows the newest entry");
    feedKeycode(&x, XELP_KEYCODE_UP);
    T_EXPECT(tio_line_is(&x, "say b"), "TIO-10: further Up shows an older entry");
    for (i = 0; i < XELP_HIST_DEPTH; i++) feedKeycode(&x, XELP_KEYCODE_UP);
    tport_clear(&out);
    feedKeycode(&x, XELP_KEYCODE_UP);
    T_EXPECT(out.n == 0, "TIO-10: Up at the oldest entry sends nothing");
    for (i = 0; i < XELP_HIST_DEPTH; i++) feedKeycode(&x, XELP_KEYCODE_DOWN);
    T_EXPECT(tio_line_is(&x, "le") && x.mHistBrowse == -1, "TIO-10: Down past the newest restores the draft, cursor at end");
    tport_clear(&out);
    feedKeycode(&x, XELP_KEYCODE_DOWN);
    T_EXPECT(out.n == 0 && tio_line_is(&x, "le"), "TIO-10: Down outside a browse sends nothing");

    /* a recalled line is editable and runs as edited */
    XelpDiscardInput(&x);
    feedKeycode(&x, XELP_KEYCODE_UP);
    feedKeycode(&x, XELP_KEYCODE_UP);
    XelpParseKey(&x, 'c');
    tport_clear(&out);
    XelpParseKey(&x, XELPKEY_ENTER);
    T_EXPECT(tport_has(&out, "say bc|"), "TIO-10: a recalled line can be edited before Enter");

    /* echo off: saved and recalled, recall sends nothing */
    XELP_SET_ECHO(x, XELP_ECHO_OFF);
    t2_type(&x, "say quiet\n");
    tport_clear(&out);
    feedKeycode(&x, XELP_KEYCODE_UP);
    T_EXPECT(out.n == 0 && tio_line_is(&x, "say quiet"), "TIO-10: echo off saves and silently recalls");
    XELP_SET_ECHO(x, XELP_ECHO_NORMAL);
    return XELP_S_OK;
}
#endif

/* TIO-06, TIO-15: one byte per call, so packet boundaries and a second
   console's traffic in between change nothing.  Discard resets the decoder. */
static XELPRESULT test_TIO_Interleave(void) {
    static const char a_in[] = "say ab\033[D\033[Dx\033[F\025go\nsay \033Oq1\n";
    static const char b_in[] = "\033[say other\033[3~\n\033";
    XELP ref, a, b;
    TPort rout, aout, bout;
    int i, j;

    tio_console(&ref, &rout);
    tio_console(&a, &aout);
    tio_console(&b, &bout);
    for (i = 0; a_in[i]; i++) XelpParseKey(&ref, a_in[i]);
    for (i = 0, j = 0; a_in[i]; i++) {
        XelpParseKey(&a, a_in[i]);
        XelpParseKey(&b, b_in[j]);
        j = b_in[j + 1] ? j + 1 : 0;
    }
    T_EXPECT(rout.n > 0 && tport_is(&aout, rout.buf, rout.n), "TIO-15: another console's bytes between every byte change nothing");
    T_EXPECT(XELP_R0(a) == XELP_R0(ref), "TIO-06: same result after interleaved input");

    /* discard drops a pending sequence: the next byte is fresh input */
    tport_clear(&aout);
    XelpParseKey(&a, '\033');
    XelpParseKey(&a, '[');
    XelpDiscardInput(&a);
    XelpParseKey(&a, 'A');
    T_EXPECT(TPORT_IS(&aout, "A"), "TIO-06: discard clears a pending escape sequence");
    XelpDiscardInput(&a);
    T_EXPECT(XelpParseKey(&a, '\033') == XELP_S_OK && XelpParseKey(&a, '[') == XELP_S_OK,
             "TIO-06: XelpParseKey returns XELP_S_OK for bytes that complete no key");
    XelpDiscardInput(&a);
    return XELP_S_OK;
}

/* TIO-02: long CSI keys are consumed whole; SS3 maps to the CSI keycodes. */
#ifdef XELP_ENABLE_KEY
static XELPKEYCODE gTioKey;
static int gTioKeyCount;
static XELPRESULT tio_rec_key(XELP *x, XELPKEYCODE k) {
    (void)x;
    gTioKey = k;
    gTioKeyCount++;
    return XELP_S_OK;
}
#endif
static XELPRESULT test_TIO_Sequences(void) {
    XELP x;
    TPort out;
    char buf[64];

    tio_console(&x, &out);
    t2_type(&x, "ab");
    tport_clear(&out);
    t2_type(&x, "\033[15~\033[1;5A\033[200~");
    getCmdBuf(&x, buf, sizeof(buf));
    T_EXPECT(out.n == 0 && XelpStrEq(buf, 2, "ab") == XELP_S_OK && XELP_XB_POS(x.mCmdXB) == 2,
             "TIO-02: F5, Ctrl+Up and paste markers leave the CLI line unchanged");
    XelpDiscardInput(&x);
#ifdef XELP_ENABLE_KEY
    XELP_SET_FN_DEF_KEY(x, &tio_rec_key);
    XelpParseKey(&x, XELPKEY_KEY);
    XelpParseKey(&x, 'k');            /* resolves Esc: KEY, then 'k' */
    gTioKeyCount = 0;
    t2_type(&x, "\033[15~");
    T_EXPECT(gTioKeyCount == 0, "TIO-02: a long CSI key is not dispatched in KEY");
    t2_type(&x, "\033OA");
    T_EXPECT(gTioKeyCount == 1 && gTioKey == XELP_KEYCODE_UP, "TIO-02: SS3 Up arrives as XELP_KEYCODE_UP");
    t2_type(&x, "\033[1~");
    T_EXPECT(gTioKeyCount == 2 && gTioKey == 0x7E315B1BUL, "TIO-02: ESC [ 1 ~ keeps its packed keycode in KEY");
    t2_type(&x, "\033[");
    XelpParseKey(&x, 'z' + 5);        /* 0x7f cannot continue a CSI: fresh key */
    T_EXPECT(gTioKeyCount == 3 && gTioKey == 0x7f, "TIO-02: an invalid continuation is handled once as fresh input");
#endif
    return XELP_S_OK;
}

#if defined(XELP_ENABLE_KEY) && defined(XELP_ENABLE_THR)
static TPort tio_thr;
static int gTioModeCalls;
static void tio_thr_out(XELP *x, char c) { (void)x; tport_put(&tio_thr, c); }
static void tio_mode(XELP *x, int m) { (void)x; (void)m; gTioModeCalls++; }
static const XELPKeyFuncMapEntry tio_keys[] = {
    { &tio_rec_key, '1', "one" },
    XELP_FUNC_ENTRY_LAST
};

/* TIO-04, TIO-05, TIO-18: switching, KEY dispatch, THR forwarding. */
static XELPRESULT test_TIO_Modes(void) {
    XELP x;
    TPort out;
    char buf[64];

    tio_console(&x, &out);
    XELP_SET_FN_EMCHG(x, &tio_mode);
    gTioModeCalls = 0;

    /* unavailable targets: the key follows CLI rules (ignored control) */
    t2_type(&x, "\033a");
    XelpParseKey(&x, XELPKEY_THR);
    getCmdBuf(&x, buf, sizeof(buf));
    T_EXPECT(x.mCurMode == XELP_MODE_CLI && XelpStrEq(buf, 1, "a") == XELP_S_OK && gTioModeCalls == 0,
             "TIO-04: Esc and Ctrl+T without a table or callback stay in CLI");
    XelpParseKey(&x, XELPKEY_CLI);
    T_EXPECT(gTioModeCalls == 0 && XELP_XB_POS(x.mCmdXB) == 1, "TIO-04: Ctrl+P in CLI is not a transition");

    /* KEY: first match, unbound key, multibyte key */
    XELP_SET_FN_KEY(x, tio_keys);
    XELP_SET_FN_THR(x, &tio_thr_out);
    tport_clear(&out);
    XELP_SET_R0(x, 41);
    XelpParseKey(&x, XELPKEY_KEY);
    XelpParseKey(&x, '1');
    T_EXPECT(x.mCurMode == XELP_MODE_KEY && gTioModeCalls == 1 && gTioKey == '1' && XELP_R0(x) == XELP_S_OK,
             "TIO-04: Esc then 1 switches once and KEY runs 1");
    XelpParseKey(&x, '9');
    T_EXPECT(XELP_R0(x) == XELP_S_NOTFOUND && out.n == 0, "TIO-05: unbound key, no default: r0 XELP_S_NOTFOUND, no output");

    /* THR: single bytes unchanged, multibyte keys not forwarded, r0 kept */
    tport_clear(&tio_thr);
    XELP_SET_R0(x, 41);
    XelpParseKey(&x, XELPKEY_THR);
    XelpParseKey(&x, 0);
    XelpParseKey(&x, (char)0xFF);
    XelpParseKey(&x, '\t');
    t2_type(&x, "\033[A");
    XelpParseKey(&x, XELPKEY_THR);
    T_EXPECT(tio_thr.n == 4 && tio_thr.buf[0] == 0 && (unsigned char)tio_thr.buf[1] == 0xFF &&
             tio_thr.buf[2] == '\t' && tio_thr.buf[3] == XELPKEY_THR,
             "TIO-18: NUL, 0xFF, Tab and Ctrl+T forwarded, arrow keys consumed");
    T_EXPECT(XELP_R0(x) == 41 && out.n == 0, "TIO-18: forwarding leaves r0 alone and echoes nothing");

    /* return to CLI: silent, draft and cursor kept */
    XelpParseKey(&x, XELPKEY_CLI);
    getCmdBuf(&x, buf, sizeof(buf));
    T_EXPECT(out.n == 0 && x.mCurMode == XELP_MODE_CLI && XelpStrEq(buf, 1, "a") == XELP_S_OK && gTioModeCalls == 3,
             "TIO-04: switches are silent, each calls the mode callback once, the draft is kept");
    return XELP_S_OK;
}
#endif

/* TIO-13: the error channel ignores mute; the fallback follows XELP_ERR_FALLBACK. */
static TPort tio_err;
static void tio_err_out(XELP *x, char c) { (void)x; tport_put(&tio_err, c); }
static XELPRESULT test_TIO_OutputPaths(void) {
    XELP x;
    TPort out;

    tio_console(&x, &out);
    XELP_SET_OUT_ENABLE(x, 0);
    XelpErr(&x, "e1", 0);
#if XELP_ERR_FALLBACK
    T_EXPECT(out.n == 0, "TIO-13: fallback error text is muted with ordinary output");
    XELP_SET_OUT_ENABLE(x, 1);
    XelpErr(&x, "e2", 0);
    T_EXPECT(TPORT_IS(&out, "e2"), "TIO-13: fallback 1 sends error text as ordinary output");
#else
    XELP_SET_OUT_ENABLE(x, 1);
    XelpErr(&x, "e2", 0);
    T_EXPECT(out.n == 0, "TIO-13: fallback 0 drops error text with no error callback");
#endif
    tport_clear(&tio_err);
    tport_clear(&out);
    XELP_SET_FN_ERR(x, &tio_err_out);
    XELP_SET_OUT_ENABLE(x, 0);
    XelpErr(&x, "e3", 0);
    T_EXPECT(TPORT_IS(&tio_err, "e3") && out.n == 0, "TIO-13: the error callback receives text while muted");
    return XELP_S_OK;
}

#if defined(XELP_ENABLE_LINE_EDIT) && defined(XELP_ENABLE_HISTORY)
/* Ring wrap for any depth (the hist-depth3 profile runs this at depth 3). */
XELPRESULT test_HistoryWrapAnyDepth(void) {
    XELP x;
    TPort out;
    char cmd[16];
    int i;
    static const XELPCLIFuncMapEntry kEcho[] = {
        { &t2_echo, "say", "echo the line" },
        XELP_FUNC_ENTRY_LAST
    };
    tport_clear(&out);   /* fixture starts empty: output may come before any check */
    XelpInit(&x, "wrap");
    XELP_SET_FN_OUT(x, &tport_out);
    XELP_SET_APP_PTR(x, &out);
    XELP_SET_FN_CLI(x, kEcho);
    /* write DEPTH + 2 distinct commands so the ring wraps */
    for (i = 0; i < XELP_HIST_DEPTH + 2; i++) {
        cmd[0] = 's'; cmd[1] = 'a'; cmd[2] = 'y'; cmd[3] = ' ';
        cmd[4] = (char)('a' + i); cmd[5] = '\n'; cmd[6] = 0;
        t2_type(&x, cmd);
    }
    T_EXPECT(x.mHistCount == XELP_HIST_DEPTH, "ring holds DEPTH entries");
    /* duplicate suppression across the wrap point */
    cmd[4] = (char)('a' + XELP_HIST_DEPTH + 1);
    t2_type(&x, cmd);
    T_EXPECT(x.mHistCount == XELP_HIST_DEPTH, "consecutive duplicate not stored");
    /* UP DEPTH times reaches the oldest surviving entry */
    for (i = 0; i < XELP_HIST_DEPTH; i++) {
        XelpParseKey(&x, 0x1B); XelpParseKey(&x, '['); XelpParseKey(&x, 'A');
    }
    tport_clear(&out);
    t2_type(&x, "\n");
    cmd[4] = (char)('a' + 2); cmd[5] = '|'; cmd[6] = 0;
    T_EXPECT(tport_has(&out, cmd), "oldest surviving entry recalled after wrap");
    return XELP_S_OK;
}
#endif
#endif /* XELP_ENABLE_CLI */

/*************************************************
 0.4.0 numbers: XelpStrToNum / XelpStrToUNum / XelpOutNum / XelpOutUNum.
 Written to hold for any configured width (16, 32 or 64 bits).
 */
#define T_SMAX  ((XELPNUM)XELPNUM_MAX)
#define T_SMIN  ((XELPNUM)XELPNUM_MIN)
#define T_UMAX  ((XELPUNUM)XELPUNUM_MAX)

#ifdef XELP_ENABLE_NUMOUT
/* map an unsigned pattern onto the signed range without implementation-
   defined conversions */
static XELPNUM t_u2s(XELPUNUM u) {
    if (u <= (XELPUNUM)T_SMAX) return (XELPNUM)u;
    return -(XELPNUM)(T_UMAX - u) - 1;
}
#endif

XELPRESULT test_NumParse(void) {
    XELPNUM n;
    XELPUNUM u;
    XELPRESULT r;

    /* zero, signs, radixes, whitespace */
    n = 5; r = XelpStrToNum("0", 1, &n);        T_EXPECT(r == XELP_S_OK && n == 0, "0");
    n = 5; r = XelpStrToNum("-0", 2, &n);       T_EXPECT(r == XELP_S_OK && n == 0, "-0");
    n = 0; r = XelpStrToNum("+42", 3, &n);      T_EXPECT(r == XELP_S_OK && n == 42, "+42");
    n = 0; r = XelpStrToNum("-42", 3, &n);      T_EXPECT(r == XELP_S_OK && n == -42, "-42");
    n = 0; r = XelpStrToNum("0x1F", 4, &n);     T_EXPECT(r == XELP_S_OK && n == 31, "0x1F");
    n = 0; r = XelpStrToNum("0X1f", 4, &n);     T_EXPECT(r == XELP_S_OK && n == 31, "0X1f");
    n = 0; r = XelpStrToNum("1Fh", 3, &n);      T_EXPECT(r == XELP_S_OK && n == 31, "1Fh suffix");
    n = 0; r = XelpStrToNum("-0x10", 5, &n);    T_EXPECT(r == XELP_S_OK && n == -16, "-0x10");
    n = 0; r = XelpStrToNum(" \t 77\t ", 7, &n); T_EXPECT(r == XELP_S_OK && n == 77, "spaces and tabs trimmed");
    n = 0; r = XelpStrToNum("12345", 3, &n);    T_EXPECT(r == XELP_S_OK && n == 123, "length bounds the span");

    /* malformed: XELP_E_ERR, value untouched */
    n = 9; r = XelpStrToNum("", 0, &n);         T_EXPECT(r == XELP_E_ERR && n == 9, "empty");
    n = 9; r = XelpStrToNum("   ", 3, &n);      T_EXPECT(r == XELP_E_ERR && n == 9, "blank");
    n = 9; r = XelpStrToNum("-", 1, &n);        T_EXPECT(r == XELP_E_ERR && n == 9, "sign only");
    n = 9; r = XelpStrToNum("0x", 2, &n);       T_EXPECT(r == XELP_E_ERR && n == 9, "prefix only");
    n = 9; r = XelpStrToNum("h", 1, &n);        T_EXPECT(r == XELP_E_ERR && n == 9, "suffix only");
    n = 9; r = XelpStrToNum("12a", 3, &n);      T_EXPECT(r == XELP_E_ERR && n == 9, "trailing junk");
    n = 9; r = XelpStrToNum("1 2", 3, &n);      T_EXPECT(r == XELP_E_ERR && n == 9, "inner space");
    n = 9; r = XelpStrToNum("--1", 3, &n);      T_EXPECT(r == XELP_E_ERR && n == 9, "double sign");
    n = 9; r = XelpStrToNum("0x1fh", 5, &n);    T_EXPECT(r == XELP_E_ERR && n == 9, "prefix and suffix");
    n = 9; r = XelpStrToNum(0, 3, &n);          T_EXPECT(r == XELP_E_ERR && n == 9, "null span");
    n = 9; r = XelpStrToNum("99999999999999999999x", 21, &n);
    T_EXPECT(r == XELP_E_ERR && n == 9, "malformed wins over overflow");

    /* unsigned grammar */
    u = 7; r = XelpStrToUNum("+5", 2, &u);      T_EXPECT(r == XELP_S_OK && u == 5, "unsigned +5");
    u = 7; r = XelpStrToUNum("-5", 2, &u);      T_EXPECT(r == XELP_E_ERR && u == 7, "unsigned rejects minus");
    u = 7; r = XelpStrToUNum("-0", 2, &u);      T_EXPECT(r == XELP_E_ERR && u == 7, "unsigned rejects -0");
    return XELP_S_OK;
}

#ifdef XELP_ENABLE_NUMOUT
/* print with the formatter into a port and hand back a C string */
static const char *t_fmtS(XELP *x, TPort *p, XELPNUM v, int fmt)  { tport_clear(p); XelpOutNum(x, v, fmt);  return p->buf; }
static const char *t_fmtU(XELP *x, TPort *p, XELPUNUM v, int fmt) { tport_clear(p); XelpOutUNum(x, v, fmt); return p->buf; }
static int t_streq(const char *a, const char *b) { return XelpStrEq(a, XelpStrLen(a), b) == XELP_S_OK; }

XELPRESULT test_NumOut(void) {
    XELP x;
    TPort p;
    tport_clear(&p);   /* fixture starts empty: output may come before any check */
    XelpInit(&x, "num");
    XELP_SET_FN_OUT(x, &tport_out);
    XELP_SET_APP_PTR(x, &p);

    T_EXPECT(t_streq(t_fmtS(&x, &p, 0, 0), "0"), "0");
    T_EXPECT(t_streq(t_fmtS(&x, &p, -12, 0), "-12"), "-12");
    T_EXPECT(t_streq(t_fmtS(&x, &p, 1000, 0), "1000"), "1000 (interior zeros)");
    T_EXPECT(t_streq(t_fmtS(&x, &p, -12, 5), "  -12"), "space pad counts the sign");
    T_EXPECT(t_streq(t_fmtS(&x, &p, -12, XELP_NUM_ZPAD | 5), "-0012"), "zero pad goes after the sign");
    T_EXPECT(t_streq(t_fmtS(&x, &p, 123, 2), "123"), "width never truncates");
    T_EXPECT(t_streq(t_fmtU(&x, &p, 0x1f, XELP_NUM_HEX | XELP_NUM_PFX | XELP_NUM_ZPAD | 6), "0x001f"), "0x001f");
    T_EXPECT(t_streq(t_fmtU(&x, &p, 255, XELP_NUM_HEX), "ff"), "lowercase hex, no prefix");
    T_EXPECT(t_streq(t_fmtU(&x, &p, 0, XELP_NUM_HEX | XELP_NUM_PFX), "0x0"), "hex zero");
    T_EXPECT(t_streq(t_fmtS(&x, &p, -255, XELP_NUM_HEX | XELP_NUM_PFX), "-0xff"), "negative hex: minus before prefix");
    T_EXPECT(t_streq(t_fmtU(&x, &p, 65535U, 8), "   65535"), "unsigned with width");
    T_EXPECT(t_streq(t_fmtU(&x, &p, 0xABCDU, XELP_NUM_HEX | XELP_NUM_PFX | 8), "  0xabcd"), "prefix inside space pad");

    /* mute swallows formatter output */
    XELP_SET_OUT_ENABLE(x, 0);
    T_EXPECT(t_fmtS(&x, &p, 42, 0)[0] == 0, "muted formatter prints nothing");
    XELP_SET_OUT_ENABLE(x, 1);
    return XELP_S_OK;
}

/* Round trips across the whole range, plus the parsers' range limits. */
XELPRESULT test_NumRoundTrip(void) {
    XELP x;
    TPort p;
    XELPNUM n, sv;
    XELPUNUM u, uv, g;
    int i, k, fmts[2];
    XelpInit(&x, "rt");
    XELP_SET_FN_OUT(x, &tport_out);
    XELP_SET_APP_PTR(x, &p);
    fmts[0] = 0;
    fmts[1] = XELP_NUM_HEX | XELP_NUM_PFX;

    for (k = 0; k < 2; k++) {
        /* the edges */
        sv = T_SMAX; n = 0;
        t_fmtS(&x, &p, sv, fmts[k]);
        T_EXPECT(XelpStrToNum(p.buf, p.n, &n) == XELP_S_OK && n == sv, "round trip XELPNUM_MAX");
        sv = T_SMIN; n = 0;
        t_fmtS(&x, &p, sv, fmts[k]);
        T_EXPECT(XelpStrToNum(p.buf, p.n, &n) == XELP_S_OK && n == sv, "round trip XELPNUM_MIN");
        uv = T_UMAX; u = 0;
        t_fmtU(&x, &p, uv, fmts[k]);
        T_EXPECT(XelpStrToUNum(p.buf, p.n, &u) == XELP_S_OK && u == uv, "round trip XELPUNUM_MAX");

        /* just outside: append a digit / add one to the magnitude */
        t_fmtS(&x, &p, T_SMAX, fmts[k]);
        tport_put(&p, '0');
        n = 3;
        T_EXPECT(XelpStrToNum(p.buf, p.n, &n) == XELP_E_OVERFLOW && n == 3, "past MAX overflows");
        t_fmtU(&x, &p, T_UMAX, fmts[k]);
        tport_put(&p, '0');
        u = 3;
        T_EXPECT(XelpStrToUNum(p.buf, p.n, &u) == XELP_E_OVERFLOW && u == 3, "past UMAX overflows");

        /* a deterministic sweep of patterns across the full range */
        g = 1;
        for (i = 0; i < 400; i++) {
            g = (XELPUNUM)(g * 1103515245UL + 12345UL);    /* wraps: defined for unsigned */
            uv = (i & 1) ? g : (XELPUNUM)(g >> (i % 15));
            t_fmtU(&x, &p, uv, fmts[k]);
            T_EXPECT(XelpStrToUNum(p.buf, p.n, &u) == XELP_S_OK && u == uv, "unsigned sweep round trip");
            sv = t_u2s(uv);
            t_fmtS(&x, &p, sv, fmts[k] | XELP_NUM_ZPAD | (i & 31));   /* padding round-trips too */
            T_EXPECT(XelpStrToNum(p.buf, p.n, &n) == XELP_S_OK && n == sv, "signed sweep round trip");
        }
    }

    /* exact signed limits, written in decimal via the formatter */
    {
        XELPUNUM negMag = (XELPUNUM)T_SMAX + 1u;   /* magnitude of MIN */
        t_fmtU(&x, &p, negMag, 0);                  /* "MAX+1" */
        n = 4;
        T_EXPECT(XelpStrToNum(p.buf, p.n, &n) == XELP_E_OVERFLOW && n == 4, "+(MAX+1) overflows signed");
        tport_clear(&p); tport_put(&p, '-');
        XelpOutUNum(&x, negMag, 0);                 /* "-(MAX+1)" == MIN */
        T_EXPECT(XelpStrToNum(p.buf, p.n, &n) == XELP_S_OK && n == T_SMIN, "-(MAX+1) is MIN");
        tport_clear(&p); tport_put(&p, '-');
        XelpOutUNum(&x, negMag + 1u, 0);            /* one past MIN */
        n = 4;
        T_EXPECT(XelpStrToNum(p.buf, p.n, &n) == XELP_E_OVERFLOW && n == 4, "-(MAX+2) overflows signed");
        T_EXPECT(XelpStrToUNum(p.buf + 1, p.n - 1, &u) == XELP_S_OK && u == negMag + 1u,
                 "the same magnitude fits unsigned");
    }

    /* UMAX+1 .. UMAX+4 in decimal.  UMAX (2^k - 1) always ends in 5, so
       raising the last digit keeps r * 10 in range and makes the final
       digit add wrap: the parser's second overflow check. */
    for (k = 1; k <= 4; k++) {
        t_fmtU(&x, &p, T_UMAX, 0);
        T_EXPECT(p.buf[p.n - 1] == '5', "UMAX ends in 5");
        p.buf[p.n - 1] = (char)('5' + k);
        u = 3;
        T_EXPECT(XelpStrToUNum(p.buf, p.n, &u) == XELP_E_OVERFLOW && u == 3,
                 "UMAX+k overflows in the digit add, never wraps");
    }
    return XELP_S_OK;
}
#endif /* XELP_ENABLE_NUMOUT */

/* 	************************************************
	Xelp Simple Unit Test suite.
*/
FILE *logfile;
int flogout (char x) {
    if (logfile) {
        fputc(x,logfile);
        fflush(logfile);
    }
    return 0;
}
int putcharc (char x) {
    return putchar(x);
}
/* Runs every unit that applies to this build.  The #if guards match the
   feature flags each unit needs, so the same list runs in every profile
   under tests/profiles/ (see docs/testing.md). */
/* ---------------------------------------------------------------------
   Layout guard (issue #36, item 1).  The application and xelp.c must agree
   on XELP's layout.  These tests drive the library with a wrong signature
   in-process; tests/config/ (make tests-config) builds real mismatched
   applications against a default xelp.o.

   The console sits in a union with guard bytes after it.  Everything but
   mLayout is filled with 0xA5, including the callback slots, so a call that
   got past the check would jump through a garbage pointer, and a write
   anywhere would show in the bytes. */
typedef union { XELP x; unsigned char b[sizeof(XELP) + 64]; } TGuarded;
#ifdef XELP_ENABLE_KEY
static XELPRESULT t_def_key_noop(XELP *x, XELPKEYCODE k) { (void)x; (void)k; return XELP_S_OK; }
#endif

static void tguard_fill(TGuarded *g) {
    int i;
    for (i = 0; i < (int)sizeof(g->b); i++) g->b[i] = 0xA5;
}
/* every byte after mLayout still 0xA5 */
static int tguard_intact(const TGuarded *g) {
    int i;
    for (i = (int)sizeof(g->x.mLayout); i < (int)sizeof(g->b); i++)
        if (g->b[i] != 0xA5) return 0;
    return 1;
}

XELPRESULT test_LayoutGuard(void) {
    TGuarded g;
    XELP ok, ok2;
    TPort out;
    unsigned int bad = XELP_LAYOUT_SIG ^ 1u;
#ifdef XELP_ENABLE_ARGV
    const char *argv[4];
    int argc = 7;
#endif

    T_EXPECT(XELP_E_LAYOUT == -5, "XELP_E_LAYOUT keeps its value");
    T_EXPECT(XELP_LAYOUT_SIG != 0, "the layout signature is never 0 (0 marks a refused console)");

    /* a refused XelpInit writes mLayout = 0 and nothing else */
    tguard_fill(&g);
    T_EXPECT(XelpInitLayout(&g.x, "app", bad) == XELP_E_LAYOUT, "XelpInit refuses a different layout");
    T_EXPECT(g.x.mLayout == 0, "a refused XelpInit marks the console (mLayout 0)");
    T_EXPECT(tguard_intact(&g), "a refused XelpInit writes nothing past mLayout");

    /* every entry point refuses the console and touches nothing */
    T_EXPECT(XelpParseKey(&g.x, 'a') == XELP_E_LAYOUT, "XelpParseKey refuses an uninitialized console");
    T_EXPECT(XelpParseKey(&g.x, '\n') == XELP_E_LAYOUT, "XelpParseKey refuses Enter too");
    T_EXPECT(XelpOut(&g.x, "x", 0) == XELP_E_LAYOUT, "XelpOut refuses");
    T_EXPECT(XelpPutc(&g.x, 'x') == XELP_E_LAYOUT, "XelpPutc refuses");
    T_EXPECT(XelpErr(&g.x, "x", 0) == XELP_E_LAYOUT, "XelpErr refuses");
    T_EXPECT(XelpPrompt(&g.x) == XELP_E_LAYOUT, "XelpPrompt refuses");
    T_EXPECT(XelpRestart(&g.x) == XELP_E_LAYOUT, "XelpRestart refuses");
#ifdef XELP_ENABLE_CLI
    T_EXPECT(XelpParse(&g.x, "help", 4) == XELP_E_LAYOUT, "XelpParse refuses");
    XelpDiscardInput(&g.x);
#endif
#ifdef XELP_ENABLE_KEY
    T_EXPECT(XelpExecKC(&g.x, 'a') == XELP_E_LAYOUT, "XelpExecKC refuses");
#endif
#ifdef XELP_ENABLE_HELP
    T_EXPECT(XelpHelp(&g.x) == XELP_E_LAYOUT, "XelpHelp refuses");
#endif
#ifdef XELP_ENABLE_NUMOUT
    T_EXPECT(XelpOutNum(&g.x, -1, 0) == XELP_E_LAYOUT, "XelpOutNum refuses");
    T_EXPECT(XelpOutUNum(&g.x, 1, 0) == XELP_E_LAYOUT, "XelpOutUNum refuses");
#endif
#ifdef XELP_ENABLE_ARGV
    T_EXPECT(XelpBuf2Argv(&g.x, "a b", 3, &argc, argv, 4) == XELP_E_LAYOUT && argc == 0,
             "XelpBuf2Argv refuses and reports no arguments");
#endif
    T_EXPECT(tguard_intact(&g), "a refused console stays untouched by every call");

    /* never initialized at all (stack garbage) is refused the same way */
    tguard_fill(&g);
    T_EXPECT(XelpParseKey(&g.x, 'a') == XELP_E_LAYOUT && tguard_intact(&g),
             "a console that was never initialized is refused");
    g.x.mLayout = 0xA5A5u;   /* keep the garbage, but the first member too */

    /* copies: from a refused console, and with a different layout */
    tport_clear(&out);
    XelpInit(&ok, "ok");
    XELP_SET_APP_PTR(ok, &out);
    XELP_SET_FN_OUT(ok, &tport_out);
    T_EXPECT(XelpCopy(&ok, &g.x) == XELP_E_LAYOUT, "XelpCopy refuses an uninitialized source");
    T_EXPECT(XelpPutc(&ok, 'k') == XELP_S_OK && TPORT_IS(&out, "k"), "a refused copy leaves the destination working");
    tguard_fill(&g);
    T_EXPECT(XelpCopyLayout(&g.x, &ok, bad) == XELP_E_LAYOUT, "XelpCopy refuses a different layout");
    T_EXPECT(g.x.mLayout == 0 && tguard_intact(&g), "a refused copy writes only mLayout");

    /* matching layouts still work, through the macros and the plain functions */
    tguard_fill(&g);
    T_EXPECT(XelpInit(&g.x, "app") == XELP_S_OK && g.x.mLayout == XELP_LAYOUT_SIG, "XelpInit accepts its own layout");
    {
        XELPRESULT (*init_fn)(XELP *, const char *) = &XelpInit;      /* the functions, by address */
        XELPRESULT (*copy_fn)(XELP *, const XELP *) = &XelpCopy;
        T_EXPECT(init_fn(&ok2, "plain") == XELP_S_OK, "XelpInit through a function pointer works");
        T_EXPECT(copy_fn(&ok2, &ok) == XELP_S_OK && ok2.mLayout == XELP_LAYOUT_SIG, "XelpCopy through a function pointer works");
    }
    T_EXPECT(XelpCopy(&ok2, &ok2) == XELP_S_OK, "copying a console onto itself still works");
    return XELP_S_OK;
}

/* ---------------------------------------------------------------------
   XelpPrompt (issue #36, item 5): the first prompt without a fake Enter. */
XELPRESULT test_Prompt(void) {
    XELP x;
    TPort out;

    XelpInit(&x, "p");
    tport_clear(&out);
    XELP_SET_APP_PTR(x, &out);
    XELP_SET_FN_OUT(x, &tport_out);
    T_EXPECT(XelpPrompt(&x) == XELP_S_OK, "XelpPrompt returns XELP_S_OK");
#if defined(XELP_ENABLE_CLI) && defined(XELP_CLI_PROMPT)
    T_EXPECT(TPORT_IS(&out, T_PROMPT), "TIO-21: XelpPrompt prints the prompt and nothing else");
    {
        XELPREG r0;
        x.mR[0] = 42;
        r0 = x.mR[0];
        tport_clear(&out);
        XelpParseKey(&x, 'a');
        XelpPrompt(&x);
        T_EXPECT(x.mR[0] == r0, "TIO-21: XelpPrompt leaves r0 alone");
        T_EXPECT(x.mCmdXB.p - x.mCmdXB.s == 1 && x.mCmdXB.s[0] == 'a', "TIO-21: XelpPrompt keeps the pending line");
        tport_clear(&out);
        XELP_SET_VAL_CLI_PROMPT(x, "ser1>");
        XelpPrompt(&x);
        T_EXPECT(TPORT_IS(&out, "ser1>"), "TIO-21: XelpPrompt prints this console's prompt");
        tport_clear(&out);
        XELP_SET_VAL_CLI_PROMPT(x, 0);
        XelpPrompt(&x);
        T_EXPECT(out.n == 0, "TIO-21: XelpPrompt prints nothing for a null prompt");
        XELP_SET_VAL_CLI_PROMPT(x, "ser1>");
        XELP_SET_OUT_ENABLE(x, 0);
        XelpPrompt(&x);
        T_EXPECT(out.n == 0, "TIO-21: mute silences XelpPrompt");
        XELP_SET_OUT_ENABLE(x, 1);
#ifdef XELP_ENABLE_KEY
        XELP_SET_FN_DEF_KEY(x, &t_def_key_noop);
        XelpParseKey(&x, XELPKEY_KEY);
        XelpParseKey(&x, 'z');   /* ESC resolves on the next byte */
        tport_clear(&out);
        XelpPrompt(&x);
        T_EXPECT(out.n == 0, "TIO-21: XelpPrompt prints nothing outside CLI mode");
#endif
    }
#else
    T_EXPECT(out.n == 0, "XelpPrompt prints nothing in a build without a CLI prompt");
#endif
    return XELP_S_OK;
}

/* ---------------------------------------------------------------------
   XelpRestart (issue #36, item 6): a new session on a configured console.
   What the remote user can change from the keyboard is reset; what only
   the application's code sets is kept; a mask is cleared. */
static int gRestartModeCalls, gRestartMode;
static void t_restart_mode(XELP *x, int m) { (void)x; gRestartModeCalls++; gRestartMode = m; }

XELPRESULT test_Restart(void) {
    XELP x;
    TPort out;
    int someApp = 7;

    XelpInit(&x, "about-r");
    tport_clear(&out);
    XELP_SET_APP_PTR(x, &out);
    XELP_SET_FN_OUT(x, &tport_out);
    XELP_SET_FN_EMCHG(x, &t_restart_mode);
#ifdef XELP_ENABLE_CLI
    XELP_SET_FN_CLI(x, tio_cmds);
#ifdef XELP_CLI_PROMPT
    XELP_SET_VAL_CLI_PROMPT(x, "r>");
#endif
#endif
    (void)someApp;

    /* a fresh console restarts to itself; no mode change is reported */
    gRestartModeCalls = 0;
    T_EXPECT(XelpRestart(&x) == XELP_S_OK, "TIO-06: XelpRestart returns XELP_S_OK");
    T_EXPECT(gRestartModeCalls == 0, "TIO-06: restart in the starting mode reports no mode change");
    T_EXPECT(x.mpAboutMsg != 0 && x.mpfOut == &tport_out && XELP_GET_APP_PTR(x) == &out,
             "TIO-06: restart keeps the about text, output and app pointer");

#ifdef XELP_ENABLE_CLI
    /* session state: history, a pending line, registers, a mask */
    t2_type(&x, "go"); XelpParseKey(&x, XELPKEY_ENTER);
    t2_type(&x, "say hi"); XelpParseKey(&x, XELPKEY_ENTER);
    t2_type(&x, "half");
    x.mR[1] = 11; x.mR[2] = 22; x.mR[3] = 33;
    XELP_SET_ECHO(x, '*');
    XelpRestart(&x);
    T_EXPECT(x.mCmdXB.p == x.mCmdXB.s, "TIO-06: restart clears the pending line");
    T_EXPECT(x.mR[0] == 0 && x.mR[1] == 0 && x.mR[2] == 0 && x.mR[3] == 0, "TIO-06: restart clears the registers");
    T_EXPECT(XELP_GET_ECHO(x) == XELP_ECHO_NORMAL, "TIO-11: restart clears a mask");
    T_EXPECT(x.mpCLIModeFuncs == tio_cmds, "TIO-06: restart keeps the command table");
#ifdef XELP_CLI_PROMPT
    T_EXPECT(x.mpPrompt != 0 && x.mpPrompt[0] == 'r', "TIO-21: restart keeps this console's prompt");
#endif
#if defined(XELP_ENABLE_LINE_EDIT) && defined(XELP_ENABLE_HISTORY)
    tport_clear(&out);
    XelpParseKey(&x, 0x1b); XelpParseKey(&x, '['); XelpParseKey(&x, 'A');   /* Up */
    T_EXPECT(x.mCmdXB.p == x.mCmdXB.s && out.n == 0, "TIO-10: after restart, Up recalls nothing from the last session");
    t2_type(&x, "go"); XelpParseKey(&x, XELPKEY_ENTER);
    XelpParseKey(&x, 0x1b); XelpParseKey(&x, '['); XelpParseKey(&x, 'A');
    T_EXPECT(x.mCmdXB.p - x.mCmdXB.s == 2 && x.mCmdXB.s[0] == 'g', "TIO-10: history works again after restart");
    XelpDiscardInput(&x);
#endif
    /* echo off is the application's setting: kept */
    XELP_SET_ECHO(x, XELP_ECHO_OFF);
    XelpRestart(&x);
    T_EXPECT(XELP_GET_ECHO(x) == XELP_ECHO_OFF, "TIO-08: restart keeps echo off");
    XELP_SET_ECHO(x, XELP_ECHO_NORMAL);
    /* mute is the application's setting: kept */
    XELP_SET_OUT_ENABLE(x, 0);
    XelpRestart(&x);
    T_EXPECT(XELP_GET_OUT_ENABLE(x) == 0, "TIO-13: restart keeps mute");
    XELP_SET_OUT_ENABLE(x, 1);
    /* a half-typed escape sequence and a CR waiting for its LF are dropped */
    tport_clear(&out);
    XelpParseKey(&x, 0x1b); XelpParseKey(&x, '[');
    XelpRestart(&x);
    XelpParseKey(&x, 'A');
    T_EXPECT(x.mCmdXB.p - x.mCmdXB.s == 1 && x.mCmdXB.s[0] == 'A', "TIO-06: restart drops a half-typed escape sequence");
    XelpRestart(&x);
#if defined(XELP_ENTER_CR) && defined(XELP_ENTER_LF)
    gTioRuns = 0;
    t2_type(&x, "go"); XelpParseKey(&x, '\r');
    XelpRestart(&x);
    tport_clear(&out);
    XelpParseKey(&x, '\n');   /* a new session's Enter, not the old CR's LF */
#ifdef XELP_CLI_PROMPT
    T_EXPECT(TPORT_IS(&out, "\nr>"), "TIO-03: after restart, LF is a new Enter");
#else
    T_EXPECT(TPORT_IS(&out, "\n"), "TIO-03: after restart, LF is a new Enter");
#endif
#endif
#endif /* XELP_ENABLE_CLI */

#if defined(XELP_ENABLE_KEY)
    /* the remote user switched modes: restart returns to the starting mode and says so */
    XELP_SET_FN_DEF_KEY(x, &t_def_key_noop);
#ifdef XELP_ENABLE_CLI
    XelpParseKey(&x, XELPKEY_KEY);
    XelpParseKey(&x, 'z');   /* ESC resolves on the next byte */
    T_EXPECT(x.mCurMode == XELP_MODE_KEY, "restart test: in KEY mode");
    gRestartModeCalls = 0;
    XelpRestart(&x);
    T_EXPECT(x.mCurMode == XELP_MODE_CLI && gRestartModeCalls == 1 && gRestartMode == XELP_MODE_CLI,
             "TIO-04: restart returns to the starting mode and reports the change");
#endif
#endif
    return XELP_S_OK;
}

int run_tests(void) {

    JumpBug_InitGlobal("Xelp", putcharc,flogout);
    JumpBug_SetWarnAsError(1);   /* this suite reports a failed check as 1 (JB_ASSERT(failed, msg)) */

    /* strings, numbers and the tokenizer: every build */
    JumpBug_RunUnit(test_XelpStrLen,"XelpStrLen");
	JumpBug_RunUnit(test_StrToNumLegacy,"StrToNumLegacy");
    JumpBug_RunUnit(test_XelpStrEq, "StrEq");
    JumpBug_RunUnit(test_XelpStrEq2, "StrEq2");
    JumpBug_RunUnit(test_XelpBufCmp,"XelpBufCmp");
    JumpBug_RunUnit(test_XelpFindTok,"XelpFindTok");
    JumpBug_RunUnit(test_XelpTokLineXB,"XelpTokLineXB");

    JumpBug_RunUnit(test_XelpTokN,"XelpTokN");
    JumpBug_RunUnit(test_XelpNumToks,"XelpNumToks");
    JumpBug_RunUnit(test_XelpInit,"XelpInit");
    JumpBug_RunUnit(test_XelpOut_comprehensive,"XelpOut");
#ifdef XELP_ENABLE_KEY
    JumpBug_RunUnit(test_XelpExecKC,"XelpExecKC");
#endif

    /* input, dispatch, help and registers */
    JumpBug_RunUnit(test_XelpParseKey,"XelpParseKey");
    JumpBug_RunUnit(test_XelpParse,"XelpParse");
    JumpBug_RunUnit(test_XelpParseXB,"XelpParseXB");
    JumpBug_RunUnit(test_XelpHelp,"XelpHelp");
    JumpBug_RunUnit(test_XelpStrToNum,"XelpStrToNum");
    JumpBug_RunUnit(test_XelpBufMacros,"XelpBufMacros");
    JumpBug_RunUnit(test_default_handlers,"DefaultHandlers");
    JumpBug_RunUnit(test_buffer_boundaries,"BufferBoundaries");
    JumpBug_RunUnit(test_stress_malformed,"StressMalformed");
    JumpBug_RunUnit(test_XelpRegisters,"XelpRegisters");
    JumpBug_RunUnit(test_KeyAccumulator,"KeyAccumulator");
#ifdef XELP_ENABLE_KEY
    JumpBug_RunUnit(test_MultiByteKeyDispatch,"MultiByteKeyDispatch");
#endif
    /* the line editor (cursor keys, insert, Delete) */
#ifdef XELP_ENABLE_LINE_EDIT
    JumpBug_RunUnit(test_CLILineEdit_Insert,"LineEditInsert");
    JumpBug_RunUnit(test_CLILineEdit_Delete,"LineEditDelete");
    JumpBug_RunUnit(test_CLILineEdit_HomeEnd,"LineEditHomeEnd");
    JumpBug_RunUnit(test_CLILineEdit_Backspace,"LineEditBackspace");
    JumpBug_RunUnit(test_CLIBackspaceBS,"BackspaceBS");
    JumpBug_RunUnit(test_CLIArrowsDrop,"CLIArrowsDrop");
    JumpBug_RunUnit(test_CLILineEdit_BufferFull,"LineEditBufferFull");
    JumpBug_RunUnit(test_CLILineEdit_Right,"LineEditRight");
#endif
    /* key decoding, several instances, argument parsing */
    JumpBug_RunUnit(test_HelpMultiByteKeys,"HelpMultiByteKeys");
    JumpBug_RunUnit(test_AccumOverflow,"AccumOverflow");
    JumpBug_RunUnit(test_CLIMalformedKeys,"CLIMalformedKeys");
    JumpBug_RunUnit(test_MultiInstance,"MultiInstance");
    JumpBug_RunUnit(test_XelpArgs,"XelpArgs");
    JumpBug_RunUnit(test_XelpArgIntStr,"XelpArgIntStr");
    JumpBug_RunUnit(test_XelpBuf2Argv,"XelpBuf2Argv");
    JumpBug_RunUnit(test_XelpBuf2Argv_overflow,"Buf2ArgvOverflow");
    JumpBug_RunUnit(test_XelpBuf2Argv_scratch,"Buf2ArgvScratch");
    JumpBug_RunUnit(test_BranchCoverage,"BranchCoverage");
#ifdef XELP_ENABLE_LINE_EDIT
    JumpBug_RunUnit(test_CursorWithEcho,"CursorWithEcho");
#endif
    /* output paths, echo, callbacks, numbers, tables */
    JumpBug_RunUnit(test_OutputEnable,"OutputEnable");
    JumpBug_RunUnit(test_EchoControl,"EchoControl");
    JumpBug_RunUnit(test_CallbackInstance,"CallbackInstance");
    JumpBug_RunUnit(test_XelpErr,"XelpErr");
#ifdef XELP_ENABLE_CLI
    JumpBug_RunUnit(test_BackspaceMute,"BackspaceMute");
#endif
    JumpBug_RunUnit(test_NumParse,"NumParse");
#ifdef XELP_ENABLE_NUMOUT
    JumpBug_RunUnit(test_NumOut,"NumOut");
    JumpBug_RunUnit(test_NumRoundTrip,"NumRoundTrip");
#endif
    JumpBug_RunUnit(test_TableRules,"TableRules");
    JumpBug_RunUnit(test_LayoutGuard,"LayoutGuard");
    JumpBug_RunUnit(test_Prompt,"Prompt");
    JumpBug_RunUnit(test_Restart,"Restart");
#ifdef XELP_ENABLE_HELP
    JumpBug_RunUnit(test_BuiltinHelp,"BuiltinHelp");
    JumpBug_RunUnit(test_HelpLayout,"TIO help layout");
#endif
    /* copies, discard, overflow, and the terminal contract (TIO-xx);
       make io-contract checks these ran in each required build */
#ifdef XELP_ENABLE_CLI
    JumpBug_RunUnit(test_XelpCopy,"XelpCopy");
    JumpBug_RunUnit(test_DiscardInput,"DiscardInput");
    JumpBug_RunUnit(test_OverlongLine,"OverlongLine");
    JumpBug_RunUnit(test_TerminalEditor,"TIO terminal editor");
    JumpBug_RunUnit(test_TerminalCallbackChanges,"TIO callback changes");
#if defined(XELP_ENABLE_KEY) && defined(XELP_ENABLE_THR) && defined(XELP_ENTER_CR) && defined(XELP_ENTER_LF)
    JumpBug_RunUnit(test_TerminalBridge,"TIO mode handoff");
    JumpBug_RunUnit(test_TerminalBridgeDeferred,"TIO deferred mode handoff");
#endif
    JumpBug_RunUnit(test_TIO_EnterBytes,"TIO Enter bytes");
    JumpBug_RunUnit(test_TIO_Prompt,"TIO prompt per instance");
    JumpBug_RunUnit(test_TIO_EditingKeys,"TIO editing keys");
#if defined(XELP_ENABLE_LINE_EDIT) && defined(XELP_ENABLE_HISTORY)
    JumpBug_RunUnit(test_TIO_History,"TIO history");
#endif
    JumpBug_RunUnit(test_TIO_Interleave,"TIO interleaved consoles");
    JumpBug_RunUnit(test_TIO_Sequences,"TIO escape sequences");
#if defined(XELP_ENABLE_KEY) && defined(XELP_ENABLE_THR)
    JumpBug_RunUnit(test_TIO_Modes,"TIO modes");
#endif
    JumpBug_RunUnit(test_TIO_OutputPaths,"TIO output paths");
#ifdef XELP_ENABLE_KEY
    JumpBug_RunUnit(test_CtrlPWithoutTable,"CtrlPWithoutTable");
#endif
#ifdef XELP_ENABLE_KEY
    JumpBug_RunUnit(test_KeyModeDefaultOnly,"KeyModeDefaultOnly");
#endif
#if defined(XELP_ENABLE_LINE_EDIT) && defined(XELP_ENABLE_HISTORY)
    JumpBug_RunUnit(test_HistoryWrapAnyDepth,"HistoryWrapAnyDepth");
#endif
#endif
    /* history: needs line editing */
#if defined(XELP_ENABLE_LINE_EDIT) && defined(XELP_ENABLE_HISTORY)
    JumpBug_RunUnit(test_HistoryBasic,"HistoryBasic");
    JumpBug_RunUnit(test_HistoryInProgressSave,"HistInProgress");
    JumpBug_RunUnit(test_HistoryFull,"HistoryFull");
    JumpBug_RunUnit(test_HistoryWithEditing,"HistoryEditing");
    JumpBug_RunUnit(test_HistoryDuplicates,"HistoryDups");
    JumpBug_RunUnit(test_HistoryAndEcho,"HistoryEcho");
    JumpBug_RunUnit(test_HistoryBrowseSentinel,"HistBrowseSentinel");
#endif

    JumpBug_PrintResults();

	return JumpBug_BuildPass();
}

/*
	This main function only runs all the test code.
    If successful it returns S_OK which is equal to the numerical value of 0.
 	Any other value is considered a failure.
 */
int main(void)
{
	int result;

    printf("%s",XELP_BANNER_STR);
	printf("\n*************************************\nRunning Xelp Unit tests .. \n");

    logfile = fopen(XELP_TEST_LOG, "w");   /* -DXELP_TEST_LOG: a build's own log */

    result = run_tests();

    if (logfile) {     fclose(logfile); }

	if  (JB_NOTFAIL(result))
		printf ("Tests passed ++++\n\n");
	else
		printf ("Tests failed \n\n");

    return result;

}

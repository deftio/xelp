/*********************************************************************************
  SPDX-License-Identifier: BSD-2-Clause
 
  @jumpbug_unit_test_fw.c - simple test file unit test framework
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

#include "jumpbug_unit_test_fw.h"

/***************************************
 Global instance of unit test statistics
*/
JB_UnitTestData gTestData;

/* global emits */
#define OUTS(s) {JumpBug_OutS(gTestData.mpfPutChar,s,-1);}
#define OUTN(n) {JumpBug_OutN(gTestData.mpfPutChar,n);}

/**************************************
 * Helper fns
 */
int JumpBug_StrLen (const char* c) {
    int l=0;
    while (*c++ != 0) { l++; }
    return l;
}

/***************************************
 JumpBug_OutS write out a string.
 @param f  function pointer to char out function
 @param s  char buffer
 @max      max len of char buffer

 if (max == -1) treat as null terminated string only.

 */
int JumpBug_OutS( int (*f)(char), const char *s, int max) {
    if (f && s && (*s) ) {
        max = max < 0 ? JumpBug_StrLen(s) : max;
        while ((max--) && (*s != 0)){
            f(*s++);
        }
        return JB_PASS;
    }
    return JB_FAIL;
}
/*****************************************
 * JumpBug_OutSQ
 * Emits a YAML double-quoted string.  " and \ are escaped, newline, tab and
 * CR use their YAML escapes, and any other control byte (and DEL) is written
 * as \xNN, so the log is always valid YAML.  Bytes above 0x7f pass through
 * unchanged (UTF-8 text in messages stays readable).  A null or empty
 * string is written as "".
 */
int JumpBug_OutSQ( int (*f)(char), const char *s, int max) {
    static const char hex[] = "0123456789abcdef";
    unsigned char c;
    if (!f)
        return JB_FAIL;
    f('"');
    if (s) {
        max = max < 0 ? JumpBug_StrLen(s) : max;
        while ((max--) && (*s != 0)){
            c = (unsigned char)*s++;
            if ((c == '"') || (c == '\\')) { f('\\'); f((char)c); }
            else if (c == '\n') { f('\\'); f('n'); }
            else if (c == '\t') { f('\\'); f('t'); }
            else if (c == '\r') { f('\\'); f('r'); }
            else if ((c < 0x20) || (c == 0x7f)) {
                f('\\'); f('x'); f(hex[c >> 4]); f(hex[c & 0xf]);
            }
            else f((char)c);
        }
    }
    f('"');
    return JB_PASS;
}
/***************************************
 JumpBug_OutNd write out a decimal integer, right-aligned in pad columns
  equivalent to %*d in the printf family, e.g. (12, 4) ==> "  12".
  Works for every int, including INT_MIN, without overflow.
 */
int JumpBug_OutNd( int (*f)(char), int n, int pad ){
    char d[24];
    int k = 0, neg = (n < 0);
    unsigned long m = neg ? (0UL - (unsigned long)n) : (unsigned long)n;
    if (!f)
        return JB_FAIL;
    do { d[k++] = (char)('0' + (int)(m % 10UL)); m /= 10UL; } while (m);
    pad -= k + neg;
    while (pad-- > 0) f(' ');
    if (neg) f('-');
    while (k) f(d[--k]);
    return JB_PASS;
}
/***************************************
 JumpBug_OutN write out a decimal integer
 */
int JumpBug_OutN( int (*f)(char), int n ){
    return JumpBug_OutNd(f, n, 0);
}
/***************************************
 JumpBug_OutH write out a integer as hex
 */

int JumpBug_OutH( int (*f)(char), int n ){
    int d,x = ((sizeof(int))<<1)-1;
    if (f) {
        f('0');
        f('x');
        do  {
            d = (int)(((unsigned int)n >> (x<<2))&0xf);
            d = (d > 9) ? (d-0xa + 'a') : (d + '0');
            f((char)d);
        }while (x--);
        return JB_PASS;
    }
    return JB_FAIL;
}
/***************************************
 Logging support functions (YAML)
 */
#ifdef JUMPBUG_LOGGING_SUPPORT

static void JumpBug_YAML_Indent(int (*f)(char), int indent) {
    indent <<= 2;
    while (indent--)
        f(JUMPBUG_YAML_INDENT);
}

/***************************************
 emit YAML comment
 eg: #myComment
 */
int JumpBug_YAML_Cmt(int (*f)(char), const char *comment){            /* YAML comment and \n e.g.'#my comment \n'    */
    if (!f)
        return JB_FAIL;
    f('#');
    JumpBug_OutS(f,comment,-1);
    f('\n');
    return JB_PASS;
}
/***************************************
 emit YAML block begin
 eg: myBlock:
 */
int JumpBug_YAML_Block(int (*f)(char), const char *string, int indent){ /* YAML block begin e.g.   '  myblock:\n'      */
    if (!f)
        return JB_FAIL;
    JumpBug_YAML_Indent(f, indent);
    JumpBug_OutS(f,string,-1);
    f(':');
    f('\n');
    return JB_PASS;
}
int JumpBug_YAML_BlockN(int (*f)(char), const char *string, int n, int indent){ /* YAML block begin e.g. '  unit7:\n' */
    if (!f)
        return JB_FAIL;
    JumpBug_YAML_Indent(f, indent);
    JumpBug_OutS(f,string,-1);
    JumpBug_OutN(f,n);
    f(':');
    f('\n');
    return JB_PASS;
}
int JumpBug_YAML_SS(int (*f)(char), const char *key, const char *val, int indent){ /* YAML key: "value"\n          */
    if (!f)
        return JB_FAIL;
    JumpBug_YAML_Indent(f, indent);
    JumpBug_OutS(f,key,-1);
    f(':');f(' ');
    JumpBug_OutSQ(f,val,-1);
    f('\n');
    return JB_PASS;
}
int JumpBug_YAML_SN(int (*f)(char), const char *key, int val, int indent){        /* YAML key: 123\n             */
    if (!f)
        return JB_FAIL;
    JumpBug_YAML_Indent(f, indent);
    JumpBug_OutS(f,key,-1);
    f(':');f(' ');
    JumpBug_OutN(f,val);
    f('\n');
    return JB_PASS;
}
#endif

/***************************************
 * print a failed or warned test case to the console, with its location:
 *   FAIL tests/foo.c:123: case 4: message
 */
static int JumpBug_CaseMsg (const char *kind, const char *msg, int n, const char *fname, int lineno) {
    OUTS(kind);
    OUTS(" ");
    if (fname && *fname) {
        OUTS(fname);
        if (lineno >= 0) { OUTS(":"); OUTN(lineno); }
        OUTS(": ");
    }
    OUTS("case ");
    OUTN(n);
    OUTS(": ");
    OUTS(msg);
    OUTS("\n");
    return JB_PASS;
}
/***************************************
 *  initialize stats for global ctr
 */
int JumpBug_InitGlobal(const char *moduleName, int (*f)(char), int (*flog)(char)) {
    return JumpBug_InitStats(&gTestData, moduleName, f, flog);
}
/***************************************
 * init stats data structure, set up serialized output function ptrs
*/
int JumpBug_InitStats(JB_UnitTestData *x, const char *moduleName, int (*f)(char), int (*flog)(char))
{
    int i   = sizeof(JB_UnitTestData);
    char *p = (char *) x;

    if (x) {
        while (i--)
            *p++=0;

        x->mModuleName   = moduleName;   /* global test suite name     */
        x->mpfPutChar    = f;            /* console output fn          */
#ifdef JUMPBUG_LOGGING_SUPPORT
        x->mpfPutCharLog = flog;         /* log output fn, OK if NULL  */

        if (x->mpfPutCharLog) {
            JumpBug_YAML_Cmt(x->mpfPutCharLog,"JumpBug YAML File output begin");
            JumpBug_YAML_Block(x->mpfPutCharLog ,"GlobalTestParameters",1);
            JumpBug_YAML_SN(x->mpfPutCharLog,"JumpBugFrameworkVersion",JUMPBUG_VERSION,2);
            JumpBug_YAML_SS(x->mpfPutCharLog,"TestModuleName",moduleName,2);
        }
#else
        (void)flog;
#endif
        return JB_PASS;
    }
    return JB_FAIL;
}

/***************************************
 * Treat warnings (positive results) as failures.  A warned case is counted
 * as failed, a unit with a warning or with no cases fails, and the build
 * fails.  Off by default, as in earlier JumpBug versions.
 */
int JumpBug_SetWarnAsError(int on) {
    gTestData.warnAsError = on ? 1 : 0;
    return JB_PASS;
}

/* is this result a failure under the current settings? */
int JumpBug_Failed(int result) {
    return (result < 0) || ((result > 0) && gTestData.warnAsError);
}

/***************************************
 * reset the per-unit counters before each unit
*/
int JumpBug_InitUnit(void) {
    gTestData.curCases=0;
    gTestData.curCasesPassed=0;
    gTestData.curCasesPassedWarn=0;
    gTestData.totalUnitsTested++;

    return JB_PASS;
}

/***************************************
 * run one unit.  The unit fails if it returns a failing result or if any of
 * its cases failed; with warnings as errors, also if it warned or ran no
 * cases.
*/
int JumpBug_RunUnit( int (*f)(void), const char *unitName) {
    int result, failed;

#ifdef JUMPBUG_LOGGING_SUPPORT
    JumpBug_YAML_BlockN (gTestData.mpfPutCharLog,"Unit",gTestData.totalUnitsTested,1);
    JumpBug_YAML_SS(gTestData.mpfPutCharLog,"UnitName",unitName,2);
#endif
    JumpBug_InitUnit();
    result = f();
    failed = JumpBug_Failed(result) || (gTestData.curCasesPassed < gTestData.curCases);

    if (gTestData.curCases < 1) {   /* unit was run but no tests were encountered */
        OUTS("Warning ==> Unit: ");
        OUTS(unitName);
        OUTS(" no test cases run\n");
        if (gTestData.warnAsError) failed = 1;
    }
    if (!failed) {
        gTestData.totalUnitsPassed++;
        if ((result != JB_PASS) || (gTestData.curCases < 1) || (gTestData.curCasesPassedWarn > 0)) {
            gTestData.totalUnitsPassedWarn++;
        }
    }
    else {
        OUTS("Failed Unit Test: ");
        OUTS(unitName);
        OUTS("\n");
#ifdef JUMPBUG_LOGGING_SUPPORT
        JumpBug_YAML_SS (gTestData.mpfPutCharLog,"UNIT_FAIL","true",2);
#endif
    }
#ifdef JUMPBUG_LOGGING_SUPPORT
    JumpBug_YAML_SN(gTestData.mpfPutCharLog,"TotalTestsRun",gTestData.curCases,2);
    JumpBug_YAML_SN(gTestData.mpfPutCharLog,"TotalTestsPassed",gTestData.curCasesPassed,2);
    JumpBug_YAML_SN(gTestData.mpfPutCharLog,"TotalTestsPassedwithWarnings",gTestData.curCasesPassedWarn,2);
    JumpBug_YAML_SN(gTestData.mpfPutCharLog,"TotalTestsFailed",gTestData.curCases-gTestData.curCasesPassed,2);
#endif

    return failed ? JB_FAIL : result;
}

/***************************************
 * log test result (delegates to JumpBug_LogTestF)
*/
int JumpBug_LogTest (int result, const char *msg) {
    return JumpBug_LogTestF(result, msg, (const char*)0, -1);
}
/***************************************
    JumpBug_LogTestF
    log one test case: 0 passes, a positive result passes with a warning (a
    failure with warnings as errors), a negative result fails.  Warnings and
    failures are printed on the console with file and line.  The log records
    one result per case: PASS, PASSWARN or FAIL, and the result code.
    Returns result unchanged.
*/
int JumpBug_LogTestF(int result, const char *msg, const char *fname, int lineno ) {
    int n;
#ifdef JUMPBUG_LOGGING_SUPPORT
    JumpBug_YAML_BlockN (gTestData.mpfPutCharLog,"TestCase",gTestData.curCases,2);
#endif
    gTestData.totalCases++; /* global individual test cases count */
    gTestData.curCases++;   /* this unit's count                  */
    n = gTestData.curCases;
#ifdef JUMPBUG_LOGGING_SUPPORT
    JumpBug_YAML_SS (gTestData.mpfPutCharLog,"testName",msg,3);
    if ((fname == 0) || (*fname == 0))
        JumpBug_YAML_SS (gTestData.mpfPutCharLog,"testFileLocation","null",3);
    else
        JumpBug_YAML_SS (gTestData.mpfPutCharLog,"testFileLocation",fname,3);
    JumpBug_YAML_SN (gTestData.mpfPutCharLog,"testLineNo",lineno,3);
    JumpBug_YAML_SN (gTestData.mpfPutCharLog,"resultCode",result,3);
#endif
    if (!JumpBug_Failed(result)) {
        gTestData.totalPassed++;
        gTestData.curCasesPassed++;
        if (result != JB_PASS) {
            gTestData.totalPassedWarn++;
            gTestData.curCasesPassedWarn++;
            JumpBug_CaseMsg("WARN", msg, n, fname, lineno);
        }
#ifdef JUMPBUG_LOGGING_SUPPORT
        JumpBug_YAML_SS (gTestData.mpfPutCharLog,"result",(result != JB_PASS) ? "PASSWARN" : "PASS",3);
#endif
    }
    else {
#ifdef JUMPBUG_LOGGING_SUPPORT
        JumpBug_YAML_SS (gTestData.mpfPutCharLog,"result","FAIL",3);
#endif
        JumpBug_CaseMsg((result > 0) ? "FAIL (warning as error)" : "FAIL", msg, n, fname, lineno);
    }
    return result;
}
/***************************************
 * log a positive-sense check: ok passes, !ok fails
*/
int JumpBug_Expect(int ok, const char *msg, const char *fname, int lineno) {
    return JumpBug_LogTestF(ok ? JB_PASS : JB_FAIL, msg, fname, lineno);
}
/***************************************
 * log equality test -- delegates to LogTestF, prints values on failure
*/
int JumpBug_LogTestEq(int actual, int expected, const char *msg, const char *fname, int lineno) {
    int result = (actual == expected) ? JB_PASS : JB_FAIL;
    result = JumpBug_LogTestF(result, msg, fname, lineno);
    if (result < 0) {
        OUTS("  expected: ");
        OUTN(expected);
        OUTS(", actual: ");
        OUTN(actual);
        OUTS("\n");
    }
    return result;
}
/***************************************
 * Test whether the build passed: at least one case ran, every case and
 * every unit passed (warnings count as failures when warnings are errors).
*/
int JumpBug_BuildPass(void) {
    int r = JB_FAIL;
    int x = 2;
#ifdef JUMPBUG_LOGGING_SUPPORT
    if (gTestData.mpfPutCharLog) {
        JumpBug_YAML_Block(gTestData.mpfPutCharLog ,"ModuleTestResults",x-1);

        JumpBug_YAML_SN(gTestData.mpfPutCharLog,"TotalUnitsRun",gTestData.totalUnitsTested,x);
        JumpBug_YAML_SN(gTestData.mpfPutCharLog,"TotalUnitsPassed",gTestData.totalUnitsPassed,x);
        JumpBug_YAML_SN(gTestData.mpfPutCharLog,"TotalUnitsPassedwithWarnings",gTestData.totalUnitsPassedWarn,x);
        JumpBug_YAML_SN(gTestData.mpfPutCharLog,"TotalUnitsFailed",gTestData.totalUnitsTested-gTestData.totalUnitsPassed,x);

        JumpBug_YAML_SN(gTestData.mpfPutCharLog,"TotalTestCasesRun",gTestData.totalCases,x);
        JumpBug_YAML_SN(gTestData.mpfPutCharLog,"TotalTestCasesPassed",gTestData.totalPassed ,x);
        JumpBug_YAML_SN(gTestData.mpfPutCharLog,"TotalTestCasesPassedwithWarnings",gTestData.totalPassedWarn,x);
        JumpBug_YAML_SN(gTestData.mpfPutCharLog,"TotalTestCasesFailed",gTestData.totalCases-gTestData.totalPassed,x);
        JumpBug_YAML_SN(gTestData.mpfPutCharLog,"WarningsAreErrors",gTestData.warnAsError,x);
    }
#endif
    if ((gTestData.totalCases > 0)
            && (gTestData.totalCases == gTestData.totalPassed)
            && (gTestData.totalUnitsPassed == gTestData.totalUnitsTested)) {
        r = JB_PASS;
    }
    if (gTestData.totalCases == 0) {
        OUTS("No test cases ran: build fails\n");
    }

    return r;
}
/***************************************
 * print the final counts
*/
int JumpBug_PrintResults(void) {
    OUTS("\n");
    OUTS("Test Cases Run\n");
    OUTS("Total Units Passed ")
    OUTN(gTestData.totalUnitsPassed);
    OUTS(" of ");
    OUTN(gTestData.totalUnitsTested);
    OUTS(" with (");
    OUTN(gTestData.totalUnitsPassedWarn);
    OUTS(") warnings.\n");
    OUTS("Total Cases Passed ");
    OUTN(gTestData.totalPassed);
    OUTS(" of ");
    OUTN(gTestData.totalCases);
    OUTS(" with (");
    OUTN(gTestData.totalPassedWarn);
    OUTS(") warnings");
    if (gTestData.warnAsError) OUTS(" (warnings are errors)");
    OUTS("\n\n");

    return JB_PASS;
}

/* end of jumpbug_unit_test_fw.c */

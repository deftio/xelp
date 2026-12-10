#!/usr/bin/env python
from __future__ import print_function #just for parenthesis wrapping in python 2

"""
Python based parser state machine generator for xelp

Kona F Pance  <kona (at) deftio (dot) com>

history:
	replaces original C hand coded version.  manu originally wanted it in C but python is just easier.  -kfp

	note these are not general purpose state-machines but specifically designed to work the the compact state
	machine parser in xelp.c

"""
import argparse

"""
Simple parser state machine has these params per state:
[current_state] [action-char] [action-flags] [ next-state]

notes:
	the current-state is not stored.  It is addressed via the companion jump table. 
	this saves storing redundant state info and improves run-time perf by not checking each state.

	each state *MUST* have a default catch-all or the run-time parser loop *WILL* hang.  This is
	accomplished by having an action-char of 0 or '\0'

	execFlags, parserStates are emitted as #defines in C.

"""   

gLineTokStateMachine = { 
	"execFlags" : [
		["_EF_TS" ,	"(0x01)", "set token 0 start (1st token from buf start)"],
		["_EF_TE" ,	"(0x02)", "set token 0 end"                             ],  
		["_EF_LE" ,	"(0x04)", "set line end"                                ],
	],
	"parserStates" : [	 # list of state-names.  must be in desired order. ["state-name","C comment"]
		["_PS_SEEK", "seek next token0"					  ],
		["_PS_ESCA", "esc sequence"    					  ],
		["_PS_TOK0", "token0 (the command / operator)"    ],
		["_PS_CMNT", "single-line comment"				  ],
		["_PS_SEOL", "seek end-of-line"					  ],
		["_PS_QUOT", "quoted string"					  ],
		["_PS_QESC", "quoted esc char"					  ],
		["_PS_QEND", "quoted end"				          ],
		["_PS_PREV", "use previous state (spec case)"	  ],
		["_PS_EOS ", "end of table.  actually never used" ]  #this should be last.
	],
	"transTableName" : "gPSMStates",	
	"transTable" : [	 
		# state     ,  char         , exec             , next_state, C comment                                      
		["_PS_SEEK" ," "  			,                 0, "_PS_SEEK", "space is token separator"                     ],
		["_PS_SEEK" ,"\\t"          ,                 0, "_PS_SEEK", "tab is also token sep"                        ],
		["_PS_SEEK" ,"\\n"          ,                 0, "_PS_SEEK", "newline is token sep"                         ],
		["_PS_SEEK" ,";"            ,                 0, "_PS_SEEK", "; with no token started, nothing to end" ],
		["_PS_SEEK" ,"XELP_CLI_ESC"  ,                0, "_PS_ESCA", "enter CLI escape mode"                        ],
		["_PS_SEEK" ,"#"            ,                 0, "_PS_CMNT", "enter single line comment"                    ],
		["_PS_SEEK" ,"\\\""         ,"_EF_TS"	       , "_PS_QUOT", "enter quoted string token"				    ],
		["_PS_SEEK" ,0			    ,"_EF_TS"	       , "_PS_TOK0", "anything else starts the token"                       ],
		["_PS_ESCA" ,0              ,                 0, "_PS_PREV", "any char returns to the previous state"  ],
		["_PS_TOK0" ," "			,"_EF_TE"		   , "_PS_SEOL", "end of 1st token"	 							],
		["_PS_TOK0" ,"\\t"			,"_EF_TE"		   , "_PS_SEOL", "end of 1st token"	 							],
		["_PS_TOK0" ,"#"			,"_EF_TE | _EF_LE" , "_PS_CMNT", "comment ends the token and the line" ],
		["_PS_TOK0" ,";"			,"_EF_TE | _EF_LE" , "_PS_SEEK", "terminator ends the token and the line"           ],
		["_PS_TOK0" ,"\\n"			,"_EF_TE | _EF_LE" , "_PS_SEEK", "newline ends the token and the line"						],
		["_PS_TOK0" ,0				,				  0, "_PS_TOK0", "keep adding to token"							],
		["_PS_CMNT" ,"\\n"			,				  0, "_PS_SEEK", "end of line terminates comment"				],
		["_PS_CMNT" ,0				,				  0, "_PS_CMNT", "keep eating chars until eol reached"			],
		["_PS_SEOL" ,";"  			,"_EF_LE"          , "_PS_SEEK", "end of statement reached"						],
		["_PS_SEOL" ,"\\n" 			,"_EF_LE"          , "_PS_SEEK", "end of line reached"							],
		["_PS_SEOL" ,"#" 			,"_EF_LE"          , "_PS_CMNT", "comment start"								],
		["_PS_SEOL" ,"XELP_CLI_ESC" 	,			  0, "_PS_ESCA", "esc char -- skip next char"					],
		["_PS_SEOL" ,"\\\"" 		,				  0, "_PS_QUOT", "enter quoted str (own escape and exit states)"],
		["_PS_SEOL" ,0 				,				  0, "_PS_SEOL", "keep seeking EOL"								],
		["_PS_QUOT" ,"\\\""			,                 0, "_PS_QEND", "closing quote: QEND looks at the next char"],
		["_PS_QUOT" ,"XELP_QUO_ESC"  ,                0, "_PS_QESC", "handle esc inside quoted str"   			    ], 
		["_PS_QUOT" ,0				,                 0, "_PS_QUOT", "keep going thru quoted string"				],
		["_PS_QESC" ,0              ,                 0, "_PS_QUOT", "skip over next char (esc'd)"                  ],
		["_PS_QEND" ,"#"            ,"_EF_TE | _EF_LE" , "_PS_CMNT", "exit quote in to comment"                     ],
		["_PS_QEND" ,";"            ,"_EF_TE | _EF_LE" , "_PS_SEEK", "exit quote with terminal"						],
		["_PS_QEND" ,"\\n"          ,"_EF_TE | _EF_LE" , "_PS_SEEK", "exit quote at end of line"					],
		["_PS_QEND" ,0              ,"_EF_TE"          , "_PS_SEOL", "exit quote"									],
		],
		"jumpTableName" : "gPSMJumpTable"
}
#*********************************************************************************************************************
gLineTokStateMachineWBrackets = { 
	"execFlags" : [
		["_EF_TS" ,	"(0x01)", "set token 0 start (1st token from buf start)"],
		["_EF_TE" ,	"(0x02)", "set token 0 end"                             ],  
		["_EF_LE" ,	"(0x04)", "set line end"                                ],
		["_EF_BS" , "(0x08)", "set bracket start"                           ],
		["_EF_BE" , "(0x10)", "set bracket end"                             ]
			
	],
	"parserStates" : [	 # list of state-names.  must be in desired order. ["state-name","C comment"]
		["_PS_SEEK", "seek next token0"					  ],
		["_PS_ESCA", "esc sequence"    					  ],
		["_PS_TOK0", "token0 (the command / operator)"    ],
		["_PS_CMNT", "single-line comment"				  ],
		["_PS_SEOL", "seek end-of-line"					  ],
		["_PS_QUOT", "quoted string"					  ],
		["_PS_QESC", "quoted esc char"					  ],
		["_PS_QEND", "quoted end"				          ],
		["_PS_PREV", "use previous state (spec case)"	  ],
		["_PS_BRKT", "bracket"                            ],
		["_PS_EOS ", "end of table.  actually never used" ]  #this should be last.
	],
	"transTableName" : "gPSMStates",	
	"transTable" : [	 
		# state     ,  char         , exec             , next_state, C comment                                      
		["_PS_SEEK" ," "  			,                 0, "_PS_SEEK", "space is token separator"                     ],
		["_PS_SEEK" ,"\\t"          ,                 0, "_PS_SEEK", "tab is also token sep"                        ],
		["_PS_SEEK" ,"\\n"          ,                 0, "_PS_SEEK", "newline is token sep"                         ],
		["_PS_SEEK" ,";"            ,                 0, "_PS_SEEK", "; with no token started, nothing to end" ],
		["_PS_SEEK" ,"XELP_CLI_ESC"  ,                 0, "_PS_ESCA", "enter CLI escape mode"                        ],
		["_PS_SEEK" ,"#"            ,                 0, "_PS_CMNT", "enter single line comment"                    ],
		["_PS_SEEK" ,"\\\""         ,"_EF_TS"	       , "_PS_QUOT", "enter quoted string token"				    ],
		["_PS_SEEK" ,"["            ,"_EF_TS | _EF_BS" , "_PS_BRKT", "enter bracket inc bracket level count"		],
		["_PS_SEEK" ,0			    ,"_EF_TS"	       , "_PS_TOK0", "anything else starts the token"                       ],
		["_PS_ESCA" ,0              ,                 0, "_PS_PREV", "any char retrns from esc state to pre state"  ],
		["_PS_BRKT" ,"XELP_CLI_ESC"  ,                 0, "_PS_ESCA", "enter CLI escape mode"                        ],
		["_PS_BRKT" ,"["            ,"_EF_BS"          , "_PS_BRKT", "enter bracket, inc bracket level count"       ],
		["_PS_BRKT" ,"]"            ,"_EF_BE"          , "_PS_PREV", "decrement bracket"                            ],
		["_PS_BRKT" ,0              ,                 0, "_PS_BRKT", "eat up chars in side bracket"                 ],
		["_PS_TOK0" ," "			,"_EF_TE"		   , "_PS_SEOL", "end of 1st token"	 							],
		["_PS_TOK0" ,"\\t"			,"_EF_TE"		   , "_PS_SEOL", "end of 1st token"	 							],
		["_PS_TOK0" ,"#"			,"_EF_TE | _EF_LE" , "_PS_CMNT", "comment ends the token and the line" ],
		["_PS_TOK0" ,";"			,"_EF_TE | _EF_LE" , "_PS_SEEK", "terminator ends the token and the line"           ],
		["_PS_TOK0" ,"\\n"			,"_EF_TE | _EF_LE" , "_PS_SEEK", "newline ends the token and the line"						],
		["_PS_TOK0" ,0				,				  0, "_PS_TOK0", "keep adding to token"							],
		["_PS_CMNT" ,"\\n"			,				  0, "_PS_SEEK", "end of line terminates comment"				],
		["_PS_CMNT" ,0				,				  0, "_PS_CMNT", "keep eating chars until eol reached"			],
		["_PS_SEOL" ,";"  			,"_EF_LE"          , "_PS_SEEK", "end of statement reached"						],
		["_PS_SEOL" ,"\\n" 			,"_EF_LE"          , "_PS_SEEK", "end of line reached"							],
		["_PS_SEOL" ,"#" 			,"_EF_LE"          , "_PS_CMNT", "comment start"								],
		["_PS_SEOL" ,"XELP_CLI_ESC" 	,				  0, "_PS_ESCA", "esc char -- skip next char"					],
		["_PS_SEOL" ,"\\\"" 		,				  0, "_PS_QUOT", "enter quoted str (own escape and exit states)"],
		["_PS_SEOL" ,0 				,				  0, "_PS_SEOL", "keep seeking EOL"								],
		["_PS_QUOT" ,"\\\""			,                 0, "_PS_QEND", "closing quote: QEND looks at the next char"],
		["_PS_QUOT" ,"XELP_QUO_ESC"  ,                 0, "_PS_QESC", "handle esc inside quoted str"   			    ], 
		["_PS_QUOT" ,0				,                 0, "_PS_QUOT", "keep going thru quoted string"				],
		["_PS_QESC" ,0              ,                 0, "_PS_QUOT", "skip over next char (esc'd)"                  ],
		["_PS_QEND" ,"#"            ,"_EF_TE | _EF_LE" , "_PS_CMNT", "exit quote in to comment"                     ],
		["_PS_QEND" ,";"            ,"_EF_TE | _EF_LE" , "_PS_SEEK", "exit quote with terminal"						],
		["_PS_QEND" ,"\\n"          ,"_EF_TE | _EF_LE" , "_PS_SEEK", "exit quote at end of line"					],
		["_PS_QEND" ,0              ,"_EF_TE"          , "_PS_SEOL", "exit quote"									],
		],
		"jumpTableName" : "gPSMJumpTable"
}


PACK_LIMIT = 16   # flags and next state each get 4 bits of the packed byte


def _char_literal(c):
	"""C spelling of a transition character: 0, a macro name, or a quoted char."""
	if c == 0:
		return "0"
	c = str(c)
	return c if c.startswith("XELP") else "'" + c + "'"


def _flag_values(smdata):
	return dict((f[0], int(f[1].strip("()"), 16)) for f in smdata["execFlags"])


def _state_ids(smdata):
	return dict((st[0].strip(), i) for i, st in enumerate(smdata["parserStates"]))


def validate(smdata):
	"""The packed table holds flags in the high nibble and the next state in
	the low nibble, and the tokenizer loops until it finds a state's default
	(0) entry, so every state needs one as its last entry."""
	errors = []
	flags = _flag_values(smdata)
	states = _state_ids(smdata)
	for name, val in flags.items():
		if val >= PACK_LIMIT:
			errors.append("exec flag %s = 0x%02x does not fit the 4-bit packed field" % (name, val))
	for name, sid in states.items():
		if sid >= PACK_LIMIT and name != "_PS_EOS":
			errors.append("state %s = %d does not fit the 4-bit packed field" % (name, sid))
	rows = smdata["transTable"]
	for i, r in enumerate(rows):
		last_of_state = (i + 1 == len(rows)) or rows[i + 1][0] != r[0]
		if last_of_state and r[1] != 0:
			errors.append("state %s does not end with a default (0) entry" % r[0])
		if r[1] == 0 and not last_of_state:
			errors.append("state %s has entries after its default (0) entry" % r[0])
	return errors


def entries(smdata):
	"""(state, char, flags, next) for each transition, as C spellings."""
	return [(r[0], _char_literal(r[1]), str(r[2]), r[3]) for r in smdata["transTable"]]


def jump_offsets(smdata):
	"""Byte offset of each state's first entry: two bytes per entry."""
	out, state = [], None
	for i, r in enumerate(smdata["transTable"]):
		if r[0] != state:
			out.append((r[0], i * 2))
			state = r[0]
	return out


def emitStateMachineFile(fname, smdata):
	errors = validate(smdata)
	if errors:
		raise SystemExit("cannot pack %s:\n  %s" % (fname, "\n  ".join(errors)))
	p = smdata
	rows = entries(p)
	with open(fname, 'w') as f:
		f.write("/**\n begin parser state machine model.\n */\n")
		for name, val, com in p["execFlags"]:
			f.write("#define %s     %s /* %s */\n" % (name, val, com))
		f.write("\n")
		for i, st in enumerate(p["parserStates"]):
			f.write("#define %s   (0x%02x)  /* %s */\n" % (st[0], i, st[1]))
		f.write("\n")
		f.write("/* Each entry is two bytes: the character to match (0 matches anything and\n"
		        "   ends every state's list), then the exec flags in the high nibble over the\n"
		        "   next state in the low one.  _PSM() builds an entry.  %s holds\n"
		        "   the byte offset where each state's list starts. */\n" % p["jumpTableName"])
		f.write("#define _PSM(ch, flags, next)  (ch), (char)(((flags) << 4) | (next))\n")
		f.write("static const char %s[%d]= {\n" % (p["transTableName"], len(rows) * 2))
		for (state, ch, fl, nx), r in zip(rows, p["transTable"]):
			f.write("/* %s */ _PSM(%-14s%-17s%s), /* %-48s*/\n" % (state, ch + ",", fl + ",", nx, r[4]))
		f.write("};\n\n")
		jt = jump_offsets(p)
		f.write("static unsigned char const %s[%d]= {\n" % (p["jumpTableName"], len(jt)))
		for k, (state, off) in enumerate(jt):
			f.write(" %2d /* %s */%s\n" % (off, state, "," if k < len(jt) - 1 else ""))
		f.write("};\n")


def check(cfile, smdata):
	"""Compare the transitions and jump offsets in cfile with smdata, ignoring
	layout and comments.  Returns a list of differences."""
	import re
	with open(cfile) as f:
		src = f.read()
	src = re.sub(r"/\*.*?\*/", "", src, flags=re.S)
	m = re.search(r"%s\[\d+\]\s*=\s*\{(.*?)\};" % p_name(smdata, "transTableName"), src, re.S)
	j = re.search(r"%s\[\d+\]\s*=\s*\{(.*?)\};" % p_name(smdata, "jumpTableName"), src, re.S)
	if not m or not j:
		return ["tables not found in %s" % cfile]
	got = [tuple(x.strip() for x in t)
	       for t in re.findall(r"_PSM\(\s*('(?:\\.|[^'\\])*'|\w+)\s*,\s*([^,]+?)\s*,\s*(\w+)\s*\)", m.group(1))]
	want = [(ch, fl, nx) for _, ch, fl, nx in entries(smdata)]
	diffs = []
	if len(got) != len(want):
		diffs.append("%d entries in %s, %d in the generator" % (len(got), cfile, len(want)))
	for i, (g, w) in enumerate(zip(got, want)):
		if g != w:
			diffs.append("entry %d: %s has %s, generator has %s" % (i, cfile, g, w))
	gotj = [int(x) for x in re.findall(r"\d+", j.group(1))]
	wantj = [off for _, off in jump_offsets(smdata)]
	if gotj != wantj:
		diffs.append("jump table: %s has %s, generator has %s" % (cfile, gotj, wantj))
	return diffs


def p_name(smdata, key):
	return smdata[key]


def main():
	parser = argparse.ArgumentParser(description='deftio xelp parser statemachine builder')
	parser.add_argument('-p','--psm_tables', help='output file for basic parser state table', required=False, default="xelp_psm_tables.c")
	parser.add_argument('-b','--psm_w_brkts', help='also write the bracket-support table (it needs 5 flag bits, so it does not pack yet)', required=False, default=None)
	parser.add_argument('--check', metavar='XELP_C', help='compare the tables in this file with the generator and exit non-zero on any difference', required=False, default=None)

	args = vars(parser.parse_args())

	if args["check"]:
		diffs = validate(gLineTokStateMachine) + check(args["check"], gLineTokStateMachine)
		if diffs:
			print("parser tables differ from tools/xelp_parser_sm_gen.py:\n  " + "\n  ".join(diffs))
			raise SystemExit(1)
		print("--- parser tables in %s match the generator ---" % args["check"])
		return
	emitStateMachineFile(args["psm_tables"],gLineTokStateMachine)
	if args["psm_w_brkts"]:
		emitStateMachineFile(args["psm_w_brkts"],gLineTokStateMachineWBrackets)
if __name__ == '__main__':
    main()

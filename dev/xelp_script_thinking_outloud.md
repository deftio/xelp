# xelp script studies

why do the xelp script designs, while being cleanish feel less capable than commodore basic of the late 1980s?

I’ll compare the XelpScript draft with what Commodore BASIC users could do directly at the prompt.
• Searched the web for Commodore 128 System Guide BASIC …
• Searched the web for Commodore 64 programmers referenc…
• Ran pwd && rg -n 'What this is for|Branching and reada…
  └ dev/xelp-script-0.5.x.md:190:- **Persistent named sl…
    dev/xelp-script-0.5.x.md:202:- **A local-variable st…
    dev/xelp-script-0.5.x.md:311:## Size evidence and wh…
Because Commodore BASIC gave the person at the keyboard a complete place to write and run a program. XelpScript gives that person a way to compose commands the firmware already exposes. The draft is clean, but some of that cleanliness comes from moving work out of the script author’s hands and into C. XelpScript design

I think you’re feeling three gaps:

- You could build up a program at the prompt. On the C64, you could try a statement, type numbered lines, LIST them, edit one, and RUN again. The XelpScript draft lets you try a line and run a named ROM script. The step between those two experiences—turning an experiment into a program while you’re still at the console—is left open. C64 Programmer’s Reference Guide (https://www.commodore.ca/manuals/c64_programmers_reference/c64-programmers_reference_guide-02-basic_language_vocabulary.pdf#page=30) · XelpScript prompt design
- BASIC had more ways to build something from scratch. With variables, strings, arrays, INPUT, and FOR…NEXT, even C64 BASIC could collect readings, keep a history, and summarize them. On the C128, BASIC 7.0 also exposed graphics, sprites, sound, and disk operations directly. XelpScript’s first draft is strongest at “take a reading and decide what to do.” As soon as the user wants to take sixteen readings and keep them, they start depending on what the firmware author planned for. C64 BASIC vocabulary (https://www.commodore.ca/manuals/c64_programmers_reference/c64-programmers_reference_guide-02-basic_language_vocabulary.pdf) · C128 System Guide (https://www.commodore.ca/commodore-128-system-guide-complete-with-graphics-and-basic-7-cp-m/)
- The command grammar makes the execution model visible. S = S + V reads like the calculation you mean. _set s (_add $s $v) reads like the steps the interpreter takes. That explicitness pays off in something like _set temp (read_temp 0), where composing a native device command feels natural. For a program full of arithmetic and counters, the extra notation adds up. XelpScript examples

The footprint comparison also hides some of the machine. The C64 had 8 KiB of BASIC ROM plus a separate 8 KiB KERNAL ROM, on one fixed platform. Xelp’s 10 KB target covers the linked console and interpreter under freestanding, fixed-storage, multi-instance constraints. C64 memory map (https://www.commodore.ca/manuals/c64_programmers_reference/c64-programmers_reference_guide-05-basic_to_machine_language.pdf#page=4) · Xelp size budget

My read is that the missing feeling is agency more than syntax. The BASIC experience was discovering what the machine could do, then turning that discovery into a program yourself. The test I’d use for XelpScript is whether someone can sit down at a board with a read_temp command, try it, then write and rerun a short calibration routine without reaching for the C toolchain. That workflow captures more of what made BASIC feel capable than adding another dozen builtins would.
  Worked for 46s • Dec 3 at 07:19

Yes that is a part of it.  But I think xelpscript with control and store (variable) structure would cover most of it.  I also feel msdos v2 or v3 did alot more than xelp script.  Now I understand your points about 10kb limit and C does the services so a programmer needs to supply those.  But variabls and math and arg passing need to work.  If we choose to make a BASIC equivalent, I'd make a set of helper functions in C which did the system stuff.

I’ll check what DOS put in the command interpreter, then map that distinction to what XelpScript itself needs to provide.
• Searched the web for IBM Personal Computer DOS Version…
• Searched for 'errorlevel'
Yes. I’d draw the boundary this way: C supplies what the device can do. XelpScript supplies what the person at the console can do with it. A C helper can read an ADC or save a setting. The person writing the script should be able to decide how many readings to take, accumulate them, and decide what to save.

DOS 2.0 is a good reference for that boundary. Batch files could take positional arguments, loop with FOR, and branch on another program’s exit status. The individual programs supplied the operations. XelpScript can take that same approach and add the BASIC-like part you’re after: named variables and integer arithmetic that let a script compute something of its own. Microsoft’s DOS 2.0 command documentation (https://github.com/microsoft/MS-DOS/blob/main/v2.0/source/UTILITY.txt)

Here’s the sort of routine I’d use to judge whether we have enough language. The loop spelling is illustrative.

# Named script: sample_sum <channel> <count>
_set sum 0
_repeat @2
    _set sum (_add $sum (read_adc @1))
_endrepeat
_return $sum

From the prompt, _set reading (sample_sum 0 16) should work. The only device-specific helper is read_adc. The script owns argument passing, repetition, storage, and math. With a comparison and _if, the operator can decide what to do with reading without asking the firmware author to write another command.

That’s why I’d put one useful loop, named integer storage, arithmetic, comparisons, and reliable argument and result passing in the first useful version. Every application should get those pieces in the same language, even if the builtins are implemented in C. An optional set of C helpers can give a particular board its own equivalent of BASIC’s system commands.
  
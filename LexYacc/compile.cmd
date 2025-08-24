"C:\GnuWin32\bin\bison" --warnings=all --report=all --no-lines --name-prefix=audp_ --output=Parser_y.c --defines=Parser_y.h Parser.y
"C:\GnuWin32\bin\flex" -L -Paudp_ -oParser_l.c Parser.l

"C:\GnuWin32\bin\bison" --warnings=all --report=all --no-lines --name-prefix=res_ --output=Resource_y.c --defines=Resource_y.h Resource.y
"C:\GnuWin32\bin\flex" -L -Pres_ -oResource_l.c Resource.l

"C:\GnuWin32\bin\bison" --warnings=all --report=all --no-lines --name-prefix=scr_ --output=Script_y.c --defines=Script_y.h Script.y
"C:\GnuWin32\bin\flex" -L -Pscr_ -oScript_l.c Script.l

"C:\GnuWin32\bin\bison" --warnings=all --report=all --no-lines --name-prefix=strres_ --output=StrRes_y.c --defines=StrRes_y.h StrRes.y
"C:\GnuWin32\bin\flex" -L -Pstrres_ -oStrRes_l.c StrRes.l




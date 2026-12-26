%{
#include "ast.h"
#include "sil.tab.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#define YY_USER_ACTION yylloc.first_line = yylloc.last_line = yylineno;
%}
%option yylineno noyywrap nounput noinput

%%
[ \t\r\n]+            ;
"//"[^\n]*            ;
"decl"|"begindecl"    { return DECL; }
"enddecl"             { return ENDDECL; }
"integer"             { return INTEGER; }
"read"                { return READ; }
"write"               { return WRITE; }
"if"                  { return IF; }
"then"                { return THEN; }
"else"([ \t\r\n]|"//"[^\n]*\n)*"{"  { return ELSE_BRACE; } /* tells "} else {" apart from the else of if...then */
"else"                { return ELSE; }
"endif"               { return ENDIF; }
"for"                 { return FOR; }
"begin"               { return BEG; }
"end"                 { return END; }
"break"               { return BREAK; }
"=="                  { return EQ; }
"!="                  { return NE; }
"<="                  { return LE; }
">="                  { return GE; }
"++"                  { return INC; }
"--"                  { return DEC; }
"+="                  { return ADDSET; }
"-="                  { return SUBSET; }
[0-9]+                {
                        errno = 0;
                        long long v = strtoll(yytext, NULL, 10);
                        if (errno || v > 2147483647LL) { error_at(yylineno, "%s is too big for an integer", yytext); v = 0; }
                        yylval.value = (int)v;
                        return NUM;
                      }
[a-zA-Z][a-zA-Z0-9]*  { yylval.name = strdup(yytext); return NAME; }
[-+*/%<>=();,{}\[\]]  { return yytext[0]; }
.                     { error_at(yylineno, "'%s' is not part of the language", yytext); }

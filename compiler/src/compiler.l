%{
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "include/ast.h"
#include "y.tab.h"
%}

%option yylineno

digit   [0-9]
letter  [a-zA-Z]

%%
[ \t]                ; /* Skip whitespace */
[\n]                 ; /* Flex automatically increments yylineno */
"begindecl"               { return DECL; }
"decl"               { return DECL; }
"enddecl"            { return ENDDECL; }
"integer"            { return T_INT; }
"read"               { return READ; }
"write"              { return WRITE; }
"if"                 { return IF; }
"then"               { return THEN; }
"{"                  { return '{'; }
"}"                  { return '}'; }
"else"               { return ELSE; }
"endif"              { return ENDIF; }
"for"                { return FOR; }
"begin"              { return BEG; }
"end"                { return END; }
"break"              { return BREAK; }
"=="                 { return EQUALEQUAL; }
"<="                 { return LESSTHANOREQUAL; }
">="                 { return GREATERTHANOREQUAL; }
"!="                 { return NOTEQUAL; }
"<"                  { return '<'; }
">"                  { return '>'; }
"++"                 { return INCREMENT; }
"--"                 { return DECREMENT; }
"+="                 { return PLUSEQUAL; }
"-="                 { return MINUSEQUAL; }
{digit}+             { 
                        yylval.value = atoi(yytext);
                        return NUM; 
                     }
{letter}({letter}|{digit})* { 
                        yylval.string = strdup(yytext);
                        return VAR; 
                     }
"//"[^\n]*          ; /* Skip comments */
[-+*/=();,{}\[\]] { return yytext[0]; }
.                    { printf("Unexpected character: %s\n", yytext); }
%%

int yywrap() {
    return 1;
}
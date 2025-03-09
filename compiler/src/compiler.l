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
"begindecl"          { return DECL; }
"enddecl"            { return ENDDECL; }
"integer"            { return T_INT; }
"write"              { return WRITE; }
"if"                 { return IF; }
"then"               { return THEN; }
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
"<"                  { return '<'; }  /* Explicitly capture < character */
">"                  { return '>'; }  /* Explicitly capture > character */
{digit}+             { 
                        yylval.value = atoi(yytext);
                        return NUM; 
                     }
{letter}({letter}|{digit})* { 
                        yylval.string = strdup(yytext);
                        return VAR; 
                     }
[-+*/=();,{}\[\]] { return yytext[0]; }
.                    { printf("Unexpected character: %s\n", yytext); }
%%

int yywrap() {
    return 1;
}
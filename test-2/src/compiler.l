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
"decl"          { return DECL; }
"enddecl"            { return ENDDECL; }
"integer"            { return T_INT; }
"float"              {return T_FLOAT;}
"write"              { return WRITE; }
{digit}+             { 
                        yylval.value = atoi(yytext);
                        return NUM; 
                     }
{letter}({letter}|{digit})* { 
                        yylval.string = strdup(yytext);
                        return VAR; 
                     }
[-+*/=();,] { return yytext[0]; }
.                    { printf("Unexpected character: %s\n", yytext); }
%%

int yywrap() {
    return 1;
}
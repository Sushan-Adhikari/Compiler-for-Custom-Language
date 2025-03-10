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
"decl"               { return DECL; }
"enddecl"            { return ENDDECL; }
"integer"            { return T_INT; }
"float"              { return T_FLOAT; }  /* New: Float type */
"write"              { return WRITE; }
"begin"              { return BEG; }
"end"                { return END; }
"do"                 { return DO; }       /* New: Do-while support */
"while"              { return WHILE; }    /* New: Do-while support */
"<"                  { return LT; }       /* For do-while condition */
">"                  { return GT; }       /* For do-while condition */
"{"                  { return '{'; }      /* For do-while body */
"}"                  { return '}'; }      /* For do-while body */

{digit}+             { 
                        yylval.int_value = atoi(yytext);
                        return NUM; 
                     }

{digit}+"."{digit}*  { 
                        yylval.float_value = atof(yytext);
                        return FLOAT_LIT; 
                     }

{letter}({letter}|{digit})* { 
                        yylval.string = strdup(yytext);
                        return VAR; 
                     }

[-+*/=();,\[\]] { return yytext[0]; }
.                    { printf("Unexpected character: %s\n", yytext); }
%%

int yywrap() {
    return 1;
}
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
"integer"            { yylval.data_type = TYPE_INTEGER; return T_INT; }
"float"              { yylval.data_type = TYPE_FLOAT; return T_FLOAT; } /* New: float type */
"write"              { return WRITE; }
"do"                 { return DO; }    
"while"              { return WHILE; }  
"begin"              { return BEG; }
"end"                { return END; }
"{"                  { return '{'; }
"}"                  { return '}'; }
"["                  { return '['; }
"]"                  { return ']'; }
"("                  { return '('; }
")"                  { return ')'; }
"<"                  { return '<'; }
">"                  { return '>'; }
{digit}+             { 
                        yylval.value = atoi(yytext);
                        return NUM; 
                     }
{digit}+\.{digit}+   {  /* New: Float literals */
                        yylval.float_value = atof(yytext);
                        return FLOAT_LITERAL; 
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
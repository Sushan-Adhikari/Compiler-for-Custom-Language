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
"begin"              { return BEG; }
"end"                { return END; }
"integer"            { return T_INT; }
"float"              { return T_FLOAT; }
"write"              { return WRITE; }
"read"               { return READ; }
"if"                 { return IF; }
"then"               { return THEN; }
"else"               { return ELSE; }
"endif"              { return ENDIF; }
"do"                 { return DO; }
"while"              { return WHILE; }
"for"                { return FOR; }

{digit}+             { 
                        yylval.iValue = atoi(yytext);
                        return NUM; 
                     }
{digit}+"."{digit}*  {
                        yylval.fValue = atof(yytext);
                        return FLOAT_LITERAL;
                     }
{letter}({letter}|{digit})* { 
                        yylval.sValue = strdup(yytext);
                        return VAR; 
                     }
"=="                 { return EQUALEQUAL; }
"<="                 { return LESSTHANOREQUAL; }
">="                 { return GREATERTHANOREQUAL; }
"!="                 { return NOTEQUAL; }
[-+*/=(){}<>;,\[\]]  { return yytext[0]; }
"{"                  { return '{'; }
"}"                  { return '}'; }
.                    { printf("Unexpected character: %s\n", yytext); }
%%

int yywrap() {
    return 1;
}
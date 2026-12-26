%{
#include "ast.h"
#include "sil.tab.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#define YY_USER_ACTION yylloc.first_line = yylloc.last_line = yylineno;
#define YY_DECL static int scan(void)
static int scan(void);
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
"while"               { return WHILE; }
"return"              { return RETURN; }
"begin"               { return BEG; }
"end"                 { return END; }
"break"               { return BREAK; }
"=="                  { return EQ; }
"!="                  { return NE; }
"<="                  { return LE; }
">="                  { return GE; }
"&&"                  { return AND; }
"||"                  { return OR; }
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
[-+*/%<>=!();,{}\[\]]  { return yytext[0]; }
.                     { error_at(yylineno, "'%s' is not part of the language", yytext); }
%%

/* The words, kept for the web page: line, kind and text. */
FILE *words = NULL;

int yylex(void) {
    int t = scan();
    if (words && t) {
        const char *kind = t == NUM ? "number" : t == NAME ? "name" : t < 256 || (yytext[0] < 'a' || yytext[0] > 'z') ? "symbol" : "keyword";
        fprintf(words, "%d\t%s\t%s\n", yylineno, t == ELSE_BRACE ? "else {" : yytext, kind);
    }
    yylloc.tree = keep_parse && t ? parse_node(t == ELSE_BRACE ? "else {" : yytext, yylineno, 1) : NULL;
    return t;
}

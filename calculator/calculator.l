%{
/* Added necessary includes */
#include <stdio.h>
#include <stdlib.h>
#include "calculator.tab.h"

/* needed for yacc interaction */
extern int lineno;
extern YYSTYPE yylval;
%}

%%
[ \t]   ; /* skip whitespace - kept from original */

[0-9]+  { 
            /* Convert string to integer using atoi */
            yylval = atoi(yytext);
            return NUMBER;
        }

[A-Z]   {
            /* Convert A-Z to array index 0-25 */
            yylval = yytext[0] - 'A';
            return VARIABLE;
        }

[-+*/=()\n]    { 
                if (yytext[0] == '\n') 
                    lineno++; 
                return yytext[0]; 
              }

.       { printf("Invalid character: %s\n", yytext); }

%%

/* Standard yywrap function - always needed */
int yywrap(void) {
    return 1;
}
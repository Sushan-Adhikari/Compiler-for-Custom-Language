%{
/* My additions to handle variables - like how we learned about symbol tables in class */
#define YYSTYPE int   /* changed from double to int as we only need integers */
#include <stdio.h>
#include <ctype.h>

/* Array to store our variables (A=0, B=1, etc.) */
int variables[26];
int has_value[26] = {0};

/* Function declarations to fix compilation errors */
int yylex(void);  /* removed from here since it's defined in lex file */
void yyerror(char *);
void warning(char *, char *);
%}

%token NUMBER VARIABLE
%right '='        /* added for variable assignment */
%left '+' '-'     /* left associative, same precedence */
%left '*' '/'     /* left assoc., higher precedence */

%%
list:   /* nothing */
    | list '\n'
    | list expr '\n'    { printf("\t%d\n", $2); }  /* changed from %.8g to %d for integers */
    ;

expr:   NUMBER          { $$ = $1; }
    | VARIABLE         { 
                        /* Check if variable was assigned before using */
                        if (!has_value[$1]) {
                            fprintf(stderr, "Error: Variable not initialized\n");
                            $$ = 0;
                        } else {
                            $$ = variables[$1];
                        }
                      }
    | VARIABLE '=' expr { 
                        /* Store value in our variables array */
                        variables[$1] = $3;
                        has_value[$1] = 1;
                        $$ = $3;
                      }
    | expr '+' expr     { $$ = $1 + $3; }
    | expr '-' expr     { $$ = $1 - $3; }
    | expr '*' expr     { $$ = $1 * $3; }
    | expr '/' expr     { 
                        if ($3 == 0) {
                            fprintf(stderr, "Error: Division by zero\n");
                            $$ = 0;
                        } else {
                            $$ = $1 / $3;
                        }
                      }
    | '(' expr ')'      { $$ = $2; }
    ;
%%
    /* end of grammar */

char    *progname;    /* for error messages */
int     lineno = 1;

int main(int argc, char *argv[])    /* hoc1 */
{
    progname = argv[0];
    yyparse();
    return 0;
}

void yyerror(s)    /* called for yacc syntax error */
    char *s;
{
    warning(s, (char *) 0);
}

void warning(s, t)    /* print warning message */
    char *s, *t;
{
    fprintf(stderr, "%s: %s", progname, s);
    if (t)
        fprintf(stderr, " %s", t);
    fprintf(stderr, " near line %d\n", lineno);
}
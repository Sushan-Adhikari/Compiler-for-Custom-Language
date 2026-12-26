%{
#include "ir.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern int yylineno;
extern FILE *yyin;
int yylex(void);
static void yyerror(const char *message) { error_at(yylineno, "%s", strncmp(message, "syntax error, ", 14) ? message : message + 14); }
static Program program;
extern FILE *words;
static Node *named(Kind kind, int line, char *name, Node *index) { Node *n = node(kind, line, index, NULL); n->name = name; return n; }
static Node *number(int line, int value) { Node *n = node(N_NUM, line, NULL, NULL); n->value = value; return n; }
static Node *step(int line, Node *target, Op op, Node *by) { Node *n = node(N_UPDATE, line, target, by); n->op = op; return n; }
%}

%code requires { #include "ast.h" }
%code {
/* Runs each time a rule is matched: joins the lines, and the parse tree. */
#define YYLLOC_DEFAULT(Now, Parts, N) do { \
    (Now).first_line = (N) ? YYRHSLOC(Parts, 1).first_line : YYRHSLOC(Parts, 0).last_line; \
    (Now).last_line = YYRHSLOC(Parts, N).last_line; \
    (Now).tree = parse_rule(yysymbol_name(YY_CAST(yysymbol_kind_t, yyr1[yyn])), (Now).first_line, (Parts), (N)); \
} while (0)
}
%define api.location.type {Place}
%define parse.error verbose
%locations
%union { int value; char *name; Node *node; }

%token <value> NUM "a number"
%token <name> NAME "a name"
%token DECL "decl" ENDDECL "enddecl" INTEGER "integer" READ "read" WRITE "write" IF "if" THEN "then" ELSE "else" ELSE_BRACE "else {" ENDIF "endif"
%token FOR "for" WHILE "while" RETURN "return" AND "&&" OR "||" BEG "begin" END "end" BREAK "break" INC "++" DEC "--" ADDSET "+=" SUBSET "-="
%token YYEOF 0 "the end of the file"
%type <node> globals functions function parameters some_parameters parameter arguments call declarations declaration names declared list statement change change_or_none start_or_none target targets expr exprs

%left OR
%left AND
%left EQ "==" NE "!="
%left '<' '>' LE "<=" GE ">="
%left '+' '-'
%left '*' '/' '%'
%precedence NEGATIVE '!'

%%
file: globals functions BEG list END { program = (Program){$1, $2, $4}; };

globals: %empty { $$ = NULL; } | DECL declarations ENDDECL { $$ = $2; };
functions: %empty { $$ = NULL; } | functions function { $$ = append($1, $2); };
function: INTEGER NAME '(' parameters ')' '{' globals BEG list END '}' { $$ = named(N_FUNCTION, @2.first_line, $2, $4); $$->b = $7; $$->c = $9; };
parameters: %empty { $$ = NULL; } | some_parameters;
some_parameters: parameter | some_parameters ',' parameter { $$ = append($1, $3); };
parameter: INTEGER NAME { $$ = named(N_DECL, @2.first_line, $2, NULL); };

declarations: %empty { $$ = NULL; } | declarations declaration { $$ = append($1, $2); };
declaration: INTEGER names ';' { $$ = $2; };
names: declared | names ',' declared { $$ = append($1, $3); };
declared: NAME { $$ = named(N_DECL, @1.first_line, $1, NULL); }
  | NAME '[' NUM ']' {
      $$ = named(N_DECL, @1.first_line, $1, NULL);
      if ($3 < 1 || $3 > 1000000) error_at(@1.first_line, "an array needs between 1 and 1000000 places");
      $$->value = $3;
    };

list: %empty { $$ = NULL; } | list statement { $$ = append($1, $2); };
statement: change ';'
  | READ '(' targets ')' ';' { $$ = node(N_READ, @1.first_line, $3, NULL); }
  | WRITE '(' exprs ')' ';' { $$ = node(N_WRITE, @1.first_line, $3, NULL); }
  | call ';'
  | RETURN expr ';' { $$ = node(N_RETURN, @1.first_line, $2, NULL); }
  | WHILE '(' expr ')' '{' list '}' { $$ = node(N_FOR, @1.first_line, NULL, $3); $$->d = $6; }
  | BREAK ';' { $$ = node(N_BREAK, @1.first_line, NULL, NULL); }
  | IF '(' expr ')' '{' list '}' { $$ = node(N_IF, @1.first_line, $3, $6); }
  | IF '(' expr ')' '{' list '}' ELSE_BRACE list '}' { $$ = node(N_IF, @1.first_line, $3, $6); $$->c = $9; }
  | IF '(' expr ')' THEN list ENDIF { $$ = node(N_IF, @1.first_line, $3, $6); }
  | IF '(' expr ')' THEN list ELSE list ENDIF { $$ = node(N_IF, @1.first_line, $3, $6); $$->c = $8; }
  | FOR '(' start_or_none ';' expr ';' change_or_none ')' '{' list '}' { $$ = node(N_FOR, @1.first_line, $3, $5); $$->c = $7; $$->d = $10; };

start_or_none: %empty { $$ = NULL; } | change;
change_or_none: %empty { $$ = NULL; } | change;
change: target '=' expr { $$ = node(N_ASSIGN, @1.first_line, $1, $3); }
  | target INC { $$ = step(@1.first_line, $1, O_ADD, number(@1.first_line, 1)); }
  | target DEC { $$ = step(@1.first_line, $1, O_SUB, number(@1.first_line, 1)); }
  | target ADDSET expr { $$ = step(@1.first_line, $1, O_ADD, $3); }
  | target SUBSET expr { $$ = step(@1.first_line, $1, O_SUB, $3); };

target: NAME { $$ = named(N_VAR, @1.first_line, $1, NULL); }
  | NAME '[' expr ']' { $$ = named(N_INDEX, @1.first_line, $1, $3); };
targets: target | targets ',' target { $$ = append($1, $3); };
call: NAME '(' arguments ')' { $$ = named(N_CALL, @1.first_line, $1, $3); };
arguments: %empty { $$ = NULL; } | exprs;
exprs: expr | exprs ',' expr { $$ = append($1, $3); };

expr: NUM { $$ = number(@1.first_line, $1); }
  | target
  | call
  | '(' expr ')' { $$ = $2; }
  | '!' expr { $$ = node(N_NOT, @1.first_line, $2, NULL); }
  | expr AND expr { $$ = node(N_AND, @2.first_line, $1, $3); }
  | expr OR expr { $$ = node(N_OR, @2.first_line, $1, $3); }
  | '-' expr %prec NEGATIVE { $$ = node(N_NEG, @1.first_line, $2, NULL); }
  | expr '+' expr { $$ = binary(O_ADD, @2.first_line, $1, $3); }
  | expr '-' expr { $$ = binary(O_SUB, @2.first_line, $1, $3); }
  | expr '*' expr { $$ = binary(O_MUL, @2.first_line, $1, $3); }
  | expr '/' expr { $$ = binary(O_DIV, @2.first_line, $1, $3); }
  | expr '%' expr { $$ = binary(O_MOD, @2.first_line, $1, $3); }
  | expr '<' expr { $$ = binary(O_LT, @2.first_line, $1, $3); }
  | expr '>' expr { $$ = binary(O_GT, @2.first_line, $1, $3); }
  | expr LE expr { $$ = binary(O_LE, @2.first_line, $1, $3); }
  | expr GE expr { $$ = binary(O_GE, @2.first_line, $1, $3); }
  | expr EQ expr { $$ = binary(O_EQ, @2.first_line, $1, $3); }
  | expr NE expr { $$ = binary(O_NE, @2.first_line, $1, $3); };
%%

static void section(const char *name) { printf("@%s\n", name); }

int main(int argc, char **argv) {
    int plain = 0, stages = 0, tree = 0, parse = 0, bad = argc < 2;
    for (int k = 1; k < argc - 1; k++) {
        if (!strcmp(argv[k], "-O0")) plain = 1;
        else if (!strcmp(argv[k], "-O1")) plain = 0;
        else if (!strcmp(argv[k], "--stages")) stages = 1;
        else if (!strcmp(argv[k], "--tree")) tree = 1;
        else if (!strcmp(argv[k], "--parse")) parse = 1;
        else bad = 1;
    }
    if (bad) { fprintf(stderr, "usage: sil [-O0 | -O1] [--parse | --tree | --stages] program.sil > program.s\n"); return 2; }
    yyin = fopen(argv[argc - 1], "r");
    if (!yyin) { perror(argv[argc - 1]); return 2; }
    if (stages) { section("words"); words = stdout; }
    keep_parse = parse || stages;
    if (yyparse() == 0) check(&program);
    if (errors) return 1;
    if (parse) { print_parse(parse_root, 0, stdout); return 0; }
    if (tree) { print_tree(&program, stdout); return 0; }
    if (stages) { section("parse"); print_parse(parse_root, 0, stdout); section("tree"); print_tree(&program, stdout); section("names"); print_names(&program, stdout); }
    Module m = lower(&program, !plain);
    if (stages) { section("steps"); print_ir(&m, stdout); section("notes"); }
    if (!plain) optimise(&m, stages ? stdout : NULL);
    if (stages) { section("better"); print_ir(&m, stdout); section("assembly"); }
    FILE *places = stages ? tmpfile() : NULL;
    write_mips(&m, stdout, places);
    if (places) { section("registers"); rewind(places); for (int c; (c = fgetc(places)) != EOF;) putchar(c); }
    return 0;
}

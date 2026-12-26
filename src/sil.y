%{
#include "ast.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern int yylineno;
extern FILE *yyin;
int yylex(void);
static void yyerror(const char *message) { error_at(yylineno, "%s", strncmp(message, "syntax error, ", 14) ? message : message + 14); }
static Node *decls, *program;
static Node *named(Kind kind, int line, char *name, Node *index) { Node *n = node(kind, line, index, NULL); n->name = name; return n; }
static Node *number(int line, int value) { Node *n = node(N_NUM, line, NULL, NULL); n->value = value; return n; }
static Node *step(int line, Node *target, Op op, Node *by) { return node(N_ASSIGN, line, target, binary(op, line, target, by)); }
%}

%define parse.error verbose
%locations
%union { int value; char *name; Node *node; }

%token <value> NUM "a number"
%token <name> NAME "a name"
%token DECL "decl" ENDDECL "enddecl" INTEGER "integer" READ "read" WRITE "write" IF "if" THEN "then" ELSE "else" ELSE_BRACE "else {" ENDIF "endif"
%token FOR "for" BEG "begin" END "end" BREAK "break" INC "++" DEC "--" ADDSET "+=" SUBSET "-="
%token YYEOF 0 "the end of the file"
%type <node> declarations declaration names declared list statement change change_or_none start_or_none target targets expr exprs

%left EQ "==" NE "!="
%left '<' '>' LE "<=" GE ">="
%left '+' '-'
%left '*' '/' '%'
%precedence NEGATIVE

%%
file: DECL declarations ENDDECL BEG list END { decls = $2; program = $5; };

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
exprs: expr | exprs ',' expr { $$ = append($1, $3); };

expr: NUM { $$ = number(@1.first_line, $1); }
  | target
  | '(' expr ')' { $$ = $2; }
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

int main(int argc, char **argv) {
    int tree = argc == 3 && !strcmp(argv[1], "--tree");
    if (argc != 2 && !tree) { fprintf(stderr, "usage: sil [--tree] program.sil > program.s\n"); return 2; }
    yyin = fopen(argv[argc - 1], "r");
    if (!yyin) { perror(argv[argc - 1]); return 2; }
    if (yyparse() == 0) check(decls, program);
    if (errors) return 1;
    if (tree) print_tree(decls, program, stdout);
    else generate(decls, program, stdout);
    return 0;
}

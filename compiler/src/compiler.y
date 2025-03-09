%{
#include <stdio.h>
#include <stdlib.h>
#include "include/ast.h"
extern int yylineno;  // Declare yylineno as external
int yylex();
void yyerror(char *s);
NODPTR ast_root = NULL;
%}

%union {
    int value;
    char *string;
    NODPTR node;
}

%token <value> NUM
%token <string> VAR
%token DECL ENDDECL T_INT WRITE
%token IF THEN ELSE ENDIF
%token FOR BEG END
%token EQUALEQUAL LESSTHANOREQUAL GREATERTHANOREQUAL NOTEQUAL
%token BREAK

%type <node> Prog Gdecl_sec Gdecl_list Gdecl Glist Gid
%type <node> stmt_list statement assign_stmt write_stmt expr
%type <node> cond_stmt for_stmt block var_expr

%left '<' '>' EQUALEQUAL LESSTHANOREQUAL GREATERTHANOREQUAL NOTEQUAL
%left '+' '-'
%left '*' '/' '%'

%%

Prog: 
    Gdecl_sec block {
        ast_root = createNode(AST_PROGRAM);
        ast_root->left = $1;
        ast_root->right = $2;
    }
    ;

block:
    BEG stmt_list END {
        $$ = $2;
    }
    ;

Gdecl_sec: 
    DECL Gdecl_list ENDDECL { 
        NODPTR decl = createNode(AST_DECLARATION);
        decl->left = $2;
        $$ = decl;
    }
    ;

Gdecl_list: 
    Gdecl { $$ = $1; }
    | Gdecl_list Gdecl { 
        if ($1 == NULL) $$ = $2;
        else {
            NODPTR temp = $1;
            while (temp->right) temp = temp->right;
            temp->right = $2;
            $$ = $1;
        }
    }
    | /* empty */ { $$ = NULL; }
    ;

Gdecl: 
    T_INT Glist ';' { $$ = $2; }
    ;

Glist: 
    Gid { $$ = $1; }
    | Glist ',' Gid { 
        if ($1 == NULL) $$ = $3;
        else {
            NODPTR temp = $1;
            while (temp->right) temp = temp->right;
            temp->right = $3;
            $$ = $1;
        }
    }
    ;

Gid:
    VAR { $$ = makeIdentifierNode($1); free($1); }
    | VAR '[' NUM ']' { $$ = makeArrayNode($1, $3); free($1); }
    ;

stmt_list: 
    statement { $$ = $1; }
    | stmt_list statement { 
        if ($1 == NULL) {
            $$ = $2;
        } else {
            NODPTR temp = $1;
            while (temp->next) temp = temp->next;
            temp->next = $2;
            $$ = $1;
        }
    }
    | /* empty */ { $$ = NULL; }
    ;

statement: 
    assign_stmt ';' { $$ = $1; }
    | write_stmt ';' { $$ = $1; }
    | cond_stmt { $$ = $1; }
    | for_stmt { $$ = $1; }
    | BREAK ';' { $$ = createNode(AST_BREAK); }
    ;

assign_stmt: 
    var_expr '=' expr { 
        $$ = makeAssignNode($1, $3); 
    }
    ;

var_expr:
    VAR { $$ = makeIdentifierNode($1); free($1); }
    | VAR '[' expr ']' { $$ = makeArrayAccessNode($1, $3); free($1); }
    ;

write_stmt: 
    WRITE '(' expr ')' { $$ = makeWriteNode($3); }
    ;

cond_stmt:
    IF expr THEN stmt_list ENDIF { 
        $$ = makeIfNode($2, $4, NULL); 
    }
    | IF expr THEN stmt_list ELSE stmt_list ENDIF { 
        $$ = makeIfNode($2, $4, $6); 
    }
    ;

for_stmt:
    FOR '(' assign_stmt ';' expr ';' assign_stmt ')' '{' stmt_list '}' {
        $$ = makeForNode($3, $5, $7, $10);
    }
    | FOR '(' ';' expr ';' assign_stmt ')' '{' stmt_list '}' {
        $$ = makeForNode(NULL, $4, $6, $9);
    }
    | FOR '(' assign_stmt ';' expr ';' ')' '{' stmt_list '}' {
        $$ = makeForNode($3, $5, NULL, $9);
    }
    | FOR '(' ';' expr ';' ')' '{' stmt_list '}' {
        $$ = makeForNode(NULL, $4, NULL, $8);
    }
    ;

expr: 
    NUM { $$ = makeNumberNode($1); }
    | var_expr { $$ = $1; }
    | expr '+' expr { $$ = makeOperatorNode(OP_PLUS, $1, $3); }
    | expr '-' expr { $$ = makeOperatorNode(OP_MINUS, $1, $3); }
    | expr '*' expr { $$ = makeOperatorNode(OP_MULTIPLY, $1, $3); }
    | expr '/' expr { $$ = makeOperatorNode(OP_DIVIDE, $1, $3); }
    | expr '%' expr { $$ = makeOperatorNode(OP_MODULO, $1, $3); }
    | expr '<' expr { $$ = makeOperatorNode(OP_LESS_THAN, $1, $3); }
    | expr '>' expr { $$ = makeOperatorNode(OP_GREATER_THAN, $1, $3); }
    | expr EQUALEQUAL expr { $$ = makeOperatorNode(OP_EQUAL, $1, $3); }
    | expr LESSTHANOREQUAL expr { $$ = makeOperatorNode(OP_LESS_EQUAL, $1, $3); }
    | expr GREATERTHANOREQUAL expr { $$ = makeOperatorNode(OP_GREATER_EQUAL, $1, $3); }
    | expr NOTEQUAL expr { $$ = makeOperatorNode(OP_NOT_EQUAL, $1, $3); }
    | '(' expr ')' { $$ = $2; }
    ;

%%

void yyerror(char *s) {
    fprintf(stderr, "Error: %s at line %d\n", s, yylineno);
}

int main() {
    printf("Starting compilation...\n");
    int result = yyparse();
    if(result == 0 && ast_root != NULL) {
        printf("\n--- Abstract Syntax Tree ---\n");
        printAST(ast_root);
        printf("\n--- Program Evaluation ---\n");
        evaluateProgram(ast_root);
        printSymbolTable();
    }
    return result;
}
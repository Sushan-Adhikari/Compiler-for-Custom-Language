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
%token DECL ENDDECL T_INT WRITE BEG END T_FLOAT DO WHILE
%type <node> Prog Gdecl_sec Gdecl_list Gdecl Glist
%type <node> stmt_list statement assign_stmt write_stmt expr

%left '+' '-'
%left '*' '/' '%'

%%

Prog: 
    Gdecl_sec stmt_list {
        ast_root = createNode(AST_PROGRAM);
        ast_root->left = $1;
        ast_root->right = $2;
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
    ;

Gdecl: 
    T_INT Glist ';' { $$ = $2; }
    ;

Glist: 
    VAR { $$ = makeIdentifierNode($1); free($1); }
    | Glist ',' VAR { 
        NODPTR newVar = makeIdentifierNode($3);
        if ($1 == NULL) $$ = newVar;
        else {
            NODPTR temp = $1;
            while (temp->right) temp = temp->right;
            temp->right = newVar;
            $$ = $1;
        }
        free($3);
    }
    ;

stmt_list: 
    statement { $$ = $1; }
    | stmt_list statement { 
        NODPTR temp = $1;
        while (temp->next) temp = temp->next;
        temp->next = $2;
        $$ = $1;
    }
    ;

statement: 
    assign_stmt ';' { $$ = $1; }
    | write_stmt ';' { $$ = $1; }
    ;

assign_stmt: 
    VAR '=' expr { 
        $$ = makeAssignNode(
            makeIdentifierNode($1), 
            $3
        ); 
        free($1);
    }
    ;

write_stmt: 
    WRITE '(' expr ')' { $$ = makeWriteNode($3); }
    ;

expr: 
    NUM { $$ = makeNumberNode($1); }
    | VAR { $$ = makeIdentifierNode($1); free($1); }
    | expr '+' expr { $$ = makeOperatorNode(OP_PLUS, $1, $3); }
    | expr '-' expr { $$ = makeOperatorNode(OP_MINUS, $1, $3); }
    | expr '*' expr { $$ = makeOperatorNode(OP_MULTIPLY, $1, $3); }
    | expr '/' expr { $$ = makeOperatorNode(OP_DIVIDE, $1, $3); }
    | expr '%' expr { $$ = makeOperatorNode(OP_MODULO, $1, $3); }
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
        printAST(ast_root);
        evaluateProgram(ast_root);
        printSymbolTable();
    }
    return result;
}
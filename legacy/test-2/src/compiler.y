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
    int int_value;
    float float_value;
    char *string;
    NODPTR node;
}

%token <int_value> NUM
%token <float_value> FLOAT_LIT
%token <string> VAR
%token DECL ENDDECL T_INT T_FLOAT WRITE BEG END
%token DO WHILE LT GT
%type <node> Prog Gdecl_sec Gdecl_list Gdecl Glist
%type <node> stmt_list statement_seq statement assign_stmt write_stmt expr
%type <node> do_while_stmt
%type <node> var_expr

%left '+' '-'
%left '*' '/' '%'
%nonassoc LT GT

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
    T_INT Glist ';' { 
        NODPTR temp = $2;
        while (temp != NULL) {
            temp->data_type = TYPE_INTEGER;
            temp = temp->right;
        }
        $$ = $2; 
    }
    | T_FLOAT Glist ';' { 
    NODPTR temp = $2;
    while (temp != NULL) {
        temp->data_type = TYPE_FLOAT;
        temp = temp->right;
    }
    $$ = $2; 
    }
    ;

Glist: 
    VAR { $$ = makeIdentifierNode($1); free($1); }
    | VAR '[' NUM ']' { 
        $$ = make2DArrayNode($1, $3, 1); // 1D array treated as [n][1]
        free($1);
    }
    | VAR '[' NUM ']' '[' NUM ']' { 
        $$ = make2DArrayNode($1, $3, $6);
        free($1);
    }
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
    | Glist ',' VAR '[' NUM ']' { 
        NODPTR newVar = make2DArrayNode($3, $5, 1); // 1D array
        if ($1 == NULL) $$ = newVar;
        else {
            NODPTR temp = $1;
            while (temp->right) temp = temp->right;
            temp->right = newVar;
            $$ = $1;
        }
        free($3);
    }
    | Glist ',' VAR '[' NUM ']' '[' NUM ']' { 
        NODPTR newVar = make2DArrayNode($3, $5, $8); // 2D array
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
    BEG statement_seq END { $$ = $2; }
    ;

statement_seq:
    statement { $$ = $1; }
    | statement_seq statement { 
        NODPTR temp = $1;
        while (temp->next) temp = temp->next;
        temp->next = $2;
        $$ = $1;
    }
    ;

statement: 
    assign_stmt ';' { $$ = $1; }
    | write_stmt ';' { $$ = $1; }
    | do_while_stmt { $$ = $1; }
    ;

assign_stmt: 
    var_expr '=' expr { 
        $$ = makeAssignNode($1, $3); 
    }
    ;

write_stmt: 
    WRITE '(' expr ')' { $$ = makeWriteNode($3); }
    ;

do_while_stmt:
    DO '{' statement_seq '}' WHILE '(' expr ')' ';' {
        $$ = makeDoWhileNode($3, $7);
    }
    ;

expr: 
    NUM { $$ = makeNumberNode($1); }
    | FLOAT_LIT { $$ = makeFloatNode($1); }
    | var_expr { $$ = $1; }
    | expr '+' expr { $$ = makeOperatorNode(OP_PLUS, $1, $3); }
    | expr '-' expr { $$ = makeOperatorNode(OP_MINUS, $1, $3); }
    | expr '*' expr { $$ = makeOperatorNode(OP_MULTIPLY, $1, $3); }
    | expr '/' expr { $$ = makeOperatorNode(OP_DIVIDE, $1, $3); }
    | expr '%' expr { $$ = makeOperatorNode(OP_MODULO, $1, $3); }
    | expr LT expr { $$ = makeOperatorNode(OP_LESS_THAN, $1, $3); }
    | expr GT expr { $$ = makeOperatorNode(OP_GREATER_THAN, $1, $3); }
    | '(' expr ')' { $$ = $2; }
    ;

var_expr:
    VAR { $$ = makeIdentifierNode($1); free($1); }
    | VAR '[' expr ']' { 
        $$ = make2DArrayAccessNode($1, $3, NULL); 
        free($1);
    }
    | VAR '[' expr ']' '[' expr ']' { 
        $$ = make2DArrayAccessNode($1, $3, $6); 
        free($1);
    }
    ;

%%

void yyerror(char *s) {
    fprintf(stderr, "Error: %s at line %d\n", s, yylineno);
}

int main() {
    printf("Starting compilation...\n");
    resetSymbolTable(); // Reset symbol table before parsing
    int result = yyparse();
    if(result == 0 && ast_root != NULL) {
        // Add this line to process declarations
        if (ast_root->left && ast_root->left->type == AST_DECLARATION) {
            processDeclarations(ast_root->left->left);
        }
        printAST(ast_root);
        printSymbolTable();
    }
    return result;
}

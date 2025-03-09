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


// Glist: 
//     VAR { $$ = makeIdentifierNode($1); free($1); }
//     | VAR array_dims { 
//         $$ = makeArrayNode($1, $2);
//         free($1); 
//     }
//     | Glist ',' VAR { 
//         NODPTR newVar = makeIdentifierNode($3);
//         if ($1 == NULL) $$ = newVar;
//         else {
//             NODPTR temp = $1;
//             while (temp->right) temp = temp->right;
//             temp->right = newVar;
//             $$ = $1;
//         }
//         free($3);
//     }
//     | Glist ',' VAR array_dims { 
//         NODPTR newVar = makeArrayNode($3, $4);
//         if ($1 == NULL) $$ = newVar;
//         else {
//             NODPTR temp = $1;
//             while (temp->right) temp = temp->right;
//             temp->right = newVar;
//             $$ = $1;
//         }
//         free($3);
//     }
//     ;

// array_dims:
//     '[' NUM ']' { 
//         NODPTR node = createNode(AST_NUMBER);
//         node->value = $2;
//         $$ = node;
//     }
//     | array_dims '[' NUM ']' {
//         NODPTR node = createNode(AST_NUMBER);
//         node->value = $3;
//         node->right = $1;
//         $$ = node;
//     }
//     ;
// var_expr:
//     VAR { $$ = makeIdentifierNode($1); free($1); }
//     | VAR '[' expr ']' { 
//         $$ = makeArrayAccessNode($1, $3, NULL);
//         free($1);
//     }
//     | VAR '[' expr ']' '[' expr ']' { 
//         $$ = makeArrayAccessNode($1, $3, $6);
//         free($1);
//     }
//     ;


//In lexer file: 

// "["                 { return '['; }
// "]"                 { return ']'; }

// Add these to your tnode struct:
// int is_array;       // Flag to indicate if this is an array
// int *dimensions;    // Array dimensions (e.g., [3][4])
// int dim_count;      // Number of dimensions

// And add this to your Symbol struct:
// int is_array;       // Flag to indicate if this is an array
// int *dimensions;    // Array dimensions
// int dim_count;      // Number of dimensions
// int *array_data;    // Pointer to store array values






// %{	
// 	#include <stdio.h>
// #define YYSTYPE double
// 	int yylex();
// 	void yyerror( char* );
//         int i;	
// %}

// %token BEG END
// %token T_INT T_BOOL
// %token READ WRITE
// %token DECL ENDDECL
// %token VAR NUM
// %token IF THEN ELSE ENDIF
// %token LOGICAL_AND LOGICAL_NOT LOGICAL_OR
// %token EQUALEQUAL LESSTHANOREQUAL GREATERTHANOREQUAL NOTEQUAL
// %token WHILE DO ENDWHILE FOR 
// %token T F 
// %token MAIN RETURN


// %left '<' '>'
// %left EQUALEQUAL LESSTHANOREQUAL GREATERTHANOREQUAL NOTEQUAL
// %left '+' '-'
// %left '*' '/'
// %left '%'
// %left LOGICAL_AND LOGICAL_OR
// %left LOGICAL_NOT
// %%

// 	Prog	:	Gdecl_sec Fdef_sec MainBlock
// 		;
		
// 	Gdecl_sec:	DECL Gdecl_list ENDDECL{}
// 		;
		
// 	Gdecl_list: 
// 		| 	Gdecl Gdecl_list
// 		;
		
// 	Gdecl 	:	ret_type Glist ';'
// 		;
		
// 	ret_type:	T_INT		{ }
// 		;
		
// 	Glist 	:	Gid
// 		| 	func 
// 		|	Gid ',' Glist 
// 		|	func ',' Glist
// 		;
	
// 	Gid	:	VAR		{ 				}
// 		|	Gid '[' NUM ']'	{                                                   }

// 		;
		
// 	func 	:	VAR '(' arg_list ')' 					{ 					}
// 		;
			
// 	arg_list:	
// 		|	arg_list1
// 		;
		
// 	arg_list1:	arg_list1 ';' arg
// 		|	arg
// 		;
		
// 	arg 	:	arg_type var_list	
// 		;
		
// 	arg_type:	T_INT		 {  }
// 		;

// 	var_list:	VAR 		 { }
// 		|	VAR ',' var_list { 	}
// 		;
		
// 	Fdef_sec:	
// 		|	Fdef_sec Fdef
// 		;
		
// 	Fdef	:	func_ret_type func_name '(' FargList ')' '{' Ldecl_sec BEG stmt_list ret_stmt END '}'	{	 				}
// 		;
		
// 	func_ret_type:	T_INT		{ }
// 		;
			
// 	func_name:	VAR		{ 					}
// 		;
		
// 	FargList:	arg_list	{ 					}
// 		;

// 	ret_stmt:	RETURN expr ';'	{ 					}
// 		;
			
// 	MainBlock: 	func_ret_type main '('')''{' Ldecl_sec BEG stmt_list ret_stmt END  '}'		{ 				  	  }
					  
// 		;
		
// 	main	:	MAIN		{ 					}
// 		;
		
// 	Ldecl_sec:	DECL Ldecl_list ENDDECL	{}
// 		;

// 	Ldecl_list:		
// 		|	Ldecl Ldecl_list
// 		;

// 	Ldecl	:	type Lid_list ';'		
// 		;

// 	type	:	T_INT			{ }
// 		;

// 	Lid_list:	Lid
// 		|	Lid ',' Lid_list
// 		;
		
// 	Lid	:	VAR			{ 						}
// 		;

// 	stmt_list:	/* NULL */		{  }
// 		|	statement stmt_list	{						}
// 		|	error ';' 		{  }
// 		;

// 	statement:	assign_stmt  ';'		{ 							 }
// 		|	read_stmt ';'		{ }
// 		|	write_stmt ';'		{ }
// 		|	cond_stmt 		{ }
// 		|	func_stmt ';'		{ }
// 		;

// 	read_stmt:	READ '(' var_expr ')' {						 }
// 		;

// 	write_stmt:	WRITE '(' expr ')' 	{  }
// 		 | WRITE '(''"' str_expr '"'')'      { }

// 		;
	
// 	assign_stmt:	var_expr '=' expr 	{ 						}
// 		;

// 	cond_stmt:	IF expr THEN stmt_list ENDIF 	{ 						}
// 		|	IF expr THEN stmt_list ELSE stmt_list ENDIF 	{ 						}
// 	        |    FOR '(' assign_stmt  ';'  expr ';'  assign_stmt ')' '{' stmt_list '}'                                             {                                                 }
// 		;
	
// 	func_stmt:	func_call 		{ 						}
// 		;
		
// 	func_call:	VAR '(' param_list ')'	{ 						   }
// 		;
		
// 	param_list:				
// 		|	param_list1		
// 		;
		
// 	param_list1:	para			
// 		|	para ',' param_list1	
// 		;

// 	para	:	expr			{ 						}
// 		;

// 	expr	:	NUM 			{ 			}
// 		|	'-' NUM			{  						   }
// 		|	var_expr		{ 			}
// 		|	T			{ 						  	}
// 		|	F			{ 	}
// 		|	'(' expr ')'		{  			}

// 		|	expr '+' expr 		{ 						}
// 		|	expr '-' expr	 	{ 						}
// 		|	expr '*' expr 		{ 			}
// 		|	expr '/' expr 		{ 					}
// 		|	expr '%' expr 		{ 						}
// 		|	expr '<' expr		{ 						}
// 		|	expr '>' expr		{ 						}
// 		|	expr GREATERTHANOREQUAL expr				{ 						}
// 		|	expr LESSTHANOREQUAL expr	{  						}
// 		|	expr NOTEQUAL expr			{ 						}
// 		|	expr EQUALEQUAL expr	{ 						}
// 		|	LOGICAL_NOT expr	{ 						}
// 		|	expr LOGICAL_AND expr	{ 						}
// 		|	expr LOGICAL_OR expr	{ 						}
// 		|	func_call		{  }

// 		;
// 	str_expr :  VAR                       {}
//                   | str_expr VAR   { }
//                 ;
	
// 	var_expr:	VAR	{ 				  }
// 		|	var_expr '[' expr ']'	{                                                 }
// 		;
// %%
// void yyerror ( char  *s) {
//    fprintf (stderr, "%s\n", s);
//  }

// main(){
// yyparse();
// }



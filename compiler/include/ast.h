/* ast.h */
#ifndef AST_H
#define AST_H

typedef enum
{
    AST_PROGRAM,
    AST_DECLARATION,
    AST_ASSIGNMENT,
    AST_WRITE,
    AST_OPERATOR,
    AST_IDENTIFIER,
    AST_NUMBER
} ASTNodeType;

typedef enum
{
    OP_PLUS,
    OP_MINUS,
    OP_MULTIPLY,
    OP_DIVIDE,
    OP_MODULO,
    OP_ASSIGN,
    OP_NONE
} OperatorType;

typedef struct tnode
{
    ASTNodeType type;
    OperatorType op;
    int value;
    char *name;
    struct tnode *left;
    struct tnode *right;
    struct tnode *next;
} *NODPTR;

typedef struct
{
    char *name;
    int value;
    int isDeclared;
} Symbol;

NODPTR createNode(ASTNodeType type);
NODPTR makeNumberNode(int value);
NODPTR makeIdentifierNode(char *name);
NODPTR makeOperatorNode(OperatorType op, NODPTR left, NODPTR right);
NODPTR makeAssignNode(NODPTR left, NODPTR right);
NODPTR makeWriteNode(NODPTR expr);
NODPTR makeStmtList(NODPTR stmt, NODPTR next);
void printAST(NODPTR root);
void evaluateProgram(NODPTR root);
void printSymbolTable(void);
NODPTR makeDeclarationNode(NODPTR varlist);

#endif
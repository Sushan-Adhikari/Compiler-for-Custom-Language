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
    AST_NUMBER,
    AST_ARRAY,
    AST_ARRAY_ACCESS,
    AST_IF,
    AST_FOR,
    AST_BREAK
} ASTNodeType;

typedef enum
{
    OP_PLUS,
    OP_MINUS,
    OP_MULTIPLY,
    OP_DIVIDE,
    OP_MODULO,
    OP_ASSIGN,
    OP_LESS_THAN,
    OP_GREATER_THAN,
    OP_EQUAL,
    OP_NOT_EQUAL,
    OP_LESS_EQUAL,
    OP_GREATER_EQUAL,
    OP_NONE
} OperatorType;

typedef struct tnode
{
    ASTNodeType type;
    OperatorType op;
    int value;
    char *name;
    int size; // For arrays
    struct tnode *left;
    struct tnode *right;
    struct tnode *next;
    struct tnode *third;  // For if-else and for loops
    struct tnode *fourth; // For for loops
} *NODPTR;

typedef struct
{
    char *name;
    int *values; // Array of values for arrays
    int size;    // Size for arrays
    int isDeclared;
    int isArray;
} Symbol;

NODPTR createNode(ASTNodeType type);
NODPTR makeNumberNode(int value);
NODPTR makeIdentifierNode(char *name);
NODPTR makeOperatorNode(OperatorType op, NODPTR left, NODPTR right);
NODPTR makeAssignNode(NODPTR left, NODPTR right);
NODPTR makeWriteNode(NODPTR expr);
NODPTR makeArrayNode(char *name, int size);
NODPTR makeArrayAccessNode(char *name, NODPTR index);
NODPTR makeIfNode(NODPTR condition, NODPTR thenStmt, NODPTR elseStmt);
NODPTR makeForNode(NODPTR init, NODPTR condition, NODPTR update, NODPTR body);
NODPTR makeStmtList(NODPTR stmt, NODPTR next);
void printAST(NODPTR root);
void evaluateProgram(NODPTR root);
void printSymbolTable(void);
NODPTR makeDeclarationNode(NODPTR varlist);

#endif
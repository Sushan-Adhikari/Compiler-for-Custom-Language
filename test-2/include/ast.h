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
    AST_FLOAT,
    AST_ARRAY,
    AST_ARRAY_ACCESS,
    AST_IF,
    AST_FOR,
    AST_DOWHILE,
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

typedef enum
{
    TYPE_INT,
    TYPE_FLOAT
} DataType;

typedef struct tnode
{
    ASTNodeType type;
    OperatorType op;
    int value;
    float float_value;
    char *name;
    DataType data_type;
    int size;
    int dim_count;
    int dimensions[2]; // For 2D arrays - dimensions[0] = rows, dimensions[1] = cols
    struct tnode *left;
    struct tnode *right;
    struct tnode *next;
    struct tnode *third;
    struct tnode *fourth;
} *NODPTR;

typedef struct
{
    char *name;
    DataType data_type;
    int value;
    float float_value;
    int isDeclared;
    int isArray;
    int size;
    int dim_count;
    int dimensions[2];
    union
    {
        int *int_values;
        float *float_values;
    } values;
} Symbol;

NODPTR createNode(ASTNodeType type);
NODPTR makeNumberNode(int value);
NODPTR makeFloatNode(float value);
NODPTR makeIdentifierNode(char *name);
NODPTR makeOperatorNode(OperatorType op, NODPTR left, NODPTR right);
NODPTR makeAssignNode(NODPTR left, NODPTR right);
NODPTR makeWriteNode(NODPTR expr);
NODPTR makeArrayNode(char *name, int dim1, int dim2);
NODPTR makeArrayAccessNode(char *name, NODPTR index1, NODPTR index2);
NODPTR makeIfNode(NODPTR condition, NODPTR thenStmt, NODPTR elseStmt);
NODPTR makeForNode(NODPTR init, NODPTR condition, NODPTR update, NODPTR body);
NODPTR makeDoWhileNode(NODPTR body, NODPTR condition);
NODPTR makeStmtList(NODPTR stmt, NODPTR next);
NODPTR makeDeclarationNode(NODPTR varlist, DataType type);

void printAST(NODPTR root);
void evaluateProgram(NODPTR root);
void printSymbolTable(void);
int findSymbol(char *name);

#endif
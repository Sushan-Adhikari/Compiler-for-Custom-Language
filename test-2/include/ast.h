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
    AST_FLOAT, // New: For float literals
    AST_ARRAY,
    AST_ARRAY_ACCESS,
    AST_IF,
    AST_FOR,
    AST_DO_WHILE, // New: For do-while loops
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
    TYPE_INTEGER,
    TYPE_FLOAT // New: For float data type
} DataType;

typedef struct tnode
{
    ASTNodeType type;
    OperatorType op;
    int value;
    float float_value; // New: For float values
    char *name;
    DataType data_type; // New: For variable/literal data type
    int size;           // For array size (first dimension)
    int size2;          // New: For second dimension in 2D arrays
    struct tnode *left;
    struct tnode *right;
    struct tnode *next;
    struct tnode *third;  // For if-else, do-while
    struct tnode *fourth; // For for-loop
} *NODPTR;

typedef struct
{
    char *name;
    int value;
    float float_value; // New: For float values
    int isDeclared;
    int isArray;
    DataType data_type; // New: Data type for variables
    int size;           // First dimension for arrays
    int size2;          // Second dimension for 2D arrays
    union
    {
        int *int_values;     // For integer arrays
        float *float_values; // For float arrays
    } values;
} Symbol;

NODPTR createNode(ASTNodeType type);
NODPTR makeNumberNode(int value);
NODPTR makeFloatNode(float value); // New: For float literals
NODPTR makeIdentifierNode(char *name);
NODPTR makeOperatorNode(OperatorType op, NODPTR left, NODPTR right);
NODPTR makeAssignNode(NODPTR left, NODPTR right);
NODPTR makeWriteNode(NODPTR expr);
NODPTR makeArrayNode(char *name, int size);
NODPTR make2DArrayNode(char *name, int size1, int size2); // New: For 2D arrays
NODPTR makeArrayAccessNode(char *name, NODPTR index);
NODPTR make2DArrayAccessNode(char *name, NODPTR index1, NODPTR index2); // New: For 2D array access
NODPTR makeIfNode(NODPTR condition, NODPTR thenStmt, NODPTR elseStmt);
NODPTR makeForNode(NODPTR init, NODPTR condition, NODPTR update, NODPTR body);
NODPTR makeDoWhileNode(NODPTR body, NODPTR condition); // New: For do-while loops
NODPTR makeStmtList(NODPTR stmt, NODPTR next);
NODPTR makeDeclarationNode(NODPTR varlist);

void printAST(NODPTR root);
void evaluateProgram(NODPTR root);
void printSymbolTable(void);

#endif
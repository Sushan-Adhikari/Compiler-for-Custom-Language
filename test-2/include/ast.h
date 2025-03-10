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
    AST_FLOAT,           // New: For float literals
    AST_ARRAY_ACCESS_2D, // New: For 2D array access
    AST_DO_WHILE         // New: For do-while loop
} ASTNodeType;

typedef enum
{
    OP_PLUS,
    OP_MINUS,
    OP_MULTIPLY,
    OP_DIVIDE,
    OP_MODULO,
    OP_ASSIGN,
    OP_LESS_THAN,     // For do-while condition
    OP_GREATER_THAN,  // For do-while condition
    OP_EQUAL,         // For do-while condition
    OP_NOT_EQUAL,     // For do-while condition
    OP_LESS_EQUAL,    // For do-while condition
    OP_GREATER_EQUAL, // For do-while condition
    OP_NONE
} OperatorType;

typedef enum
{
    TYPE_INTEGER,
    TYPE_FLOAT
} DataType;

typedef struct tnode
{
    ASTNodeType type;
    OperatorType op;
    int value;
    float float_value; // New: For float values
    char *name;
    DataType data_type; // New: To track variable type
    struct tnode *left;
    struct tnode *right;
    struct tnode *next;
    struct tnode *third; // Used for additional array dimension or do-while
    int dimensions[2];   // New: For 2D arrays [rows][cols]
} *NODPTR;

typedef struct
{
    char *name;
    int value;
    float float_value; // New: For float values
    int isDeclared;
    int isArray;
    int dimensions[2];  // New: For 2D arrays [rows][cols]
    int is2DArray;      // New: Flag for 2D arrays
    DataType data_type; // New: To track variable type
    union
    {
        int *int_values;
        float *float_values;
    } values; // Modified to handle float and int arrays
} Symbol;

// Node creation functions
NODPTR createNode(ASTNodeType type);
NODPTR makeNumberNode(int value);
NODPTR makeFloatNode(float value); // New: For float literals
NODPTR makeIdentifierNode(char *name);
NODPTR makeOperatorNode(OperatorType op, NODPTR left, NODPTR right);
NODPTR makeAssignNode(NODPTR left, NODPTR right);
NODPTR makeWriteNode(NODPTR expr);
NODPTR makeStmtList(NODPTR stmt, NODPTR next);
NODPTR makeDeclarationNode(NODPTR varlist);
NODPTR make2DArrayNode(char *name, int rows, int cols);                       // New: For 2D array declarations
NODPTR make2DArrayAccessNode(char *name, NODPTR row_index, NODPTR col_index); // New: For 2D array access
NODPTR makeDoWhileNode(NODPTR body, NODPTR condition);                        // New: For do-while loops

// Processing functions
void processDeclarations(NODPTR node);
void printAST(NODPTR root);
void evaluateProgram(NODPTR root);
void printSymbolTable(void);
void resetSymbolTable();

#endif
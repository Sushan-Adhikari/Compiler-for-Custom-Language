/* ast.h */
#ifndef AST_H
#define AST_H

typedef enum
{
    AST_PROGRAM,
    AST_DECLARATION,
    AST_ASSIGNMENT,
    AST_WRITE,
    AST_READ,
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
    int offset; // Add this field for stack offset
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

// Add to ast.h
// Add this function prototype
NODPTR makeReadNode(NODPTR var_list);

int findSymbol(char *name);

// Function to generate MIPS code for the entire AST
void generateMIPSCode(NODPTR root, FILE *output);

// Function to generate code for an expression
int generateExpression(NODPTR node, FILE *output);

// Function to generate code for an assignment
void generateAssignment(NODPTR left, NODPTR right, FILE *output);

// Function to count items in a list
int countListItems(NODPTR list);

// Function to generate code for a read statement
void generateRead(NODPTR var_list, FILE *output);

// Function to generate code for a write statement
void generateWrite(NODPTR expr_list, FILE *output);

// Function to generate code for an if statement
void generateIf(NODPTR node, FILE *output);

// Function to generate code for a for loop
void generateFor(NODPTR node, FILE *output);

// Function to generate code for a single statement
void generateStatement(NODPTR node, FILE *output);

void generateBreak(FILE *output);

void debugMIPS(const char *message, FILE *output);

void initFormatStrings(FILE *output);

#endif
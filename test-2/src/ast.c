#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../include/ast.h"

#define MAX_SYMBOLS 100
#define MAX_ARRAY_SIZE 1000

// Symbol table for storing variables and arrays
Symbol symbolTable[MAX_SYMBOLS];
int symbolCount = 0;

// Create a new AST node with the specified type
NODPTR createNode(ASTNodeType type)
{
    NODPTR node = (NODPTR)malloc(sizeof(struct tnode));
    if (node == NULL)
    {
        fprintf(stderr, "Memory allocation failed\n");
        exit(1);
    }
    node->type = type;
    node->op = OP_NONE;
    node->value = 0;
    node->float_value = 0.0;
    node->name = NULL;
    node->data_type = TYPE_INTEGER; // Default to integer
    node->left = NULL;
    node->right = NULL;
    node->next = NULL;
    node->third = NULL;
    node->dimensions[0] = 0;
    node->dimensions[1] = 0;
    return node;
}

// Create a number node with the given integer value
NODPTR makeNumberNode(int value)
{
    NODPTR node = createNode(AST_NUMBER);
    node->value = value;
    node->data_type = TYPE_INTEGER;
    return node;
}

// Create a float node with the given float value
NODPTR makeFloatNode(float value)
{
    NODPTR node = createNode(AST_FLOAT);
    node->float_value = value;
    node->data_type = TYPE_FLOAT;
    return node;
}

// Create an identifier node with the given name
NODPTR makeIdentifierNode(char *name)
{
    NODPTR node = createNode(AST_IDENTIFIER);
    node->name = strdup(name);
    return node;
}

// Create a 2D array node with the given name and dimensions
NODPTR make2DArrayNode(char *name, int rows, int cols)
{
    NODPTR node = createNode(AST_IDENTIFIER);
    node->name = strdup(name);
    node->dimensions[0] = rows;
    node->dimensions[1] = cols;
    return node;
}

// Create a 2D array access node
NODPTR make2DArrayAccessNode(char *name, NODPTR row_index, NODPTR col_index)
{
    NODPTR node = createNode(AST_ARRAY_ACCESS_2D);
    node->name = strdup(name);
    node->left = row_index;
    node->right = col_index;
    return node;
}

// Create an operator node with the given operator type, left and right operands
NODPTR makeOperatorNode(OperatorType op, NODPTR left, NODPTR right)
{
    NODPTR node = createNode(AST_OPERATOR);
    node->op = op;
    node->left = left;
    node->right = right;

    // Propagate data type
    if (left && left->data_type == TYPE_FLOAT || right && right->data_type == TYPE_FLOAT)
        node->data_type = TYPE_FLOAT;
    else
        node->data_type = TYPE_INTEGER;

    return node;
}

// Create an assignment node
NODPTR makeAssignNode(NODPTR left, NODPTR right)
{
    NODPTR node = createNode(AST_ASSIGNMENT);
    node->left = left;
    node->right = right;
    return node;
}

// Create a write node
NODPTR makeWriteNode(NODPTR expr)
{
    NODPTR node = createNode(AST_WRITE);
    node->left = expr;
    return node;
}

// Create a do-while node
NODPTR makeDoWhileNode(NODPTR body, NODPTR condition)
{
    NODPTR node = createNode(AST_DO_WHILE);
    node->left = body;       // Loop body
    node->right = condition; // Loop condition
    return node;
}

// Create a statement list node
NODPTR makeStmtList(NODPTR stmt, NODPTR next)
{
    if (stmt == NULL)
        return next;

    NODPTR temp = stmt;
    while (temp->next != NULL)
        temp = temp->next;
    temp->next = next;
    return stmt;
}

// Create a declaration node
NODPTR makeDeclarationNode(NODPTR varlist)
{
    NODPTR node = createNode(AST_DECLARATION);
    node->left = varlist;
    return node;
}

// Find a symbol in the symbol table
int findSymbol(char *name)
{
    for (int i = 0; i < symbolCount; i++)
    {
        if (strcmp(symbolTable[i].name, name) == 0)
        {
            return i;
        }
    }
    return -1;
}

// Add a new variable to the symbol table
void addVariable(char *name, DataType type)
{
    if (findSymbol(name) != -1)
    {
        fprintf(stderr, "Error: Variable '%s' already declared\n", name);
        return;
    }
    // // Check if variable already exists and just return if it does
    // if (findSymbol(name) != -1) {
    //     return;  // Skip without error message
    // }

    symbolTable[symbolCount].name = strdup(name);
    symbolTable[symbolCount].isDeclared = 1;
    symbolTable[symbolCount].isArray = 0;
    symbolTable[symbolCount].is2DArray = 0;
    symbolTable[symbolCount].data_type = type;

    if (type == TYPE_INTEGER)
    {
        symbolTable[symbolCount].values.int_values = (int *)malloc(sizeof(int));
        *(symbolTable[symbolCount].values.int_values) = 0;
    }
    else // TYPE_FLOAT
    {
        symbolTable[symbolCount].values.float_values = (float *)malloc(sizeof(float));
        *(symbolTable[symbolCount].values.float_values) = 0.0;
    }

    symbolCount++;
}

// Add a new 2D array to the symbol table
void add2DArray(char *name, int rows, int cols, DataType type)
{
    if (findSymbol(name) != -1)
    {
        fprintf(stderr, "Error: Variable '%s' already declared\n", name);
        return;
    }
    // if (findSymbol(name) != -1) {
    //     return;  // Skip without error message
    // }

    symbolTable[symbolCount].name = strdup(name);
    symbolTable[symbolCount].isDeclared = 1;
    symbolTable[symbolCount].isArray = 1;
    symbolTable[symbolCount].is2DArray = 1;
    symbolTable[symbolCount].dimensions[0] = rows;
    symbolTable[symbolCount].dimensions[1] = cols;
    symbolTable[symbolCount].data_type = type;

    int size = rows * cols;

    if (type == TYPE_INTEGER)
    {
        symbolTable[symbolCount].values.int_values = (int *)calloc(size, sizeof(int));
    }
    else // TYPE_FLOAT
    {
        symbolTable[symbolCount].values.float_values = (float *)calloc(size, sizeof(float));
    }

    symbolCount++;
}

// Process variable declarations
// void processDeclarations(NODPTR node)
// {
//     if (node == NULL)
//         return;

//     switch (node->type)
//     {
//     case AST_IDENTIFIER:
//         if (node->dimensions[0] > 0) // This is an array
//         {
//             if (node->dimensions[1] > 0) // 2D array
//                 add2DArray(node->name, node->dimensions[0], node->dimensions[1], node->data_type);
//             else // 1D array (treating as 2D array with one column)
//                 add2DArray(node->name, node->dimensions[0], 1, node->data_type);
//         }
//         else // Regular variable
//             addVariable(node->name, node->data_type);
//         break;

//     default:
//         break;
//     }

//     // Process siblings (other declarations)
//     if (node->right != NULL)
//         processDeclarations(node->right);
// }
void processDeclarations(NODPTR node)
{
    NODPTR current = node;

    // Iterate through linked list of declarations
    while (current != NULL)
    {
        if (current->type == AST_IDENTIFIER)
        {
            if (current->dimensions[0] > 0)
            {                                   // Array
                if (current->dimensions[1] > 0) // 2D array
                    add2DArray(current->name, current->dimensions[0], current->dimensions[1], current->data_type);
                else // 1D array
                    add2DArray(current->name, current->dimensions[0], 1, current->data_type);
            }
            else
            { // Regular variable
                addVariable(current->name, current->data_type);
            }
        }

        current = current->right; // Move to next declaration
    }
}

// Print indentation for the AST
void printIndent(int depth)
{
    for (int i = 0; i < depth; i++)
        printf("  ");
}

// Convert operator type to string
const char *operatorToString(OperatorType op)
{
    switch (op)
    {
    case OP_PLUS:
        return "ADD";
    case OP_MINUS:
        return "SUB";
    case OP_MULTIPLY:
        return "MUL";
    case OP_DIVIDE:
        return "DIV";
    case OP_MODULO:
        return "MOD";
    case OP_ASSIGN:
        return "ASSIGN";
    case OP_LESS_THAN:
        return "LT";
    case OP_GREATER_THAN:
        return "GT";
    case OP_EQUAL:
        return "EQ";
    case OP_NOT_EQUAL:
        return "NEQ";
    case OP_LESS_EQUAL:
        return "LE";
    case OP_GREATER_EQUAL:
        return "GE";
    case OP_NONE:
        return "NONE";
    }
    return "UNKNOWN";
}

// Print the AST recursively
void printASTNode(NODPTR node, int depth)
{
    if (node == NULL)
        return;

    printIndent(depth);

    switch (node->type)
    {
    case AST_PROGRAM:
        printf("PROGRAM\n");
        printASTNode(node->left, depth + 1);
        printASTNode(node->right, depth + 1);
        break;

    case AST_DECLARATION:
        printf("DECLARATIONS\n");
        printASTNode(node->left, depth + 1);
        break;

    case AST_IDENTIFIER:
        if (node->dimensions[0] > 0)
        {
            if (node->dimensions[1] > 1) // 2D array
                printf("ARRAY: %s[%d][%d]\n", node->name, node->dimensions[0], node->dimensions[1]);
            else // 1D array
                printf("ARRAY: %s[%d]\n", node->name, node->dimensions[0]);
        }
        else
        {
            printf("VAR: %s\n", node->name);
        }
        break;

    case AST_NUMBER:
        printf("INTEGER: %d\n", node->value);
        break;

    case AST_FLOAT:
        printf("FLOAT: %f\n", node->float_value);
        break;

    case AST_ARRAY_ACCESS_2D:
        printf("ARRAY_ACCESS: %s\n", node->name);
        printIndent(depth + 1);
        printf("ROW_INDEX:\n");
        printASTNode(node->left, depth + 2);
        if (node->right)
        {
            printIndent(depth + 1);
            printf("COL_INDEX:\n");
            printASTNode(node->right, depth + 2);
        }
        break;

    case AST_OPERATOR:
        printf("%s\n", operatorToString(node->op));
        printASTNode(node->left, depth + 1);
        printASTNode(node->right, depth + 1);
        break;

    case AST_ASSIGNMENT:
        printf("ASSIGN\n");
        printASTNode(node->left, depth + 1);
        printASTNode(node->right, depth + 1);
        break;

    case AST_WRITE:
        printf("WRITE\n");
        printASTNode(node->left, depth + 1);
        break;

    case AST_DO_WHILE:
        printf("DO_WHILE\n");
        printIndent(depth + 1);
        printf("BODY:\n");
        printASTNode(node->left, depth + 2);
        printIndent(depth + 1);
        printf("CONDITION:\n");
        printASTNode(node->right, depth + 2);
        break;

    default:
        printf("UNKNOWN NODE TYPE\n");
        break;
    }

    // Print next statement in the list
    if (node->next != NULL)
    {
        printASTNode(node->next, depth);
    }
}

// Print the entire AST
void printAST(NODPTR root)
{
    if (root == NULL)
    {
        printf("Empty AST\n");
        return;
    }

    printf("\n--- Abstract Syntax Tree ---\n");
    printASTNode(root, 0);
}

// Print the symbol table
void printSymbolTable()
{
    printf("\n--- Symbol Table ---\n");
    printf("%-15s %-15s %-20s %s\n", "Name", "Type", "Size/Dimensions", "Value");
    printf("-----------------------------------------------------------------------------\n");

    for (int i = 0; i < symbolCount; i++)
    {
        Symbol *sym = &symbolTable[i];
        char type_str[20];

        // Determine type string
        if (sym->data_type == TYPE_INTEGER)
        {
            strcpy(type_str, "integer");
        }
        else
        {
            strcpy(type_str, "float");
        }

        if (sym->isArray)
        {
            if (sym->is2DArray)
            {
                // 2D array
                printf("%-15s %-15s [%d][%d]",
                       sym->name, type_str, sym->dimensions[0], sym->dimensions[1]);

                // Only print a sample of values to avoid cluttering output
                if (sym->data_type == TYPE_INTEGER)
                {
                    printf("               Sample: %d, %d, ...\n",
                           sym->values.int_values[0],
                           sym->dimensions[1] > 1 ? sym->values.int_values[1] : 0);
                }
                else
                {
                    printf("               Sample: %.2f, %.2f, ...\n",
                           sym->values.float_values[0],
                           sym->dimensions[1] > 1 ? sym->values.float_values[1] : 0.0);
                }
            }
            else
            {
                // 1D array
                printf("%-15s %-15s [%d]", sym->name, type_str, sym->dimensions[0]);

                if (sym->data_type == TYPE_INTEGER)
                {
                    printf("                    Sample: %d, ...\n", sym->values.int_values[0]);
                }
                else
                {
                    printf("                    Sample: %.2f, ...\n", sym->values.float_values[0]);
                }
            }
        }
        else
        {
            // Regular variable
            if (sym->data_type == TYPE_INTEGER)
            {
                printf("%-15s %-15s %-20s %d\n",
                       sym->name, type_str, "-", *(sym->values.int_values));
            }
            else
            {
                printf("%-15s %-15s %-20s %.2f\n",
                       sym->name, type_str, "-", *(sym->values.float_values));
            }
        }
    }
}

// Evaluate the entire program
void evaluateProgram(NODPTR root)
{
    if (root == NULL || root->type != AST_PROGRAM)
    {
        fprintf(stderr, "Error: Invalid program tree\n");
        return;
    }

    // Process declarations
    if (root->left != NULL && root->left->type == AST_DECLARATION)
    {
        processDeclarations(root->left->left);
    }

    // We're not required to execute the program for this assignment
    printf("\nProgram parsed successfully. Symbol table and AST printed above.\n");
}

// Reset symbol table
void resetSymbolTable()
{
    for (int i = 0; i < symbolCount; i++)
    {
        free(symbolTable[i].name);

        if (symbolTable[i].isArray)
        {
            if (symbolTable[i].data_type == TYPE_INTEGER)
                free(symbolTable[i].values.int_values);
            else
                free(symbolTable[i].values.float_values);
        }
        else
        {
            if (symbolTable[i].data_type == TYPE_INTEGER)
                free(symbolTable[i].values.int_values);
            else
                free(symbolTable[i].values.float_values);
        }
    }
    symbolCount = 0;
}
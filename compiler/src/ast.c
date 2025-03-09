#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../include/ast.h"

#define MAX_SYMBOLS 100
#define MAX_ARRAY_SIZE 1000

// Symbol table for storing variables and arrays
Symbol symbolTable[MAX_SYMBOLS];
int symbolCount = 0;
int inLoop = 0;           // Flag to check if we're inside a loop for break statements
int breakEncountered = 0; // Flag to check if break was executed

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
    node->name = NULL;
    node->size = 0;
    node->left = NULL;
    node->right = NULL;
    node->next = NULL;
    node->third = NULL;
    node->fourth = NULL;
    return node;
}
// Need to add in ast.c
//  NODPTR makeArrayNode(char *name, NODPTR dimensions) {
//      NODPTR node = createNode(AST_IDENTIFIER);
//      node->name = strdup(name);
//      node->is_array = 1;

//     // Count dimensions and collect sizes
//     int count = 0;
//     NODPTR temp = dimensions;
//     while (temp) {
//         count++;
//         temp = temp->right;
//     }

//     node->dim_count = count;
//     node->dimensions = (int*)malloc(count * sizeof(int));

//     // Fill dimensions array in reverse (to match C order)
//     temp = dimensions;
//     for (int i = count - 1; i >= 0; i--) {
//         node->dimensions[i] = temp->value;
//         temp = temp->right;
//     }

//     // Add to symbol table
//     if (symbolCount < MAX_SYMBOLS) {
//         symbolTable[symbolCount].name = strdup(name);
//         symbolTable[symbolCount].is_array = 1;
//         symbolTable[symbolCount].dim_count = count;
//         symbolTable[symbolCount].dimensions = (int*)malloc(count * sizeof(int));

//         // Copy dimensions
//         memcpy(symbolTable[symbolCount].dimensions, node->dimensions, count * sizeof(int));

//         // Calculate total size and allocate memory
//         int total_size = 1;
//         for (int i = 0; i < count; i++) {
//             total_size *= node->dimensions[i];
//         }

//         symbolTable[symbolCount].array_data = (int*)calloc(total_size, sizeof(int));
//         symbolTable[symbolCount].isDeclared = 1;
//         symbolCount++;
//     }

//     return node;
// }

// NODPTR makeArrayAccessNode(char *name, NODPTR index1, NODPTR index2) {
//     NODPTR node = createNode(AST_IDENTIFIER);
//     node->name = strdup(name);
//     node->is_array = 1;
//     node->left = index1;  // First dimension index
//     node->right = index2; // Second dimension index (may be NULL for 1D array)
//     return node;
// }

// Create a number node with the given value
NODPTR makeNumberNode(int value)
{
    NODPTR node = createNode(AST_NUMBER);
    node->value = value;
    return node;
}

// Create an identifier node with the given name
NODPTR makeIdentifierNode(char *name)
{
    NODPTR node = createNode(AST_IDENTIFIER);
    node->name = strdup(name);
    return node;
}

// Create an operator node with the given operator type, left and right operands
NODPTR makeOperatorNode(OperatorType op, NODPTR left, NODPTR right)
{
    NODPTR node = createNode(AST_OPERATOR);
    node->op = op;
    node->left = left;
    node->right = right;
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

// Create an array node with the given name and size
NODPTR makeArrayNode(char *name, int size)
{
    NODPTR node = createNode(AST_ARRAY);
    node->name = strdup(name);
    node->size = size;
    return node;
}

// Create an array access node
NODPTR makeArrayAccessNode(char *name, NODPTR index)
{
    NODPTR node = createNode(AST_ARRAY_ACCESS);
    node->name = strdup(name);
    node->left = index;
    return node;
}

// Create an if-else node
NODPTR makeIfNode(NODPTR condition, NODPTR thenStmt, NODPTR elseStmt)
{
    NODPTR node = createNode(AST_IF);
    node->left = condition;
    node->right = thenStmt;
    node->third = elseStmt;
    return node;
}

// Create a for loop node
NODPTR makeForNode(NODPTR init, NODPTR condition, NODPTR update, NODPTR body)
{
    NODPTR node = createNode(AST_FOR);
    node->left = init;
    node->right = condition;
    node->third = update;
    node->fourth = body;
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

// Add a new symbol to the symbol table
void addSymbol(char *name, int size)
{
    if (findSymbol(name) != -1)
    {
        fprintf(stderr, "Error: Variable '%s' already declared\n", name);
        return;
    }

    symbolTable[symbolCount].name = strdup(name);
    symbolTable[symbolCount].isDeclared = 1;

    if (size > 0)
    {
        symbolTable[symbolCount].isArray = 1;
        symbolTable[symbolCount].size = size;
        symbolTable[symbolCount].values = (int *)malloc(size * sizeof(int));
        for (int i = 0; i < size; i++)
        {
            symbolTable[symbolCount].values[i] = 0; // Initialize array elements to 0
        }
    }
    else
    {
        symbolTable[symbolCount].isArray = 0;
        symbolTable[symbolCount].size = 0;
        symbolTable[symbolCount].values = (int *)malloc(sizeof(int));
        *(symbolTable[symbolCount].values) = 0; // Initialize variable to 0
    }

    symbolCount++;
}

// Evaluate an expression
int evaluateExpr(NODPTR node)
{
    if (node == NULL)
        return 0;

    switch (node->type)
    {
    case AST_NUMBER:
        return node->value;

    case AST_IDENTIFIER:
    {
        int symIndex = findSymbol(node->name);
        if (symIndex == -1)
        {
            fprintf(stderr, "Error: Undefined variable '%s'\n", node->name);
            return 0;
        }
        if (symbolTable[symIndex].isArray)
        {
            fprintf(stderr, "Error: Cannot use array '%s' without index\n", node->name);
            return 0;
        }
        return *(symbolTable[symIndex].values);
    }

    case AST_ARRAY_ACCESS:
    {
        int symIndex = findSymbol(node->name);
        if (symIndex == -1)
        {
            fprintf(stderr, "Error: Undefined array '%s'\n", node->name);
            return 0;
        }
        if (!symbolTable[symIndex].isArray)
        {
            fprintf(stderr, "Error: '%s' is not an array\n", node->name);
            return 0;
        }

        int index = evaluateExpr(node->left);
        if (index < 0 || index >= symbolTable[symIndex].size)
        {
            fprintf(stderr, "Error: Index %d out of bounds for array '%s'\n", index, node->name);
            return 0;
        }

        return symbolTable[symIndex].values[index];
    }

    case AST_OPERATOR:
        switch (node->op)
        {
        case OP_PLUS:
            return evaluateExpr(node->left) + evaluateExpr(node->right);
        case OP_MINUS:
            return evaluateExpr(node->left) - evaluateExpr(node->right);
        case OP_MULTIPLY:
            return evaluateExpr(node->left) * evaluateExpr(node->right);
        case OP_DIVIDE:
        {
            int divisor = evaluateExpr(node->right);
            if (divisor == 0)
            {
                fprintf(stderr, "Error: Division by zero\n");
                return 0;
            }
            return evaluateExpr(node->left) / divisor;
        }
        case OP_MODULO:
        {
            int divisor = evaluateExpr(node->right);
            if (divisor == 0)
            {
                fprintf(stderr, "Error: Modulo by zero\n");
                return 0;
            }
            return evaluateExpr(node->left) % divisor;
        }
        case OP_LESS_THAN:
            return evaluateExpr(node->left) < evaluateExpr(node->right);
        case OP_GREATER_THAN:
            return evaluateExpr(node->left) > evaluateExpr(node->right);
        case OP_EQUAL:
            return evaluateExpr(node->left) == evaluateExpr(node->right);
        case OP_NOT_EQUAL:
            return evaluateExpr(node->left) != evaluateExpr(node->right);
        case OP_LESS_EQUAL:
            return evaluateExpr(node->left) <= evaluateExpr(node->right);
        case OP_GREATER_EQUAL:
            return evaluateExpr(node->left) >= evaluateExpr(node->right);
        case OP_ASSIGN:
        case OP_NONE:
        default:
            fprintf(stderr, "Error: Unknown operator\n");
            return 0;
        }

    case AST_PROGRAM:
    case AST_DECLARATION:
    case AST_ASSIGNMENT:
    case AST_WRITE:
    case AST_ARRAY:
    case AST_IF:
    case AST_FOR:
    case AST_BREAK:
    default:
        fprintf(stderr, "Error: Invalid expression node type\n");
        return 0;
    }
}
// For evaluateexpr
//  case AST_IDENTIFIER:
//  {
//      if (root->is_array) {
//          // Array access
//          int idx1 = evaluateExpr(root->left);
//          int idx2 = root->right ? evaluateExpr(root->right) : 0;

//         for (int i = 0; i < symbolCount; i++) {
//             if (strcmp(symbolTable[i].name, root->name) == 0) {
//                 if (symbolTable[i].is_array) {
//                     if (root->right) { // 2D array
//                         int cols = symbolTable[i].dimensions[1];
//                         return symbolTable[i].array_data[idx1 * cols + idx2];
//                     } else { // 1D array
//                         return symbolTable[i].array_data[idx1];
//                     }
//                 }
//             }
//         }
//         fprintf(stderr, "Error: Undefined array %s\n", root->name);
//         exit(EXIT_FAILURE);
//     } else {
//         // Regular variable
//         for (int i = 0; i < symbolCount; i++) {
//             if (strcmp(symbolTable[i].name, root->name) == 0) {
//                 return symbolTable[i].value;
//             }
//         }
//         fprintf(stderr, "Error: Undefined variable %s\n", root->name);
//         exit(EXIT_FAILURE);
//     }
// }

// Assign a value to a variable or array element
void assignValue(NODPTR target, int value)
{
    if (target->type == AST_IDENTIFIER)
    {
        int symIndex = findSymbol(target->name);
        if (symIndex == -1)
        {
            fprintf(stderr, "Error: Undefined variable '%s'\n", target->name);
            return;
        }
        if (symbolTable[symIndex].isArray)
        {
            fprintf(stderr, "Error: Cannot assign to array '%s' without index\n", target->name);
            return;
        }
        *(symbolTable[symIndex].values) = value;
    }
    else if (target->type == AST_ARRAY_ACCESS)
    {
        int symIndex = findSymbol(target->name);
        if (symIndex == -1)
        {
            fprintf(stderr, "Error: Undefined array '%s'\n", target->name);
            return;
        }
        if (!symbolTable[symIndex].isArray)
        {
            fprintf(stderr, "Error: '%s' is not an array\n", target->name);
            return;
        }

        int index = evaluateExpr(target->left);
        if (index < 0 || index >= symbolTable[symIndex].size)
        {
            fprintf(stderr, "Error: Index %d out of bounds for array '%s'\n", index, target->name);
            return;
        }

        symbolTable[symIndex].values[index] = value;
    }
    else
    {
        fprintf(stderr, "Error: Invalid assignment target\n");
    }
}

// Process variable declarations
void processDeclarations(NODPTR node)
{
    if (node == NULL)
        return;

    switch (node->type)
    {
    case AST_IDENTIFIER:
        addSymbol(node->name, 0); // Regular variable
        break;

    case AST_ARRAY:
        addSymbol(node->name, node->size); // Array
        break;

    case AST_PROGRAM:
    case AST_DECLARATION:
    case AST_ASSIGNMENT:
    case AST_WRITE:
    case AST_OPERATOR:
    case AST_NUMBER:
    case AST_ARRAY_ACCESS:
    case AST_IF:
    case AST_FOR:
    case AST_BREAK:
    default:
        // These types are not declarations, nothing to do
        break;
    }

    if (node->right != NULL)
        processDeclarations(node->right);
}

// Execute a statement
void executeStatement(NODPTR node)
{
    if (node == NULL)
        return;

    // Check if break was encountered in a previous statement
    if (breakEncountered && inLoop)
        return;

    switch (node->type)
    {
    case AST_ASSIGNMENT:
        assignValue(node->left, evaluateExpr(node->right));
        break;

    case AST_WRITE:
        printf("%d\n", evaluateExpr(node->left));
        break;

    case AST_IF:
    {
        int condition = evaluateExpr(node->left);
        if (condition)
            executeStatement(node->right); // Then branch
        else if (node->third != NULL)
            executeStatement(node->third); // Else branch
        break;
    }

    case AST_FOR:
    {
        inLoop++; // Entering loop

        // Initialize
        if (node->left != NULL)
            executeStatement(node->left);

        // Loop condition, body, and update
        while (!breakEncountered && (node->right == NULL || evaluateExpr(node->right)))
        {
            if (node->fourth != NULL)
                executeStatement(node->fourth); // Body

            if (breakEncountered)
                break;

            if (node->third != NULL)
                executeStatement(node->third); // Update
        }

        inLoop--; // Exiting loop
        if (inLoop == 0)
            breakEncountered = 0; // Reset break flag if we're out of all loops

        break;
    }

    case AST_BREAK:
        if (inLoop)
            breakEncountered = 1;
        else
            fprintf(stderr, "Error: Break statement outside of loop\n");
        break;

    case AST_PROGRAM:
    case AST_DECLARATION:
    case AST_OPERATOR:
    case AST_IDENTIFIER:
    case AST_NUMBER:
    case AST_ARRAY:
    case AST_ARRAY_ACCESS:
    default:
        fprintf(stderr, "Error: Unknown statement type\n");
        break;
    }

    // Execute the next statement if there is one and no break was encountered
    if (node->next != NULL && !(breakEncountered && inLoop))
        executeStatement(node->next);
}
// For executeStatement
//  case AST_ASSIGNMENT:
//  {
//      if (!stmt->left) {
//          fprintf(stderr, "Error: Invalid assignment target\n");
//          exit(EXIT_FAILURE);
//      }

//     int value = evaluateExpr(stmt->right);

//     if (stmt->left->type == AST_IDENTIFIER) {
//         if (stmt->left->is_array) {
//             // Array assignment
//             char *name = stmt->left->name;
//             int idx1 = evaluateExpr(stmt->left->left);
//             int idx2 = stmt->left->right ? evaluateExpr(stmt->left->right) : 0;

//             for (int i = 0; i < symbolCount; i++) {
//                 if (strcmp(symbolTable[i].name, name) == 0) {
//                     if (symbolTable[i].is_array) {
//                         if (stmt->left->right) { // 2D array
//                             int cols = symbolTable[i].dimensions[1];
//                             symbolTable[i].array_data[idx1 * cols + idx2] = value;
//                         } else { // 1D array
//                             symbolTable[i].array_data[idx1] = value;
//                         }
//                         return;
//                     }
//                 }
//             }
//         } else {
//             // Regular variable assignment
//             char *name = stmt->left->name;
//             for (int i = 0; i < symbolCount; i++) {
//                 if (strcmp(symbolTable[i].name, name) == 0) {
//                     symbolTable[i].value = value;
//                     return;
//                 }
//             }
//         }
//     }

//     fprintf(stderr, "Error: Invalid assignment\n");
//     exit(EXIT_FAILURE);
// }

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

    // Execute statements
    if (root->right != NULL)
    {
        executeStatement(root->right);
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
        return "+";
    case OP_MINUS:
        return "-";
    case OP_MULTIPLY:
        return "*";
    case OP_DIVIDE:
        return "/";
    case OP_MODULO:
        return "%";
    case OP_ASSIGN:
        return "=";
    case OP_LESS_THAN:
        return "<";
    case OP_GREATER_THAN:
        return ">";
    case OP_EQUAL:
        return "==";
    case OP_NOT_EQUAL:
        return "!=";
    case OP_LESS_EQUAL:
        return "<=";
    case OP_GREATER_EQUAL:
        return ">=";
    case OP_NONE:
        return "none";
    }
    return "unknown";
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
        printf("IDENTIFIER: %s\n", node->name);
        break;

    case AST_NUMBER:
        printf("NUMBER: %d\n", node->value);
        break;

    case AST_ARRAY:
        printf("ARRAY: %s[%d]\n", node->name, node->size);
        break;

    case AST_ARRAY_ACCESS:
        printf("ARRAY_ACCESS: %s[\n", node->name);
        printASTNode(node->left, depth + 1);
        printIndent(depth);
        printf("]\n");
        break;

    case AST_OPERATOR:
        printf("OPERATOR: %s\n", operatorToString(node->op));
        printASTNode(node->left, depth + 1);
        printASTNode(node->right, depth + 1);
        break;

    case AST_ASSIGNMENT:
        printf("ASSIGNMENT\n");
        printIndent(depth + 1);
        printf("TARGET:\n");
        printASTNode(node->left, depth + 2);
        printIndent(depth + 1);
        printf("VALUE:\n");
        printASTNode(node->right, depth + 2);
        break;

    case AST_WRITE:
        printf("WRITE\n");
        printASTNode(node->left, depth + 1);
        break;

    case AST_IF:
        printf("IF\n");
        printIndent(depth + 1);
        printf("CONDITION:\n");
        printASTNode(node->left, depth + 2);
        printIndent(depth + 1);
        printf("THEN:\n");
        printASTNode(node->right, depth + 2);
        if (node->third != NULL)
        {
            printIndent(depth + 1);
            printf("ELSE:\n");
            printASTNode(node->third, depth + 2);
        }
        break;

    case AST_FOR:
        printf("FOR\n");
        if (node->left != NULL)
        {
            printIndent(depth + 1);
            printf("INIT:\n");
            printASTNode(node->left, depth + 2);
        }
        if (node->right != NULL)
        {
            printIndent(depth + 1);
            printf("CONDITION:\n");
            printASTNode(node->right, depth + 2);
        }
        if (node->third != NULL)
        {
            printIndent(depth + 1);
            printf("UPDATE:\n");
            printASTNode(node->third, depth + 2);
        }
        printIndent(depth + 1);
        printf("BODY:\n");
        printASTNode(node->fourth, depth + 2);
        break;

    case AST_BREAK:
        printf("BREAK\n");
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

    printASTNode(root, 0);
}
// Need to update printAST
//  case AST_IDENTIFIER:
//      if (node->is_array && node->left) {
//          printf("Array Access: %s[]\n", node->name);
//          printSpaces(level+1);
//          printf("Index:\n");
//          printTreeHelper(node->left, level+2);
//          if (node->right) {
//              printTreeHelper(node->right, level+2);
//          }
//      } else {
//          printf("id: %s%s\n", node->name, node->is_array ? "[]" : "");
//      }
//      break;

// Print the symbol table
void printSymbolTable()
{
    printf("\n--- Symbol Table ---\n");
    printf("%-15s %-10s %-10s %s\n", "Name", "Type", "Size", "Value(s)");
    printf("---------------------------------------------\n");

    for (int i = 0; i < symbolCount; i++)
    {
        Symbol *sym = &symbolTable[i];

        if (sym->isArray)
        {
            printf("%-15s %-10s %-10d [", sym->name, "array", sym->size);
            for (int j = 0; j < sym->size; j++)
            {
                printf("%d", sym->values[j]);
                if (j < sym->size - 1)
                    printf(", ");
            }
            printf("]\n");
        }
        else
        {
            printf("%-15s %-10s %-10s %d\n", sym->name, "integer", "-", *(sym->values));
        }
    }
}

// need to update for mult dim array
//  void printSymbolTable() {
//      printf("\nSymbol Table:\n");
//      printf("------------------------------------\n");
//      printf("Name            Type            Value/Size           Declared\n");
//      printf("------------------------------------\n");
//      for (int i = 0; i < symbolCount; i++) {
//          if (symbolTable[i].is_array) {
//              printf("%-15s Array [", symbolTable[i].name);
//              for (int j = 0; j < symbolTable[i].dim_count; j++) {
//                  printf("%d", symbolTable[i].dimensions[j]);
//                  if (j < symbolTable[i].dim_count - 1) printf("][");
//              }
//              printf("]           %s\n", symbolTable[i].isDeclared ? "Yes" : "No");
//          } else {
//              printf("%-15s %-15s %-15d %s\n",
//                     symbolTable[i].name,
//                     "Integer",
//                     symbolTable[i].value,
//                     symbolTable[i].isDeclared ? "Yes" : "No");
//          }
//      }
//      printf("------------------------------------\n");
//  }
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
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

// Create a write node with a list of expressions
NODPTR makeWriteNode(NODPTR expr_list)
{
    NODPTR node = createNode(AST_WRITE);
    node->left = expr_list; // This should be the head of a linked list of expressions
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

    case AST_READ:
    {
        NODPTR var = node->left;
        while (var != NULL)
        {
            int value;
            printf("Enter value: ");
            scanf("%d", &value);

            if (var->type == AST_IDENTIFIER)
            {
                int symIndex = findSymbol(var->name);
                if (symIndex == -1)
                {
                    fprintf(stderr, "Error: Undefined variable '%s'\n", var->name);
                }
                else if (symbolTable[symIndex].isArray)
                {
                    fprintf(stderr, "Error: Cannot read into array '%s' without index\n", var->name);
                }
                else
                {
                    *(symbolTable[symIndex].values) = value;
                }
            }
            else if (var->type == AST_ARRAY_ACCESS)
            {
                int symIndex = findSymbol(var->name);
                if (symIndex == -1)
                {
                    fprintf(stderr, "Error: Undefined array '%s'\n", var->name);
                }
                else if (!symbolTable[symIndex].isArray)
                {
                    fprintf(stderr, "Error: '%s' is not an array\n", var->name);
                }
                else
                {
                    int index = evaluateExpr(var->left);
                    if (index < 0 || index >= symbolTable[symIndex].size)
                    {
                        fprintf(stderr, "Error: Index %d out of bounds for array '%s'\n", index, var->name);
                    }
                    else
                    {
                        symbolTable[symIndex].values[index] = value;
                    }
                }
            }

            var = var->next;
        }
        break;
    }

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

// Create a read node
NODPTR makeReadNode(NODPTR var_list)
{
    NODPTR node = createNode(AST_READ);
    node->left = var_list;
    return node;
}

// ---- Simplified MIPS Code Generator ----

// Helper functions for MIPS code generation
static int label_count = 0;
static char *current_loop_end_label = NULL;

// Function to generate a new label
char *newLabel()
{
    char *label = (char *)malloc(20);
    sprintf(label, "L%d", label_count++);
    return label;
}

// Function to generate MIPS code
void generateMIPSCode(NODPTR root, FILE *output)
{
    if (root == NULL || root->type != AST_PROGRAM)
    {
        fprintf(stderr, "Invalid program tree for code generation\n");
        return;
    }

    // Process declarations to build the symbol table
    if (root->left != NULL && root->left->type == AST_DECLARATION)
    {
        processDeclarations(root->left->left);
    }

    // 1. Output file header
    fprintf(output, "\t.file\t1 \"input.sil\"\n");
    fprintf(output, "\t.section .mdebug.abi32\n");
    fprintf(output, "\t.previous\n");
    fprintf(output, "\t.nan\tlegacy\n");
    fprintf(output, "\t.module\tfp=xx\n"); // Changed from fp=32 to fp=xx
    fprintf(output, "\t.module\tnooddspreg\n");
    fprintf(output, "\t.abicalls\n");
    fprintf(output, "\t.text\n");

    // 2. Global variables in .bss section (changed from .data)
    for (int i = 0; i < symbolCount; i++)
    {
        fprintf(output, "\t.globl\t%s\n", symbolTable[i].name);
        fprintf(output, "\t.section\t.bss,\"aw\",@nobits\n");
        fprintf(output, "\t.align\t2\n");
        fprintf(output, "\t.type\t%s, @object\n", symbolTable[i].name);

        if (symbolTable[i].isArray)
        {
            fprintf(output, "\t.size\t%s, %d\n", symbolTable[i].name, symbolTable[i].size * 4);
            fprintf(output, "%s:\n", symbolTable[i].name);
            fprintf(output, "\t.space\t%d\n", symbolTable[i].size * 4);
        }
        else
        {
            fprintf(output, "\t.size\t%s, 4\n", symbolTable[i].name);
            fprintf(output, "%s:\n", symbolTable[i].name);
            fprintf(output, "\t.space\t4\n"); // Changed from .word 0 to .space 4
        }
    }

    // 3. Define format strings in .rdata section
    fprintf(output, "\t.rdata\n");
    fprintf(output, "\t.align\t2\n");
    fprintf(output, "$LC0:\n");
    fprintf(output, "\t.ascii\t\"%%d\\000\"\n");

    // 4. Main function start
    fprintf(output, "\t.text\n");
    fprintf(output, "\t.align\t2\n");
    fprintf(output, "\t.globl\tmain\n");
    fprintf(output, "\t.set\tnomips16\n");
    fprintf(output, "\t.set\tnomicromips\n");
    fprintf(output, "\t.ent\tmain\n");
    fprintf(output, "\t.type\tmain, @function\n");
    fprintf(output, "main:\n");

    // 5. Function prologue - modified to match expected output
    fprintf(output, "\t.frame\t$fp,32,$31\t\t# vars= 0, regs= 1/0, args= 0, gp= 0\n");
    fprintf(output, "\t.mask\t0xc0000000,-4\n");
    fprintf(output, "\t.fmask\t0x00000000,0\n");
    fprintf(output, "\t.set\tnoreorder\n");
    fprintf(output, "\t.set\tnomacro\n");
    fprintf(output, "\taddiu\t$sp,$sp,-32\n");
    fprintf(output, "\tsw\t$31,28($sp)\n");
    fprintf(output, "\tsw\t$fp,24($sp)\n");
    fprintf(output, "\tmove\t$fp,$sp\n");
    fprintf(output, "\tlui\t$28,%%hi(__gnu_local_gp)\n");
    fprintf(output, "\taddiu\t$28,$28,%%lo(__gnu_local_gp)\n");
    fprintf(output, "\t.cprestore\t16\n");

    // 6. Generate code for statements
    NODPTR stmt = root->right;
    while (stmt != NULL)
    {
        generateStatement(stmt, output);
        stmt = stmt->next;
    }

    // 7. Function epilogue - modified to match expected output
    fprintf(output, "\tmove\t$2,$0\n");
    // Return value in $2
    fprintf(output, "\tmove\t$sp,$fp\n");
    // Restore stack pointer
    fprintf(output, "\tlw\t$31,28($sp)\n");
    // Restore return address
    fprintf(output, "\tlw\t$fp,24($sp)\n");
    fprintf(output, "\taddiu\t$sp,$sp,32\n");
    // Restore stack pointer
    fprintf(output, "\tjr\t$31\n");
    fprintf(output, "\tnop\n");
    // Return from function
    fprintf(output, "\n");
    fprintf(output, "\t.set\tmacro\n");
    fprintf(output, "\t.set\treorder\n");
    fprintf(output, "\t.end\tmain\n");
    // 8. End of function
    fprintf(output, "\t.size\tmain, .-main\n");
    fprintf(output, "\t.ident\t\"GCC: (Ubuntu 10.3.0-1ubuntu1) 10.3.0\"\n");
    fprintf(output, "\t.section\t.note.GNU-stack,\"\",@progbits\n");
}

// // Function to generate MIPS code for an expression
// int generateExpression(NODPTR node, FILE *output)
// {
//     if (node == NULL)
//         return -1;

//     int left_reg, right_reg;

//     switch (node->type)
//     {
//     case AST_NUMBER:
//         fprintf(output, "\tli\t$20,%d\n", node->value);
//         fprintf(output, "\tmove\t$2,$20\n"); // Always return result in $2
//         return 20;

//     case AST_IDENTIFIER:
//         fprintf(output, "\tlui\t$2,%%hi(%s)\n", node->name);
//         fprintf(output, "\tlw\t$20,%%lo(%s)($2)\n", node->name);
//         fprintf(output, "\tmove\t$2,$20\n"); // Always return result in $2
//         return 20;

//     case AST_ARRAY_ACCESS:
//         // Calculate index
//         left_reg = generateExpression(node->left, output);
//         fprintf(output, "\tmove\t$19,$2\n"); // Save index in $19

//         // Load array element
//         fprintf(output, "\tlui\t$2,%%hi(%s)\n", node->name);
//         fprintf(output, "\taddiu\t$2,$2,%%lo(%s)\n", node->name);
//         fprintf(output, "\tsll\t$19,$19,2\n");  // Multiply index by 4
//         fprintf(output, "\taddu\t$2,$2,$19\n"); // Add to base address
//         fprintf(output, "\tlw\t$20,0($2)\n");   // Load value from array
//         fprintf(output, "\tmove\t$2,$20\n");    // Always return result in $2
//         return 20;

//     case AST_OPERATOR:
//         // Calculate left operand
//         left_reg = generateExpression(node->left, output);
//         fprintf(output, "\tmove\t$t0,$2\n"); // Use $t0 instead

//         // Calculate right operand
//         right_reg = generateExpression(node->right, output);
//         fprintf(output, "\tmove\t$18,$2\n"); // Save right result in $18

//         switch (node->op)
//         {
//         case OP_PLUS:
//             fprintf(output, "\tadd\t$20,$t0,$18\n"); // Changed $17 to $t0
//             break;
//         case OP_MINUS:
//             fprintf(output, "\tsub\t$20,$t0,$18\n"); // Changed $17 to $t0
//             break;
//         case OP_MULTIPLY:
//             fprintf(output, "\tmul\t$20,$t0,$18\n"); // Changed $17 to $t0
//             break;
//         case OP_DIVIDE:
//             fprintf(output, "\tdiv\t$0,$t0,$18\n"); // Changed $17 to $t0
//             fprintf(output, "\tmflo\t$20\n");       // Quotient goes to $20
//             break;
//         case OP_MODULO:
//             // Modulo operation
//             fprintf(output, "\tdiv\t$0,$t0,$18\n"); // Changed $17 to $t0
//             fprintf(output, "\tmfhi\t$20\n");       // Remainder goes to $20
//             break;
//         case OP_LESS_THAN:
//             fprintf(output, "\tslt\t$20,$t0,$18\n"); // Changed $17 to $t0
//             break;
//         case OP_GREATER_THAN:
//             fprintf(output, "\tslt\t$20,$18,$t0\n"); // Changed $17 to $t0
//             break;
//         case OP_EQUAL:
//             // Replace seq with proper MIPS instructions
//             fprintf(output, "\txor\t$20,$t0,$18\n"); // Changed $17 to $t0
//             fprintf(output, "\tsltu\t$20,$20,1\n");
//             break;
//         case OP_NOT_EQUAL:
//             // Replace sne with proper MIPS instructions
//             fprintf(output, "\txor\t$20,$t0,$18\n"); // Changed $17 to $t0
//             fprintf(output, "\tsltu\t$20,$0,$20\n");
//             break;
//         case OP_LESS_EQUAL:
//             // Replace sle with proper MIPS instructions
//             fprintf(output, "\tslt\t$20,$18,$t0\n"); // Changed $17 to $t0
//             fprintf(output, "\txori\t$20,$20,1\n");
//             break;
//         case OP_GREATER_EQUAL:
//             // Replace sge with proper MIPS instructions
//             fprintf(output, "\tslt\t$20,$t0,$18\n"); // Changed $17 to $t0
//             fprintf(output, "\txori\t$20,$20,1\n");
//             break;
//         default:
//             fprintf(stderr, "Unknown operator %d\n", node->op);
//         }
//         fprintf(output, "\tmove\t$2,$20\n"); // Always return result in $2
//         return 20;

//     default:
//         fprintf(stderr, "Unknown expression type %d\n", node->type);
//         return -1;
//     }
// }
// Fix for array access in generateExpression
int generateExpression(NODPTR node, FILE *output)
{
    if (node == NULL)
        return -1;

    int left_reg, right_reg;

    switch (node->type)
    {
    case AST_NUMBER:
        fprintf(output, "\tli\t$20,%d\n", node->value);
        fprintf(output, "\tmove\t$2,$20\n"); // Always return result in $2
        return 20;
    case AST_IDENTIFIER:
        fprintf(output, "\tlui\t$2,%%hi(%s)\n", node->name);
        fprintf(output, "\tlw\t$20,%%lo(%s)($2)\n", node->name);
        fprintf(output, "\tmove\t$2,$20\n"); // Always return result in $2
        return 20;

    case AST_ARRAY_ACCESS:
        // Calculate index and preserve it
        left_reg = generateExpression(node->left, output);
        fprintf(output, "\tmove\t$19,$2\n"); // Save index in $19

        // Load array base address - FIX: Use $3 instead of $2 to avoid overwriting
        fprintf(output, "\tlui\t$3,%%hi(%s)\n", node->name);
        fprintf(output, "\taddiu\t$3,$3,%%lo(%s)\n", node->name);
        fprintf(output, "\tsll\t$19,$19,2\n");  // Multiply index by 4
        fprintf(output, "\taddu\t$3,$3,$19\n"); // Add to base address
        fprintf(output, "\tlw\t$20,0($3)\n");   // Load value from array
        fprintf(output, "\tmove\t$2,$20\n");    // Always return result in $2
        return 20;

    case AST_OPERATOR:
        // Calculate left operand
        left_reg = generateExpression(node->left, output);
        fprintf(output, "\tmove\t$17,$2\n"); // Store left result in $17

        // Calculate right operand
        right_reg = generateExpression(node->right, output);
        fprintf(output, "\tmove\t$18,$2\n"); // Save right result in $18

        switch (node->op)
        {
        case OP_PLUS:
            fprintf(output, "\tadd\t$20,$17,$18\n");
            break;
        case OP_MINUS:
            fprintf(output, "\tsub\t$20,$17,$18\n");
            break;
        case OP_MULTIPLY:
            fprintf(output, "\tmul\t$20,$17,$18\n");
            break;
        case OP_DIVIDE:
            fprintf(output, "\tdiv\t$0,$17,$18\n");
            fprintf(output, "\tmflo\t$20\n"); // Quotient goes to $20
            break;
        case OP_MODULO:
            fprintf(output, "\tdiv\t$0,$17,$18\n");
            fprintf(output, "\tmfhi\t$20\n"); // Remainder goes to $20
            break;
        case OP_LESS_THAN:
            fprintf(output, "\tslt\t$20,$17,$18\n");
            break;
        case OP_GREATER_THAN:
            fprintf(output, "\tslt\t$20,$18,$17\n");
            break;
        case OP_EQUAL:
            fprintf(output, "\txor\t$20,$17,$18\n");
            fprintf(output, "\tsltu\t$20,$20,1\n");
            break;
        case OP_NOT_EQUAL:
            fprintf(output, "\txor\t$20,$17,$18\n");
            fprintf(output, "\tsltu\t$20,$0,$20\n");
            break;
        case OP_LESS_EQUAL:
            fprintf(output, "\tslt\t$20,$18,$17\n");
            fprintf(output, "\txori\t$20,$20,1\n");
            break;
        case OP_GREATER_EQUAL:
            fprintf(output, "\tslt\t$20,$17,$18\n");
            fprintf(output, "\txori\t$20,$20,1\n");
            break;
        default:
            fprintf(stderr, "Unknown operator %d\n", node->op);
        }
        fprintf(output, "\tmove\t$2,$20\n"); // Always return result in $2
        return 20;

    default:
        fprintf(stderr, "Unknown expression type %d\n", node->type);
        return -1;
    }
}

// void generateAssignment(NODPTR left, NODPTR right, FILE *output)
// {
//     if (left->type == AST_ARRAY_ACCESS)
//     {
//         // Calculate array index
//         generateExpression(left->left, output);
//         fprintf(output, "\tmove\t$20,$2\n"); // Save index in $20

//         // Evaluate right side expression
//         generateExpression(right, output);
//         fprintf(output, "\tmove\t$19,$2\n"); // Save value in $19

//         // Store to array element
//         fprintf(output, "\tlui\t$2,%%hi(%s)\n", left->name);
//         fprintf(output, "\taddiu\t$2,$2,%%lo(%s)\n", left->name);
//         fprintf(output, "\tsll\t$20,$20,2\n");  // Multiply index by 4
//         fprintf(output, "\taddu\t$2,$2,$20\n"); // Add to base address
//         fprintf(output, "\tsw\t$19,0($2)\n");   // Store value to array element
//     }
//     else
//     { // Simple variable assignment
//         // Evaluate right side expression
//         generateExpression(right, output);
//         fprintf(output, "\tmove\t$19,$2\n"); // Save value in $19

//         // Store to variable
//         fprintf(output, "\tlui\t$2,%%hi(%s)\n", left->name);
//         fprintf(output, "\tsw\t$19,%%lo(%s)($2)\n", left->name);
//     }
// }

// Fix for array assignment in generateAssignment
void generateAssignment(NODPTR left, NODPTR right, FILE *output)
{
    if (left->type == AST_ARRAY_ACCESS)
    {
        // Calculate array index
        generateExpression(left->left, output);
        fprintf(output, "\tmove\t$20,$2\n"); // Save index in $20

        // Evaluate right side expression
        generateExpression(right, output);
        fprintf(output, "\tmove\t$19,$2\n"); // Save value in $19

        // Store to array element - FIX: Use $3 for base address
        fprintf(output, "\tlui\t$3,%%hi(%s)\n", left->name);
        fprintf(output, "\taddiu\t$3,$3,%%lo(%s)\n", left->name);
        fprintf(output, "\tsll\t$20,$20,2\n");  // Multiply index by 4
        fprintf(output, "\taddu\t$3,$3,$20\n"); // Add to base address
        fprintf(output, "\tsw\t$19,0($3)\n");   // Store value to array element
    }
    else
    { // Simple variable assignment
        // Evaluate right side expression
        generateExpression(right, output);
        fprintf(output, "\tmove\t$19,$2\n"); // Save value in $19

        // Store to variable
        fprintf(output, "\tlui\t$2,%%hi(%s)\n", left->name);
        fprintf(output, "\tsw\t$19,%%lo(%s)($2)\n", left->name);
    }
}
// Fix for generateRead to handle multiple variables
// Function to generate MIPS code for reading variables
void generateRead(NODPTR var_list, FILE *output)
{
    if (var_list == NULL)
        return;

    // Process each variable in the list
    NODPTR current = var_list;
    while (current != NULL)
    {
        if (current->type == AST_IDENTIFIER)
        {
            // For simple variables
            fprintf(output, "\tlui\t$20,%%hi(%s)\n", current->name);
            fprintf(output, "\taddiu\t$20,$20,%%lo(%s)\n", current->name);
            fprintf(output, "\tmove\t$5,$20\n");
            fprintf(output, "\tlui\t$2,%%hi($LC0)\n");
            fprintf(output, "\taddiu\t$4,$2,%%lo($LC0)\n");
            fprintf(output, "\tlw\t$2,%%call16(__isoc99_scanf)($28)\n");
            fprintf(output, "\tmove\t$25,$2\n");
            fprintf(output, "\t.reloc\t1f,R_MIPS_JALR,__isoc99_scanf\n");
            fprintf(output, "1:\tjalr\t$25\n");
            fprintf(output, "\tnop\n\n");
            fprintf(output, "\tlw\t$28,16($fp)\n");
        }
        else if (current->type == AST_ARRAY_ACCESS)
        {
            // For array elements
            // Generate code to calculate index
            generateExpression(current->left, output);
            fprintf(output, "\tmove\t$19,$2\n"); // Store index in $19

            // Calculate address of array element
            fprintf(output, "\tlui\t$20,%%hi(%s)\n", current->name);
            fprintf(output, "\taddiu\t$20,$20,%%lo(%s)\n", current->name);
            fprintf(output, "\tsll\t$19,$19,2\n");    // Multiply index by 4
            fprintf(output, "\taddu\t$20,$20,$19\n"); // Add to base address

            // Call scanf
            fprintf(output, "\tmove\t$5,$20\n");
            fprintf(output, "\tlui\t$2,%%hi($LC0)\n");
            fprintf(output, "\taddiu\t$4,$2,%%lo($LC0)\n");
            fprintf(output, "\tlw\t$2,%%call16(__isoc99_scanf)($28)\n");
            fprintf(output, "\tmove\t$25,$2\n");
            fprintf(output, "\t.reloc\t1f,R_MIPS_JALR,__isoc99_scanf\n");
            fprintf(output, "1:\tjalr\t$25\n");
            fprintf(output, "\tnop\n\n");
            fprintf(output, "\tlw\t$28,16($fp)\n");
        }
        current = current->next;
    }
}

// Fix for generateWrite to handle multiple expressions
void generateWrite(NODPTR expr_list, FILE *output)
{
    if (expr_list == NULL)
        return;

    // Process each expression in the list
    NODPTR current = expr_list;
    while (current != NULL)
    {
        // Generate code to evaluate the expression
        generateExpression(current, output);

        // Move result to $20 for consistency with expected output
        fprintf(output, "\tmove\t$20,$2\n");

        // Call printf
        fprintf(output, "\tmove\t$5,$20\n");
        fprintf(output, "\tlui\t$2,%%hi($LC0)\n");
        fprintf(output, "\taddiu\t$4,$2,%%lo($LC0)\n");
        fprintf(output, "\tlw\t$2,%%call16(printf)($28)\n");
        fprintf(output, "\tmove\t$25,$2\n");
        fprintf(output, "\t.reloc\t1f,R_MIPS_JALR,printf\n");
        fprintf(output, "1:\tjalr\t$25\n");
        fprintf(output, "\tnop\n\n");
        fprintf(output, "\tlw\t$28,16($fp)\n");

        // Add newline after each value
        fprintf(output, "\tli\t$4,10\t\t\t# 0xa\n");
        fprintf(output, "\tlw\t$2,%%call16(putchar)($28)\n");
        fprintf(output, "\tmove\t$25,$2\n");
        fprintf(output, "\t.reloc\t1f,R_MIPS_JALR,putchar\n");
        fprintf(output, "1:\tjalr\t$25\n");
        fprintf(output, "\tnop\n\n");
        fprintf(output, "\tlw\t$28,16($fp)\n");

        current = current->next;
    }
}
// void generateWrite(NODPTR expr_list, FILE *output)
// {
//     if (expr_list == NULL)
//         return;

//     // Process each expression in the list
//     NODPTR current = expr_list;
//     while (current != NULL)
//     {
//         // Generate code to evaluate the expression
//         generateExpression(current, output);

//         // Move result to $20 for consistency with expected output
//         fprintf(output, "\tmove\t$20,$2\n");

//         // Call printf
//         fprintf(output, "\tmove\t$5,$20\n");
//         fprintf(output, "\tlui\t$2,%%hi($LC0)\n");
//         fprintf(output, "\taddiu\t$4,$2,%%lo($LC0)\n");
//         fprintf(output, "\tlw\t$2,%%call16(printf)($28)\n");
//         fprintf(output, "\tmove\t$25,$2\n");
//         fprintf(output, "\t.reloc\t1f,R_MIPS_JALR,printf\n");
//         fprintf(output, "1:\tjalr\t$25\n");
//         fprintf(output, "\tnop\n\n");
//         fprintf(output, "\tlw\t$28,16($fp)\n");

//         // Add newline after each value
//         fprintf(output, "\tli\t$4,10\t\t\t# 0xa\n");
//         fprintf(output, "\tlw\t$2,%%call16(putchar)($28)\n");
//         fprintf(output, "\tmove\t$25,$2\n");
//         fprintf(output, "\t.reloc\t1f,R_MIPS_JALR,putchar\n");
//         fprintf(output, "1:\tjalr\t$25\n");
//         fprintf(output, "\tnop\n\n");
//         fprintf(output, "\tlw\t$28,16($fp)\n");

//         current = current->next;
//     }
// }

// Make sure format strings are defined correctly in generateMIPSCode
void initFormatStrings(FILE *output)
{
    // Format strings for scanf (reading)
    fprintf(output, "\t.align\t2\n");
    fprintf(output, "$LC0:\n");
    fprintf(output, "\t.ascii\t\"%%d\\000\"\n"); // %d

    // Format strings for printf (writing)
    fprintf(output, "\t.align\t2\n");
    fprintf(output, "$LC1:\n");
    fprintf(output, "\t.ascii\t\"%%d\\012\\000\"\n"); // %d\n

    fprintf(output, "\t.align\t2\n");
    fprintf(output, "$LC3:\n");
    fprintf(output, "\t.ascii\t\"%%d %%d\\012\\000\"\n"); // %d %d\n
}

// Count items in a list
// Add the missing countListItems function definition
int countListItems(NODPTR list)
{
    int count = 0;
    while (list != NULL)
    {
        count++;
        list = list->next;
    }
    return count;
}

void generateIf(NODPTR node, FILE *output)
{
    char *else_label = newLabel();
    char *end_label = newLabel();

    // Evaluate condition
    generateExpression(node->left, output);
    fprintf(output, "\tmove\t$20,$2\n"); // Save condition result in $20

    // Branch to else part if condition is false
    fprintf(output, "\tbeq\t$20,$0,%s\n", else_label);
    fprintf(output, "\tnop\n");

    // Generate code for then part
    if (node->right != NULL)
    {
        generateStatement(node->right, output);
    }

    // Skip else part
    fprintf(output, "\t.option\tpic0\n");
    fprintf(output, "\tb\t%s\n", end_label);
    fprintf(output, "\tnop\n");
    fprintf(output, "\t.option\tpic2\n");

    // Else part
    fprintf(output, "%s:\n", else_label);
    if (node->third != NULL)
    {
        generateStatement(node->third, output);
    }

    // End of if statement
    fprintf(output, "%s:\n", end_label);
}

// void generateFor(NODPTR node, FILE *output)
// {
//     char *start_label = newLabel();
//     char *condition_label = newLabel();
//     char *end_label = newLabel();

//     // Save previous loop end label
//     char *prev_end_label = current_loop_end_label;
//     current_loop_end_label = end_label;

//     // Initialize loop variable
//     if (node->left != NULL)
//     {
//         generateStatement(node->left, output);
//     }

//     // Jump to condition checking
//     fprintf(output, "\t.option\tpic0\n");
//     fprintf(output, "\tb\t%s\n", condition_label);
//     fprintf(output, "\tnop\n");
//     fprintf(output, "\t.option\tpic2\n");

//     // Loop start
//     fprintf(output, "%s:\n", start_label);

//     // Body
//     if (node->fourth != NULL)
//     {
//         generateStatement(node->fourth, output);
//     }

//     // Update loop variable
//     if (node->third != NULL)
//     {
//         generateStatement(node->third, output);
//     }

//     // Condition check
//     fprintf(output, "%s:\n", condition_label);
//     if (node->right != NULL)
//     {
//         generateExpression(node->right, output);
//         fprintf(output, "\tmove\t$20,$2\n");
//         fprintf(output, "\tbne\t$20,$0,%s\n", start_label);
//         fprintf(output, "\tnop\n");
//     }
//     else
//     {
//         // If no condition, the loop is infinite
//         fprintf(output, "\t.option\tpic0\n");
//         fprintf(output, "\tb\t%s\n", start_label);
//         fprintf(output, "\tnop\n");
//         fprintf(output, "\t.option\tpic2\n");
//     }

//     // End of loop
//     fprintf(output, "%s:\n", end_label);

//     // Restore previous loop end label
//     current_loop_end_label = prev_end_label;
// }

// Improved for loop generation
void generateFor(NODPTR node, FILE *output)
{
    char *start_label = newLabel();
    char *condition_label = newLabel();
    char *end_label = newLabel();

    // Save previous loop end label
    char *prev_end_label = current_loop_end_label;
    current_loop_end_label = end_label;

    // Initialize loop variable
    if (node->left != NULL)
    {
        generateStatement(node->left, output);
    }

    // Jump to condition checking
    fprintf(output, "\t.option\tpic0\n");
    fprintf(output, "\tb\t%s\n", condition_label);
    fprintf(output, "\tnop\n");
    fprintf(output, "\t.option\tpic2\n");

    // Loop start
    fprintf(output, "%s:\n", start_label);

    // Body
    if (node->fourth != NULL)
    {
        generateStatement(node->fourth, output);
    }

    // Update loop variable
    if (node->third != NULL)
    {
        generateStatement(node->third, output);
    }

    // Condition check
    fprintf(output, "%s:\n", condition_label);
    if (node->right != NULL)
    {
        // FIX: Make sure to handle condition correctly
        generateExpression(node->right, output);
        fprintf(output, "\tmove\t$20,$2\n");
        fprintf(output, "\tli\t$21,0\n"); // For comparison
        fprintf(output, "\tbne\t$20,$21,%s\n", start_label);
        fprintf(output, "\tnop\n");
    }
    else
    {
        // If no condition, the loop is infinite
        fprintf(output, "\t.option\tpic0\n");
        fprintf(output, "\tb\t%s\n", start_label);
        fprintf(output, "\tnop\n");
        fprintf(output, "\t.option\tpic2\n");
    }

    // End of loop
    fprintf(output, "%s:\n", end_label);

    // Restore previous loop end label
    current_loop_end_label = prev_end_label;
}

void generateStatement(NODPTR node, FILE *output)
{
    if (node == NULL)
        return;

    switch (node->type)
    {
    case AST_ASSIGNMENT:
        generateAssignment(node->left, node->right, output);
        break;

    case AST_READ:
        generateRead(node->left, output);
        break;

    case AST_WRITE:
        generateWrite(node->left, output);
        break;

    case AST_IF:
        generateIf(node, output);
        break;

    case AST_FOR:
        generateFor(node, output);
        break;

    case AST_BREAK:
        generateBreak(output);
        break;

    default:
        fprintf(stderr, "Unknown statement type %d\n", node->type);
    }
}

void debugMIPS(const char *message, FILE *output)
{
    fprintf(output, "\t# DEBUG: %s\n", message);
}

void generateBreak(FILE *output)
{
    if (current_loop_end_label != NULL)
    {
        fprintf(output, "\t.option\tpic0\n");
        fprintf(output, "\tb\t%s\n", current_loop_end_label);
        fprintf(output, "\tnop\n");
        fprintf(output, "\t.option\tpic2\n");
    }
    else
    {
        fprintf(stderr, "Break outside of loop\n");
    }
}
// ---- End of MIPS Code Generator ----
/* ast.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../include/ast.h"

#define MAX_SYMBOLS 100

static Symbol symbolTable[MAX_SYMBOLS];
static int symbolCount = 0;

const char *getOperatorString(OperatorType op)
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
    default:
        return "";
    }
}

NODPTR createNode(ASTNodeType type)
{
    NODPTR node = (NODPTR)malloc(sizeof(struct tnode));
    if (!node)
    {
        perror("Failed to allocate memory for AST node");
        exit(EXIT_FAILURE);
    }
    node->type = type;
    node->op = OP_NONE;
    node->value = 0;
    node->name = NULL;
    node->left = NULL;
    node->right = NULL;
    node->next = NULL;
    return node;
}

NODPTR makeNumberNode(int value)
{
    NODPTR node = createNode(AST_NUMBER);
    node->value = value;
    return node;
}

NODPTR makeIdentifierNode(char *name)
{
    NODPTR node = createNode(AST_IDENTIFIER);
    if (!name)
    {
        fprintf(stderr, "Error: Identifier name is NULL\n");
        exit(EXIT_FAILURE);
    }
    node->name = strdup(name);
    if (!node->name)
    {
        perror("Failed to duplicate string for identifier name");
        exit(EXIT_FAILURE);
    }

    int found = 0;
    for (int i = 0; i < symbolCount; i++)
    {
        if (strcmp(symbolTable[i].name, name) == 0)
        {
            found = 1;
            break;
        }
    }

    if (!found && symbolCount < MAX_SYMBOLS)
    {
        symbolTable[symbolCount].name = strdup(name);
        symbolTable[symbolCount].value = 0;
        symbolTable[symbolCount].isDeclared = 1;
        symbolCount++;
        if (!symbolTable[symbolCount - 1].name)
        {
            perror("Failed to duplicate string for symbol table entry");
            exit(EXIT_FAILURE);
        }
    }

    return node;
}

NODPTR makeOperatorNode(OperatorType op, NODPTR left, NODPTR right)
{
    NODPTR node = createNode(AST_OPERATOR);
    node->op = op;
    node->left = left;
    node->right = right;
    return node;
}

NODPTR makeAssignNode(NODPTR left, NODPTR right)
{
    NODPTR node = createNode(AST_ASSIGNMENT);
    node->op = OP_ASSIGN;
    node->left = left;
    node->right = right;
    return node;
}

NODPTR makeWriteNode(NODPTR expr)
{
    NODPTR node = createNode(AST_WRITE);
    node->left = expr;
    return node;
}

NODPTR makeStmtList(NODPTR stmt, NODPTR next)
{
    if (!stmt)
        return next;

    NODPTR temp = stmt;
    while (temp->next != NULL)
    {
        temp = temp->next;
    }
    temp->next = next;
    return stmt;
}

NODPTR makeDeclarationNode(NODPTR varlist)
{
    NODPTR node = createNode(AST_DECLARATION);
    node->left = varlist;
    return node;
}

// Helper function to print spaces for indentation
void printSpaces(int level)
{
    for (int i = 0; i < level; i++)
    {
        printf("   "); // Adjust number of spaces for desired indentation
    }
}

void printTreeHelper(NODPTR node, int level)
{
    if (node == NULL)
        return;

    printSpaces(level);

    switch (node->type)
    {
    case AST_PROGRAM:
        printf("Program\n");
        break;
    case AST_DECLARATION:
        printf("Decl\n");
        printTreeHelper(node->left, level + 1); // print var list
        break;
    case AST_ASSIGNMENT:
        printf("=\n");
        printTreeHelper(node->left, level + 1);
        printTreeHelper(node->right, level + 1);
        break;
    case AST_WRITE:
        printf("Write\n");
        printTreeHelper(node->left, level + 1);
        break;
    case AST_OPERATOR:
        printf("%s\n", getOperatorString(node->op));
        printTreeHelper(node->left, level + 1);
        printTreeHelper(node->right, level + 1);
        break;
    case AST_IDENTIFIER:
        printf("id: %s\n", node->name);
        break;
    case AST_NUMBER:
        printf("%d\n", node->value);
        break;
    default:
        printf("?\n");
    }
    if (node->type != AST_ASSIGNMENT && node->type != AST_OPERATOR && node->type != AST_WRITE && node->type != AST_DECLARATION)
    {
        printTreeHelper(node->left, level + 1);
        printTreeHelper(node->right, level + 1);
    }

    if (node->next)
    {
        printTreeHelper(node->next, level);
    }
}

void printAST(NODPTR root)
{
    printf("\nAbstract Syntax Tree:\n");
    printTreeHelper(root, 0);
}

int evaluateExpr(NODPTR root)
{
    if (!root)
        return 0;

    switch (root->type)
    {
    case AST_NUMBER:
        return root->value;
    case AST_IDENTIFIER:
    {
        for (int i = 0; i < symbolCount; i++)
        {
            if (strcmp(symbolTable[i].name, root->name) == 0)
            {
                return symbolTable[i].value;
            }
        }
        fprintf(stderr, "Error: Undefined variable %s\n", root->name);
        exit(EXIT_FAILURE);
    }
    case AST_OPERATOR:
    {
        int left = evaluateExpr(root->left);
        int right = evaluateExpr(root->right);
        switch (root->op)
        {
        case OP_PLUS:
            return left + right;
        case OP_MINUS:
            return left - right;
        case OP_MULTIPLY:
            return left * right;
        case OP_DIVIDE:
            if (right == 0)
            {
                fprintf(stderr, "Error: Division by zero\n");
                exit(EXIT_FAILURE);
            }
            return left / right;
        case OP_MODULO:
            return left % right;
        default:
            return 0;
        }
    }
    default:
        return 0;
    }
}

void executeStmt(NODPTR stmt)
{
    if (!stmt)
        return;

    switch (stmt->type)
    {
    case AST_ASSIGNMENT:
    {
        if (!stmt->left || stmt->left->type != AST_IDENTIFIER)
        {
            fprintf(stderr, "Error: Invalid assignment target\n");
            exit(EXIT_FAILURE);
        }
        int value = evaluateExpr(stmt->right);
        char *name = stmt->left->name;
        for (int i = 0; i < symbolCount; i++)
        {
            if (strcmp(symbolTable[i].name, name) == 0)
            {
                symbolTable[i].value = value;
                return;
            }
        }
        fprintf(stderr, "Error: Variable %s not declared\n", name);
        exit(EXIT_FAILURE);
    }
    case AST_WRITE:
    {
        printf("%d\n", evaluateExpr(stmt->left));
        break;
    }
    default:
        fprintf(stderr, "Error: Unknown statement type\n");
    }
}

void evaluateProgram(NODPTR root)
{
    if (!root || root->type != AST_PROGRAM)
        return;

    NODPTR decls = root->left;
    if (decls && decls->type == AST_DECLARATION)
    {
        NODPTR var = decls->left;
        while (var)
        {
            var = var->right;
        }
    }

    NODPTR current = root->right;
    while (current)
    {
        executeStmt(current);
        current = current->next;
    }
}

void printSymbolTable()
{
    printf("\nSymbol Table:\n");
    printf("------------------------------------\n");
    printf("Name            Value           Declared\n");
    printf("------------------------------------\n");
    for (int i = 0; i < symbolCount; i++)
    {
        printf("%-15s %-15d %s\n",
               symbolTable[i].name,
               symbolTable[i].value,
               symbolTable[i].isDeclared ? "Yes" : "No");
    }
    printf("------------------------------------\n");
}
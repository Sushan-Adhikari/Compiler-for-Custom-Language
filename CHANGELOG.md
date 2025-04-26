# CHANGELOG

## Week 4 - MIPS Assembly Code Generation from .sil files (April 26, 2025)

### What I Did

- Extended the code of Assignment 3 to generate .s file:
  - Implemented MIPS assembly code generation for the SIL language
  - Created functions to translate AST nodes into corresponding MIPS instructions
  - Added support for variables, arrays, arithmetic operations, and control structures
  - Generated properly formatted MIPS assembly output with correct register usage
  - Implemented memory management for variables and arrays in the .bss section
  - Added support for system calls (scanf/printf) for input/output operations

### Steps Followed

- Created helper functions for MIPS code generation (newLabel, generateMIPSCode)
- Implemented expression evaluation in MIPS (generateExpression)
- Added support for variable assignments and array operations
- Implemented control structures (if-else statements and for loops)
- Added break statement functionality within loops
- Created proper function prologue and epilogue for the main function
- Ensured correct register usage and memory management throughout the code
- Added proper formatting for the output assembly file

### Implementation Details

- Used registers efficiently to evaluate complex expressions
- Implemented array access with proper index calculation and bounds checking
- Created label generation system for control flow statements
- Added support for nested control structures
- Implemented proper stack frame management
- Generated standard-compliant MIPS assembly code that works with GCC

## Week 3 - Abstract Syntax Tree (AST) and Symbol Table for Assignment 2 Extended for Support of If then, Else if, Else, For, 1D Array (March 9, 2025)

### What I Did

- Implemented AST and Symbol Table for the assignment:
  - Created an Abstract Syntax Tree (AST) for parsing expressions with 1D Array, For, If then, else if, and else statements
  - Improved the functionality to print the AST for the added expressions
  - Built a symbol table to track variables and their values for these added expressions
  - Ensured that test case from GitHub produce the expected output

### Steps Followed

- Modified the Lex file for these expressions(for, if then, else if, else) and similarly for YACC file
- Printed the AST structure by modifying it for these added expressions
- Generated and printed the symbol table for these added expressions

## Week 2 - Abstract Syntax Tree (AST) and Symbol Table (February 10, 2025)

### What I Did

- Implemented AST and Symbol Table for the assignment:
  - Created an Abstract Syntax Tree (AST) for parsing expressions
  - Implemented functionality to print the AST
  - Built a symbol table to track variables and their values
  - Ensured that test cases from Moodle produce the expected output

### Steps Followed

- Created the AST
- Printed the AST structure
- Generated and printed the symbol table

### Additional Notes

- The test cases provided in Moodle include expected symbol table output
- Step 2 (printing AST) is also part of the required output

## Week 1 - Basic Calculator (January 13, 2025)

### What I Did

- Built a simple calculator:
  - The calculator can do addition, subtraction, multiplication, and division with integers
  - It uses the letters A to Z as variables
  - You can assign values to variables like A = 10
  - The calculator can evaluate expressions like B = 2 \* A + 5
- Set up project files:
  - Created the calculator/ folder
  - Made the calculator.l file for tokenizing input
  - Made the calculator.y file for understanding the calculator rules
  - Made the Makefile to build the program easily
  - Created the README.md file with my name and roll number
  - Created this CHANGELOG.md file to track progress

### File List

- calculator/calculator.l: Lexer for the calculator
- calculator/calculator.y: Parser for the calculator
- calculator/Makefile: Build instructions for the calculator
- README.md: Project info
- CHANGELOG.md: This file

### Git Usage

- Used .gitignore to ignore build files
- Created a tag calculator after all the changes

### Implementation Notes

- Modified base code to:
  - Use an array to store variable values
  - Implement only integer operations
  - Add basic error checking (e.g., dividing by zero)

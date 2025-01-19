# Changelog

This document records the changes made to the lab assignments.

## Week 1 - Basic Calculator (January 13, 2025)

### What I Did

- **Built a simple calculator:**
  - The calculator can do addition, subtraction, multiplication, and division with integers.
  - It uses the letters A to Z as variables.
  - You can assign values to variables like `A = 10`.
  - The calculator can evaluate expressions like `B = 2 * A + 5`.
- **Set up project files:**
  - Created the `calculator/` folder.
  - Made the `calculator.l` file for tokenizing input.
  - Made the `calculator.y` file for understanding the calculator rules.
  - Made the `Makefile` to build the program easily.
  - Created the `README.md` file with my name and roll number.
  - Created this `CHANGELOG.md` file to track progress.

### File List

- `calculator/calculator.l`: Lexer for the calculator.
- `calculator/calculator.y`: Parser for the calculator.
- `calculator/Makefile`: Build instructions for the calculator.
- `README.md`: Project info.
- `CHANGELOG.md`: This file.

### Git Usage

- Used `.gitignore` to ignore build files.
- Created a tag `calculator` after all the changes.

### Implementation Notes

- Modified base code to:
  - Use array to store variable values.
  - Implemented only integer operations.
  - Added basic error checking (e.g., dividing by zero).

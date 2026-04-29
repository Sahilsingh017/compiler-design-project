# C Subset Compiler with UI Visualization

This project implements a compiler for a subset of the C programming language, featuring a web-based UI for input and visualization of each compiler phase.

## Features

- **Lexical Analysis**: Tokenizes the input C code using Flex.
- **Syntax Analysis**: Parses tokens using Yacc/Bison.
- **Semantic Analysis**: Checks for variable declarations and type compatibility.
- **Intermediate Code Generation**: Generates Three Address Code (TAC).
- **Code Optimization**: Performs simple optimizations like constant folding and dead code elimination.
- **Target Code Generation**: Produces pseudo assembly code.
- **Web UI**: HTML/CSS/JavaScript interface for code input and phase visualization.

## Supported C Subset

- Variable declarations (int, char)
- Arithmetic expressions (+, -, *, /)
- Assignment statements
- if-else statements
- while loops
- return statements

## Project Structure

```
.
├── compiler/          # C compiler implementation
│   ├── src/          # Source files (lex.l, parser.y)
│   ├── include/      # Header files
│   └── Makefile      # Build script
├── ui/               # Web interface
│   ├── index.html    # Main HTML page
│   ├── css/          # Stylesheets
│   └── js/           # JavaScript files
├── server/           # Node.js backend
│   ├── server.js     # Express server
│   └── package.json  # Dependencies
└── README.md         # This file
```

## Setup and Installation

1. **Install Dependencies**:
   - Flex and Bison (for lexical and syntax analysis)
   - GCC (for compiling C code)
   - Node.js (for the backend server)

2. **Build the Compiler**:
   ```bash
   cd compiler
   make
   ```

3. **Install Server Dependencies**:
   ```bash
   cd server
   npm install
   ```

4. **Run the Application**:
   ```bash
   cd server
   npm start
   ```
   Open http://localhost:3000 in your browser.

## Usage

1. Enter C code in the text area.
2. Click "Compile".
3. View the output of each compiler phase in the respective sections.

## Development

- Modify `compiler/src/lex.l` for lexical analysis changes.
- Modify `compiler/src/parser.y` for syntax analysis changes.
- Update `ui/` files for UI changes.
- Modify `server/server.js` for backend changes.

## Contributing

This is a team project. Please follow standard Git practices for collaboration.
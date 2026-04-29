const express = require('express');
const bodyParser = require('body-parser');
const { exec } = require('child_process');
const path = require('path');
const fs = require('fs');

const app = express();
const PORT = 3000;

// Middleware
app.use(bodyParser.json());
app.use(express.static(path.join(__dirname, '../ui')));

// Compile endpoint
app.post('/compile', (req, res) => {
    const { code } = req.body;
    if (!code) {
        return res.status(400).json({ error: 'No code provided' });
    }

    // Write code to a temporary file
    const tempFile = path.join(__dirname, 'temp.c');
    fs.writeFileSync(tempFile, code);

    // Run the compiler (assuming it's built and in ../compiler/compiler)
    const compilerPath = path.join(__dirname, '../compiler/compiler');
    exec(`${compilerPath} < ${tempFile}`, (error, stdout, stderr) => {
        // Clean up temp file
        fs.unlinkSync(tempFile);

        if (error) {
            return res.status(500).json({ error: stderr || error.message });
        }

        // For now, just return the output as lexical analysis
        // In a real implementation, you'd need to modify the compiler to output each phase separately
        res.json({
            lexical: stdout,
            syntax: 'Syntax analysis output here',
            semantic: 'Semantic analysis output here',
            intermediate: 'Intermediate code here',
            optimization: 'Optimized code here',
            target: 'Target code here'
        });
    });
});

app.listen(PORT, () => {
    console.log(`Server running on http://localhost:${PORT}`);
});
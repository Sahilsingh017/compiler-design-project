document.getElementById('compile-btn').addEventListener('click', async () => {
    const code = document.getElementById('code-input').value;
    if (!code.trim()) {
        alert('Please enter some C code.');
        return;
    }

    try {
        const response = await fetch('/compile', {
            method: 'POST',
            headers: {
                'Content-Type': 'application/json',
            },
            body: JSON.stringify({ code }),
        });

        if (!response.ok) {
            throw new Error('Compilation failed');
        }

        const result = await response.json();

        // Display outputs
        document.getElementById('lexical-output').textContent = result.lexical || 'No output';
        document.getElementById('syntax-output').textContent = result.syntax || 'No output';
        document.getElementById('semantic-output').textContent = result.semantic || 'No output';
        document.getElementById('intermediate-output').textContent = result.intermediate || 'No output';
        document.getElementById('optimization-output').textContent = result.optimization || 'No output';
        document.getElementById('target-output').textContent = result.target || 'No output';
    } catch (error) {
        alert('Error: ' + error.message);
    }
});
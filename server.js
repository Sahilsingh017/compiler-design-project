const express = require("express");
const fs = require("fs");
const { exec } = require("child_process");
const cors = require("cors");

const app = express();

app.use(cors());
app.use(express.json());
app.use(express.static("ui"));   // ✅ IMPORTANT LINE

// Receive code
app.post("/run", (req, res) => {
    console.log("Received:", req.body.code);

    fs.writeFileSync("input.c", req.body.code);

    exec("gcc lexer.c -o lexer && lexer", (err) => {
        if (err) {
            console.error(err);
            return res.send("Error");
        }
        res.send("Done");
    });
});

// Send output
app.get("/output", (req, res) => {
    const data = fs.readFileSync("output.txt", "utf8");
    res.send(data);
});

app.listen(3000, () => console.log("Server running on port 3000"));

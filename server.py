"""
Simplified C Compiler  –  local development server
Run:  python server.py
Then open:  http://localhost:5000
"""

import subprocess, os, sys, json, tempfile, threading
from http.server import HTTPServer, BaseHTTPRequestHandler

# ------------------------------------------------------------------ #
# Locate the compiled binary                                           #
# ------------------------------------------------------------------ #
SCRIPT_DIR  = os.path.dirname(os.path.abspath(__file__))
BUILD_DIR   = os.path.join(SCRIPT_DIR, "compiler")
BINARY_NAME = "compiler.exe" if sys.platform == "win32" else "compiler"
BINARY_PATH = os.path.join(BUILD_DIR, BINARY_NAME)

# UI directory
UI_DIR = os.path.join(SCRIPT_DIR, "ui")


def build_compiler():
    """Compile the C backend if binary is missing or out-of-date."""
    sources = ["main.c", "lexer.c", "parser.c", "semantic.c",
               "icg.c", "optimizer.c", "codegen.c"]
    src_paths = [os.path.join(BUILD_DIR, s) for s in sources]

    # Check if rebuild is needed
    if os.path.exists(BINARY_PATH):
        bin_mtime = os.path.getmtime(BINARY_PATH)
        if all(os.path.getmtime(s) <= bin_mtime for s in src_paths
               if os.path.exists(s)):
            return True, "Binary up-to-date"

    cmd = ["gcc", "-O2", "-o", BINARY_PATH] + src_paths
    result = subprocess.run(cmd, capture_output=True, text=True)
    if result.returncode != 0:
        return False, result.stderr
    return True, "Build successful"


def run_compiler(source_code: str) -> dict:
    """Feed source_code to the compiler binary via stdin; return parsed JSON."""
    ok, msg = build_compiler()
    if not ok:
        return {"error": f"Build failed: {msg}"}

    try:
        proc = subprocess.run(
            [BINARY_PATH],
            input=source_code,
            capture_output=True,
            text=True,
            timeout=10
        )
        if proc.returncode != 0 and not proc.stdout:
            return {"error": proc.stderr or "Compiler crashed with no output"}
        return json.loads(proc.stdout)
    except subprocess.TimeoutExpired:
        return {"error": "Compiler timed out"}
    except json.JSONDecodeError as e:
        return {"error": f"Invalid JSON from compiler: {e}"}
    except Exception as e:
        return {"error": str(e)}


# ------------------------------------------------------------------ #
# HTTP handler                                                          #
# ------------------------------------------------------------------ #
class Handler(BaseHTTPRequestHandler):

    def log_message(self, fmt, *args):
        pass  # suppress default log noise

    def send_json(self, data, status=200):
        body = json.dumps(data).encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Access-Control-Allow-Origin", "*")
        self.end_headers()
        self.wfile.write(body)

    def serve_file(self, path, mime):
        try:
            with open(path, "rb") as f:
                data = f.read()
            self.send_response(200)
            self.send_header("Content-Type", mime)
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)
        except FileNotFoundError:
            self.send_response(404)
            self.end_headers()
            self.wfile.write(b"Not found")

    def do_OPTIONS(self):
        self.send_response(200)
        self.send_header("Access-Control-Allow-Origin", "*")
        self.send_header("Access-Control-Allow-Methods", "POST, GET, OPTIONS")
        self.send_header("Access-Control-Allow-Headers", "Content-Type")
        self.end_headers()

    def do_GET(self):
        path = self.path.split("?")[0]
        if path == "/" or path == "/index.html":
            self.serve_file(os.path.join(UI_DIR, "index.html"), "text/html")
        elif path == "/style.css":
            self.serve_file(os.path.join(UI_DIR, "style.css"), "text/css")
        elif path == "/script.js":
            self.serve_file(os.path.join(UI_DIR, "script.js"), "application/javascript")
        elif path == "/build":
            ok, msg = build_compiler()
            self.send_json({"success": ok, "message": msg})
        else:
            self.send_response(404)
            self.end_headers()

    def do_POST(self):
        if self.path == "/compile":
            length = int(self.headers.get("Content-Length", 0))
            body = self.rfile.read(length).decode("utf-8")
            try:
                payload = json.loads(body)
                source = payload.get("source", "")
            except Exception:
                source = body

            result = run_compiler(source)
            self.send_json(result)
        else:
            self.send_response(404)
            self.end_headers()


# ------------------------------------------------------------------ #
# Entry point                                                           #
# ------------------------------------------------------------------ #
if __name__ == "__main__":
    PORT = 5000
    # Attempt initial build
    print("🔨  Building C compiler backend...")
    ok, msg = build_compiler()
    if ok:
        print(f"✅  {msg}")
    else:
        print(f"⚠️   Build warning: {msg}")
        print("    Make sure GCC is installed and on PATH.")

    server = HTTPServer(("", PORT), Handler)
    print(f"\n🚀  Simplified C Compiler UI running at  http://localhost:{PORT}")
    print("    Press Ctrl+C to stop.\n")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\n🛑  Server stopped.")

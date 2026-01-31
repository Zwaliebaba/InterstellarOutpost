from tree_sitter import Parser
from tree_sitter_language_pack import get_language
import re
import sys
from pathlib import Path

CPP_LANG = get_language("cpp")
parser = Parser()
parser.language = CPP_LANG

PRINTF_MAP = {
    "%d": "{}",
    "%i": "{}",
    "%u": "{}",
    "%f": "{}",
    "%lf": "{}",
    "%s": "{}",
    "%c": "{}",
    "%p": "{:p}",
    "%x": "{:x}",
    "%X": "{:X}",
}

def convert_format(fmt):
    for k, v in PRINTF_MAP.items():
        fmt = fmt.replace(k, v)
    fmt = re.sub(r"%(\.\d+)?[a-zA-Z]", "{}", fmt)
    return fmt

def split_args(s):
    depth = 0
    cur = ""
    out = []
    for c in s:
        if c == "," and depth == 0:
            out.append(cur)
            cur = ""
        else:
            if c == "(":
                depth += 1
            elif c == ")":
                depth -= 1
            cur += c
    out.append(cur)
    return [x.strip() for x in out if x.strip()]

def process_file(path):
    code = path.read_text(encoding="utf8", errors="ignore")
    tree = parser.parse(bytes(code, "utf8"))
    root = tree.root_node
    edits = []

    def visit(node):
        if node.type == "call_expression":
            fn = node.child_by_field_name("function")
            if fn and code[fn.start_byte:fn.end_byte] == "DBERROR":
                args = node.child_by_field_name("arguments")
                inner = code[args.start_byte:args.end_byte].strip()

                # remove outer parentheses (supports single or double)
                if inner.startswith("(") and inner.endswith(")"):
                    inner = inner[1:-1].strip()
                if inner.startswith("(") and inner.endswith(")"):
                    inner = inner[1:-1].strip()

                parts = split_args(inner)
                if not parts:
                    return

                fmt = parts[0]
                if not fmt.startswith('"'):
                    return

                fmt_text = fmt.strip('"')
                new_fmt = convert_format(fmt_text)

                new_call = f'Fatal("{new_fmt}"'
                if len(parts) > 1:
                    new_call += ", " + ", ".join(parts[1:])
                new_call += ")"

                print("REWRITE:", path)
                print("  OLD:", code[node.start_byte:node.end_byte])
                print("  NEW:", new_call)
                print()

                edits.append((node.start_byte, node.end_byte, new_call))

        for c in node.children:
            visit(c)

    visit(root)

    for start, end, text in reversed(edits):
        code = code[:start] + text + code[end:]

    if edits:
        path.write_text(code, encoding="utf8")

def main(root):
    print("Script started, root =", root)
    for path in Path(root).rglob("*"):
        if path.suffix.lower() in [".cpp", ".h", ".hpp"]:
            process_file(path)

if __name__ == "__main__":
    main(sys.argv[1])

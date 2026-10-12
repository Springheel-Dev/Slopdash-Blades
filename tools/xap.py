"""Reads the original Xbox dashboard's scene scripts (.xap): VRML97 with the
dashboard's own nodes (Level, Layer, Waver, MaxMaterial...) and JavaScript
functions, which are kept as text and not run.

    python tools/xap.py <file.xap>          (prints the node tree)

parse(text) -> [Node]; a Node has .type, .name (DEF), .fields {name: value}
and .functions {name: source}. A value is a number list, a string, a bool, a
Node, or a list of those.
"""
import re
import sys

TOKEN = re.compile(r'''
    (?P<ws>\s+|//[^\n]*|/\*.*?\*/|,) |
    (?P<str>"(?:[^"\\]|\\.)*") |
    (?P<num>[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?\b) |
    (?P<word>[A-Za-z_][A-Za-z0-9_\-]*) |
    (?P<sym>[{}\[\]();=.!<>&|+*/%?:-])
''', re.S | re.X)


class Node:
    def __init__(self, type_, name=None):
        self.type, self.name = type_, name
        self.fields = {}
        self.functions = {}

    def children(self):
        out = []
        for k in ("children", "shell"):
            v = self.fields.get(k)
            if isinstance(v, Node):
                out.append(v)
            elif isinstance(v, list):
                out += [c for c in v if isinstance(c, Node)]
        return out

    def __repr__(self):
        return "<%s %s>" % (self.type, self.name or "")


class Parser:
    def __init__(self, text):
        self.text = text
        self.toks = []
        for m in TOKEN.finditer(text):
            if m.lastgroup == "ws":
                continue
            self.toks.append((m.lastgroup, m.group(), m.start()))
        self.i = 0
        self.defs = {}

    def peek(self, k=0):
        j = self.i + k
        return self.toks[j] if j < len(self.toks) else (None, None, len(self.text))

    def take(self):
        t = self.peek()
        self.i += 1
        return t

    def skip_balanced(self, open_, close):
        depth = 0
        while self.i < len(self.toks):
            kind, v, _ = self.take()
            if v == open_:
                depth += 1
            elif v == close:
                depth -= 1
                if depth == 0:
                    return

    def function(self):
        """'function' name (args) { body }: returns (name, source)."""
        start = self.peek()[2]
        self.take()                             # function
        name = self.take()[1]
        self.skip_balanced("(", ")")
        self.skip_balanced("{", "}")
        end = self.toks[self.i - 1][2] + 1
        return name, self.text[start:end]

    def statement(self):
        """A top-level script statement (var ...; or anything else up to ';')."""
        while self.i < len(self.toks):
            kind, v, _ = self.take()
            if v == ";":
                return
            if v == "{":
                self.i -= 1
                self.skip_balanced("{", "}")
                return

    def node(self):
        kind, v, _ = self.peek()
        name = None
        if v == "USE":
            self.take()
            ref = self.take()[1]
            return self.defs.get(ref, Node("USE", ref))
        if v == "DEF":
            self.take()
            name = self.take()[1]
        type_ = self.take()[1]
        n = Node(type_, name)
        if name:
            self.defs[name] = n
        if self.peek()[1] != "{":
            return n                            # "DEF theConfig Config" with no body
        self.take()
        while self.i < len(self.toks) and self.peek()[1] != "}":
            self.member(n)
        self.take()
        return n

    def member(self, n):
        kind, v, _ = self.peek()
        if v == "function":
            fname, src = self.function()
            n.functions[fname] = src
            return
        if kind != "word":
            self.take()                         # stray punctuation
            return
        field = self.take()[1]
        if field in ("control", "path", "shell", "viewpoint", "appearance", "material", "texture", "geometry",
                     "backdrop") or self.is_node_start():
            if self.is_node_start():
                n.fields[field] = self.node()
                return
        n.fields[field] = self.value()

    def is_node_start(self):
        kind, v, _ = self.peek()
        if v in ("DEF", "USE"):
            return True
        return kind == "word" and v not in ("true", "false", "TRUE", "FALSE", "NULL") and self.peek(1)[1] == "{"

    def value(self):
        kind, v, _ = self.peek()
        if v == "[":
            self.take()
            out = []
            while self.i < len(self.toks) and self.peek()[1] != "]":
                if self.is_node_start():
                    out.append(self.node())
                elif self.peek()[0] == "word" and self.peek()[1] not in ("true", "false", "TRUE", "FALSE"):
                    out.append(self.node())     # a node without a body
                else:
                    out.append(self.scalar())
            self.take()
            return out
        if self.is_node_start():
            return self.node()
        if kind == "num":
            nums = []
            while self.peek()[0] == "num":
                nums.append(float(self.take()[1]))
            return nums
        return self.scalar()

    def scalar(self):
        kind, v, _ = self.take()
        if kind == "str":
            return v[1:-1]
        if kind == "num":
            return [float(v)]
        if v in ("true", "TRUE"):
            return True
        if v in ("false", "FALSE"):
            return False
        return v

    def scene(self):
        nodes, functions = [], {}
        while self.i < len(self.toks):
            kind, v, _ = self.peek()
            if v == "function":
                fname, src = self.function()
                functions[fname] = src
            elif v in ("var", "if", "for", "while"):
                self.statement()
            elif kind == "word" and (v in ("DEF", "USE") or self.peek(1)[1] == "{" or self.peek(2)[1] == "{"):
                nodes.append(self.node())
            else:
                self.take()
        return nodes, functions


def parse(text):
    p = Parser(text)
    nodes, functions = p.scene()
    return nodes, functions, p.defs


def dump(n, depth=0):
    fields = {k: v for k, v in n.fields.items() if not isinstance(v, (Node, list)) or
              (isinstance(v, list) and v and not isinstance(v[0], Node))}
    print("%s%s %s %s" % ("  " * depth, n.type, n.name or "", fields))
    for k, v in n.fields.items():
        if isinstance(v, Node) and k not in ("children",):
            print("%s  .%s:" % ("  " * depth, k))
            dump(v, depth + 2)
    for c in n.children():
        dump(c, depth + 1)


if __name__ == "__main__":
    nodes, functions, defs = parse(open(sys.argv[1], encoding="latin-1").read())
    for n in nodes:
        dump(n)
    print("%d top-level nodes, %d functions, %d DEFs" % (len(nodes), len(functions), len(defs)))

"""Loss-minimizing parser for SIMISA-style parenthesized text files."""
from __future__ import annotations

from dataclasses import dataclass, field
from pathlib import Path
import re
from typing import Iterable, Iterator, Union


@dataclass
class Node:
    name: str
    items: list[Union["Node", str]] = field(default_factory=list)

    def children(self, name: str | None = None) -> list["Node"]:
        found = [x for x in self.items if isinstance(x, Node)]
        return found if name is None else [x for x in found if x.name.casefold() == name.casefold()]

    def first(self, name: str) -> "Node | None":
        return next((x for x in self.children(name)), None)

    def values(self) -> list[str]:
        return [x for x in self.items if isinstance(x, str)]

    def scalar(self, default: str | None = None) -> str | None:
        vals = self.values()
        if not vals:
            return default
        # SIMISA often represents long strings as "part1" + "part2".
        return ("".join(v for v in vals if v != "+") if "+" in vals else " ".join(vals))

    def to_dict(self):
        return {
            "name": self.name,
            "items": [
                x.to_dict() if isinstance(x, Node) else {"value": x}
                for x in self.items
            ],
        }


_TOKEN = re.compile(
    r'"(?:\\.|[^"\\])*"|[()]|\+|[^\s()]+',
    re.DOTALL,
)


def decode_text(data: bytes) -> str:
    if data.startswith(b"\xff\xfe") or data.startswith(b"\xfe\xff"):
        return data.decode("utf-16")
    if data.startswith(b"\xef\xbb\xbf"):
        return data.decode("utf-8-sig")
    # MSTS/RTS text files are often UTF-16 LE even without a BOM.
    if b"\x00" in data[:128]:
        try:
            return data.decode("utf-16-le")
        except UnicodeDecodeError:
            pass
    for enc in ("utf-8", "cp1251", "cp1252"):
        try:
            return data.decode(enc)
        except UnicodeDecodeError:
            continue
    return data.decode("utf-8", errors="replace")


def _unquote(token: str) -> str:
    if len(token) >= 2 and token[0] == '"' and token[-1] == '"':
        body = token[1:-1]
        # Preserve common MSTS escape sequences and decode escaped quotes/backslashes.
        body = body.replace(r'\"', '"').replace(r'\\', '\\')
        body = body.replace(r'\n', '\n').replace(r'\t', '\t')
        return body
    return token


def tokenize(text: str) -> Iterator[str]:
    # SIMISA signature is a standalone header, not part of the parenthesized tree.
    text = re.sub(r"(?m)^\s*SIMISA[^\r\n]*", "", text, count=1)
    for match in _TOKEN.finditer(text):
        yield _unquote(match.group(0))


class ParseError(ValueError):
    pass


def parse(text: str) -> list[Node]:
    tokens = list(tokenize(text))
    pos = 0
    roots: list[Node] = []

    def parse_node() -> Node:
        nonlocal pos
        if pos >= len(tokens):
            raise ParseError("Unexpected end of file while reading node name")
        name = tokens[pos]
        pos += 1
        if pos >= len(tokens) or tokens[pos] != "(":
            raise ParseError(f"Expected '(' after node {name!r}")
        pos += 1
        node = Node(name)
        while pos < len(tokens) and tokens[pos] != ")":
            if pos + 1 < len(tokens) and tokens[pos + 1] == "(":
                node.items.append(parse_node())
            else:
                node.items.append(tokens[pos])
                pos += 1
        if pos >= len(tokens):
            raise ParseError(f"Unclosed block {name!r}")
        pos += 1
        return node

    while pos < len(tokens):
        if tokens[pos] in (")", "+"):
            raise ParseError(f"Unexpected token {tokens[pos]!r} at position {pos}")
        if pos + 1 >= len(tokens) or tokens[pos + 1] != "(":
            # Non-block top-level residue is retained as a synthetic raw node.
            roots.append(Node("_RAW", [tokens[pos]]))
            pos += 1
        else:
            roots.append(parse_node())
    return roots


def parse_file(path: str | Path) -> list[Node]:
    raw = Path(path).read_bytes()
    return parse(decode_text(raw))


def find_all(nodes: Iterable[Node], name: str) -> list[Node]:
    result: list[Node] = []
    wanted = name.casefold()
    for node in nodes:
        if node.name.casefold() == wanted:
            result.append(node)
        result.extend(find_all(node.children(), name))
    return result


def first(nodes: Iterable[Node], name: str) -> Node | None:
    return next(iter(find_all(nodes, name)), None)

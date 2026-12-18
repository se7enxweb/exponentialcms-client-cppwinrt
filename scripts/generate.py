#!/usr/bin/env python3
"""Generates the C++/WinRT layer of the Exponential client from schema/exponential-core.openapi.json.

    python3 scripts/generate.py [schema] [header]
    (default: schema/exponential-$CONTRACT.openapi.json with CONTRACT=core|extended, default core; include/exponential/winrt/api.h)

It runs on the development host (Python 3, no packages) and its output is committed, so building the client needs no
Python. It walks the contract the way the C generator of the Amiga, Win32 and DOS clients does, and writes:

    every object schema       a struct exponential::<Name> with raw (the JsonObject) and a field per property,
                              and detail::read(JsonObject, <Name>&), its decoder
    every operation           <OperationId>Async() on the client (detail::ClientOperations<D>, which Client derives
                              from), GET, POST, PUT, PATCH and DELETE: path parameters and required query parameters
                              are arguments, then the request body of a write operation (an IJsonValue: a JsonObject
                              or a JsonValue, sent as application/json; nullptr when the contract makes it optional),
                              the optional query parameters a <OperationId>Params struct; the answer is a
                              Task<<Name>>, or a Task<IJsonValue> when the contract gives no type

The field types:

    string                    std::optional<winrt::hstring>     nullopt when null or absent
    integer                   std::optional<int64_t>
    number                    std::optional<double>
    boolean                   std::optional<bool>
    object schema ($ref)      std::shared_ptr<<Name>>           also oneOf [$ref, null]; nullptr when null or absent
    inline object             std::shared_ptr<<Owner><Field>>   a struct of its own
    array of strings/ints     std::vector<winrt::hstring> / std::vector<int64_t>
    array of object schemas   std::vector<<Name>>
    anything else             winrt::Windows::Data::Json::IJsonValue   (free objects, unions, lists of lists)

Never edit the output: change this script and run it.
"""
import json
import os
import re
import sys

SCHEMA = sys.argv[1] if len(sys.argv) > 1 else f"schema/exponential-{os.environ.get('CONTRACT', 'core')}.openapi.json"
HEADER = sys.argv[2] if len(sys.argv) > 2 else "include/exponential/winrt/api.h"

doc = json.load(open(SCHEMA))
schemas = doc["components"]["schemas"]
parameters = doc["components"].get("parameters", {})
schema_hash = doc["info"].get("x-exponential-schema-hash", "")

# C++ keywords and the names the generated structs and the client use themselves
RESERVED = {"alignas", "alignof", "and", "asm", "auto", "bool", "break", "case", "catch", "char", "class", "concept",
            "const", "consteval", "constexpr", "continue", "co_await", "co_return", "co_yield", "decltype", "default",
            "delete", "do", "double", "else", "enum", "explicit", "export", "extern", "false", "float", "for", "friend",
            "goto", "if", "inline", "int", "long", "mutable", "namespace", "new", "noexcept", "not", "nullptr",
            "operator", "or", "private", "protected", "public", "register", "requires", "return", "short", "signed",
            "sizeof", "static", "struct", "switch", "template", "this", "throw", "true", "try", "typedef", "typeid",
            "typename", "union", "unsigned", "using", "virtual", "void", "volatile", "while", "xor", "raw"}
# and the local names of a generated operation, which its arguments must not take
LOCALS = {"params", "self", "url", "o", "answer"}

SPDX = ("// SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x\n"
        "// SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later")


def snake(name, argument=False):
    s = re.sub(r"(?<=[a-z0-9])([A-Z])", r"_\1", name)
    s = re.sub(r"(?<=[A-Z])([A-Z][a-z])", r"_\1", s).replace("-", "_").lower()
    s = re.sub(r"[^a-z0-9_]", "_", s)
    if s[0].isdigit():
        s = "_" + s
    return s + "_" if s in RESERVED or (argument and s in LOCALS) else s


def pascal(name):
    parts = re.split(r"[^A-Za-z0-9]+", name)
    return "".join(p[:1].upper() + p[1:] for p in parts if p)


def ref_name(ref):
    return ref.rsplit("/", 1)[-1]


def target(name):
    """The schema a name maps to: an allOf of one reference is that reference's struct."""
    s = schemas.get(name, {})
    if "properties" in s:
        return name
    for part in s.get("allOf", []):
        if "$ref" in part:
            return target(ref_name(part["$ref"]))
    return None


def types_of(p):
    t = p.get("type")
    return t if isinstance(t, list) else ([t] if t else [])


def comment(text):
    text = (text or "").strip().splitlines()[0] if text else ""
    return text[:110]


def wide(text):
    return "L" + json.dumps(text)


structs = []
struct_names = set()


def single_ref(p):
    """The schema a property refers to when it is a $ref or a oneOf/anyOf of one $ref and null."""
    if "$ref" in p:
        return target(ref_name(p["$ref"]))
    alts = p.get("oneOf") or p.get("anyOf")
    if alts:
        refs = [a for a in alts if "$ref" in a]
        rest = [a for a in alts if "$ref" not in a and types_of(a) != ["null"]]
        if len(refs) == 1 and not rest:
            return target(ref_name(refs[0]["$ref"]))
    return None


JV = "winrt::Windows::Data::Json::IJsonValue"


def field(owner, prop, p):
    """(C++ declaration, decode statement) for one property; o is the JSON object, s the struct."""
    name = snake(prop)
    key = wide(prop)
    ref = single_ref(p)
    if ref:
        return (f"std::shared_ptr<{ref}> {name};", f"s.{name} = one<{ref}>(o, {key});")
    t = [x for x in types_of(p) if x != "null"]
    if "oneOf" in p or "anyOf" in p or len(t) != 1:
        return (f"{JV} {name}{{ nullptr }};", f"s.{name} = node(o, {key});")
    t = t[0]
    if t == "string":
        return (f"std::optional<winrt::hstring> {name};", f"s.{name} = str(o, {key});")
    if t == "integer":
        return (f"std::optional<int64_t> {name};", f"s.{name} = integer(o, {key});")
    if t == "number":
        return (f"std::optional<double> {name};", f"s.{name} = number(o, {key});")
    if t == "boolean":
        return (f"std::optional<bool> {name};", f"s.{name} = boolean(o, {key});")
    if t == "object" and "properties" in p:
        cname = owner + pascal(prop)
        add_struct(cname, p)
        return (f"std::shared_ptr<{cname}> {name};", f"s.{name} = one<{cname}>(o, {key});")
    if t == "array":
        items = p.get("items", {})
        iref = single_ref(items)
        if iref:
            return (f"std::vector<{iref}> {name};", f"s.{name} = list<{iref}>(o, {key});")
        it = [x for x in types_of(items) if x != "null"]
        if it == ["string"]:
            return (f"std::vector<winrt::hstring> {name};", f"s.{name} = strings(o, {key});")
        if it == ["integer"]:
            return (f"std::vector<int64_t> {name};", f"s.{name} = integers(o, {key});")
    return (f"{JV} {name}{{ nullptr }};", f"s.{name} = node(o, {key});")


def add_struct(cname, s):
    if cname in struct_names:
        return
    struct_names.add(cname)
    entry = {"name": cname, "description": s.get("description") or cname, "fields": []}
    structs.append(entry)
    for prop, p in s["properties"].items():
        entry["fields"].append((prop, p.get("description"), field(cname, prop, p)))


for name, s in schemas.items():
    if "properties" in s:
        add_struct(name, s)

aliases = [(name, target(name)) for name, s in schemas.items() if "properties" not in s and target(name)]


def param(p):
    if "$ref" in p:
        p = parameters[ref_name(p["$ref"])]
    return p


operations = []
for path, ops in doc["paths"].items():
    for method, o in ops.items():
        if method not in ("get", "post", "put", "patch", "delete"):
            continue
        op_name = pascal(o["operationId"])
        args, code = [], []
        pending = ""
        for piece in re.split(r"(\{[^}]+\})", path):
            if not piece:
                continue
            if piece.startswith("{"):
                pname = piece[1:-1]
                p = next(param(x) for x in o.get("parameters", []) if param(x)["name"] == pname)
                if pending:
                    code.append(f"url.add({wide(pending)});")
                    pending = ""
                ctype = "int64_t" if "integer" in types_of(p.get("schema", {})) else "winrt::hstring"
                args.append((ctype, snake(pname, True)))
                code.append(f"url.segment({snake(pname, True)});")
            else:
                pending += piece
        if pending:
            code.append(f"url.add({wide(pending)});")
        optional = []
        for p in map(param, o.get("parameters", [])):
            if p["in"] != "query":
                continue
            ctype = "int64_t" if "integer" in types_of(p.get("schema", {})) else "winrt::hstring"
            if p.get("required"):
                args.append((ctype, snake(p["name"], True)))
                code.append(f"url.query({wide(p['name'])}, {snake(p['name'], True)});")
            else:
                optional.append((ctype, snake(p["name"]), p))
                code.append(f"url.query({wide(p['name'])}, params.{snake(p['name'])});")
        rb = o.get("requestBody") or {}
        body = "application/json" in rb.get("content", {})
        if body:
            args.append(("winrt::Windows::Data::Json::IJsonValue", "body" if rb.get("required") else "body = nullptr"))
        resp = o["responses"].get("200", {}).get("content", {}).get("application/json", {}).get("schema", {})
        cls = target(ref_name(resp["$ref"])) if "$ref" in resp else None
        rname = ref_name(resp["$ref"]) if cls else None
        operations.append({"name": op_name + "Async", "method": method.upper(), "body": body, "params": op_name + "Params" if optional else None,
                           "optional": optional, "path": path, "args": args, "code": code, "cls": cls,
                           "rname": rname, "summary": comment(o.get("summary") or o["operationId"]),
                           "id": o["operationId"]})

H = ["// api.h - the value types and operations of the Exponential content REST API (/api/content/v1).",
     "//",
     f"// Generated by scripts/generate.py from schema/exponential-core.openapi.json (OpenAPI {doc['openapi']},",
     f"// schema {schema_hash}); do not edit. Include exponential/winrt/client.h, which includes this file.",
     "//",
     SPDX,
     "#pragma once",
     "",
     "#include <cstdint>",
     "#include <memory>",
     "#include <optional>",
     "#include <vector>",
     "",
     "#include <winrt/Windows.Data.Json.h>",
     "",
     '#include "exponential/winrt/json.h"',
     '#include "exponential/winrt/task.h"',
     '#include "exponential/winrt/url.h"',
     "",
     "namespace exponential",
     "{",
     "    // The schema hash of the contract this client was generated from (compare Client::ServedSchema()).",
     f"    inline constexpr wchar_t schema_hash[] = {wide(schema_hash)};",
     ""]
for st in structs:
    H.append(f"    struct {st['name']};")
for alias, tgt in aliases:
    H.append(f"    using {alias} = {tgt};   // {comment(schemas[alias].get('description'))}")
H.append("")
for st in structs:
    H.append(f"    // {comment(st['description'])}")
    H.append(f"    struct {st['name']}")
    H.append("    {")
    H.append("        winrt::Windows::Data::Json::JsonObject raw{ nullptr };")
    for prop, desc, (decl, _) in st["fields"]:
        note = f"   // {comment(desc)}" if desc else ""
        H.append(f"        {decl}{note}")
    H.append("    };")
    H.append("")
H.append("    namespace detail")
H.append("    {")
for st in structs:
    H.append(f"        inline void read(winrt::Windows::Data::Json::JsonObject const& o, {st['name']}& s);")
H += ["",
      "        // An object member decoded into a T, or nullptr.",
      "        template <typename T>",
      "        std::shared_ptr<T> one(winrt::Windows::Data::Json::JsonObject const& o, wchar_t const* key)",
      "        {",
      "            auto member = object(o, key);",
      "            if (!member)",
      "            {",
      "                return nullptr;",
      "            }",
      "            auto value = std::make_shared<T>();",
      "            read(member, *value);",
      "            return value;",
      "        }",
      "",
      "        // The objects of an array member, each decoded into a T.",
      "        template <typename T>",
      "        std::vector<T> list(winrt::Windows::Data::Json::JsonObject const& o, wchar_t const* key)",
      "        {",
      "            std::vector<T> values;",
      "            auto items = array(o, key);",
      "            if (!items)",
      "            {",
      "                return values;",
      "            }",
      "            values.reserve(items.Size());",
      "            for (auto const& item : items)",
      "            {",
      "                if (item.ValueType() == winrt::Windows::Data::Json::JsonValueType::Object)",
      "                {",
      "                    read(item.GetObject(), values.emplace_back());",
      "                }",
      "            }",
      "            return values;",
      "        }",
      ""]
for st in structs:
    H.append(f"        inline void read(winrt::Windows::Data::Json::JsonObject const& o, {st['name']}& s)")
    H.append("        {")
    H.append("            s.raw = o;")
    for prop, desc, (_, stmt) in st["fields"]:
        H.append(f"            {stmt}")
    H.append("        }")
    H.append("")
H.append("    }")
H.append("")
for op in operations:
    if not op["params"]:
        continue
    H.append(f"    // The optional parameters of {op['name']}().")
    H.append(f"    struct {op['params']}")
    H.append("    {")
    for ctype, vname, p in op["optional"]:
        desc = comment(p.get("description"))
        H.append(f"        std::optional<{ctype}> {vname};" + (f"   // {desc}" if desc else ""))
    H.append("    };")
    H.append("")
H += ["    namespace detail",
      "    {",
      "        // The operations of the contract; Client derives from this with D = Client (GetAsync() does the",
      "        // request). Each operation copies the client (a reference to shared state) before its first suspension,",
      "        // so the Client object may go away while the operation runs.",
      "        template <typename D>",
      "        struct ClientOperations",
      "        {"]
for op in operations:
    sig = [f"{t} {n}" for t, n in op["args"]]
    if op["params"]:
        sig.append(f"{op['params']} params = {{}}")
    result = op["rname"] if op["cls"] else JV
    H.append(f"            // {op['summary']} {op['method']} {op['path']} ({op['id']})")
    H.append(f"            Task<{result}> {op['name']}({', '.join(sig)}) const")
    H.append("            {")
    H.append("                D self = static_cast<D const&>(*this);")
    H.append("                Url url;")
    for line in op["code"]:
        H.append(f"                {line}")
    if op["method"] != "GET":
        call = f"Send{{}}Async({wide(op['method'])}, url.str(), {'std::move(body)' if op['body'] else 'nullptr'})"
    else:
        call = "Get{}Async(url.str())"
    if op["cls"]:
        H.append(f"                auto o = co_await self.{call.format('Object')};")
        H.append(f"                {op['rname']} answer;")
        H.append("                read(o, answer);")
        H.append("                co_return answer;")
    else:
        H.append(f"                co_return co_await self.{call.format('')};")
    H.append("            }")
    H.append("")
H[-1:] = []
H += ["        };",
      "    }",
      "}",
      ""]

open(HEADER, "w", newline="\n").write("\n".join(H))
print(f"wrote {HEADER}: {len(structs)} structs, {len(operations)} operations, schema {schema_hash}")

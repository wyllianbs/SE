#include "Language.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>

#include <unistd.h>

namespace {

QString shellQuote(const QString &s)
{
    QString out = s;
    out.replace(QLatin1Char('\''), QLatin1String("'\\''"));
    return QLatin1Char('\'') + out + QLatin1Char('\'');
}

/** O arquivo (C/C++) define sua própria função main()? */
bool definesEntryPoint(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;
    const QString text = QString::fromUtf8(f.read(256 * 1024));
    static const QRegularExpression mainRe(QStringLiteral("\\bmain\\b\\s*\\("));
    return mainRe.match(text).hasMatch();
}

/** Substitui os marcadores numa única passada: o texto inserido (nomes de
 *  arquivo) nunca é reexaminado, então "a%b$(cmd).py" não vira código. */
QString expandOnce(const QString &tmpl, const QList<QPair<QString, QString>> &values)
{
    QString out;
    out.reserve(tmpl.size() + 128);
    for (int i = 0; i < tmpl.size();) {
        bool hit = false;
        for (const auto &[key, value] : values) {
            if (QStringView(tmpl).mid(i).startsWith(key)) {
                out += value;
                i += key.size();
                hit = true;
                break;
            }
        }
        if (!hit)
            out += tmpl.at(i++);
    }
    return out;
}

QList<Language> buildLanguages()
{
    QList<Language> list;

    list.append({QStringLiteral("c"), QStringLiteral("C"), {"c", "h"},
        {"auto", "break", "case", "const", "continue", "default", "do", "else", "enum", "extern",
         "for", "goto", "if", "inline", "register", "restrict", "return", "sizeof", "static",
         "struct", "switch", "typedef", "union", "volatile", "while", "true", "false", "NULL"},
        {"char", "double", "float", "int", "long", "short", "signed", "unsigned", "void",
         "size_t", "bool", "int8_t", "int16_t", "int32_t", "int64_t", "uint8_t", "uint16_t",
         "uint32_t", "uint64_t", "FILE"},
        "//", "/*", "*/",
        QStringLiteral("mkdir -p {out} && {tool} {flags} %F -o {out}/%b && {out}/%b")});

    list.append({QStringLiteral("cpp"), QStringLiteral("C++"), {"cpp", "cc", "cxx", "hpp", "hh", "hxx"},
        {"alignas", "alignof", "auto", "break", "case", "catch", "class", "const", "const_cast",
         "consteval", "constexpr", "constinit", "continue", "co_await", "co_return", "co_yield",
         "decltype", "default", "delete", "do", "dynamic_cast", "else", "enum", "explicit",
         "export", "extern", "false", "for", "friend", "goto", "if", "inline", "mutable",
         "namespace", "new", "noexcept", "nullptr", "operator", "private", "protected", "public",
         "reinterpret_cast", "requires", "return", "sizeof", "static", "static_assert",
         "static_cast", "struct", "switch", "template", "this", "thread_local", "throw", "true",
         "try", "typedef", "typeid", "typename", "union", "using", "virtual", "volatile", "while",
         "concept", "import", "module"},
        {"bool", "char", "char8_t", "char16_t", "char32_t", "double", "float", "int", "long",
         "short", "signed", "unsigned", "void", "wchar_t", "size_t", "string", "vector", "map",
         "set", "unique_ptr", "shared_ptr", "ostream", "istream", "std"},
        "//", "/*", "*/",
        QStringLiteral("mkdir -p {out} && {tool} {flags} %F -o {out}/%b && {out}/%b")});

    list.append({QStringLiteral("python"), QStringLiteral("Python"), {"py", "pyw"},
        {"and", "as", "assert", "async", "await", "break", "class", "continue", "def", "del",
         "elif", "else", "except", "finally", "for", "from", "global", "if", "import", "in", "is",
         "lambda", "nonlocal", "not", "or", "pass", "raise", "return", "try", "while", "with",
         "yield", "True", "False", "None", "match", "case", "self"},
        {"int", "float", "str", "bool", "list", "dict", "set", "tuple", "bytes", "object",
         "print", "len", "range", "input", "open", "type"},
        "#", "\"\"\"", "\"\"\"",
        QStringLiteral("{tool} {flags} %f")});

    list.append({QStringLiteral("rust"), QStringLiteral("Rust"), {"rs"},
        {"as", "async", "await", "break", "const", "continue", "crate", "dyn", "else", "enum",
         "extern", "false", "fn", "for", "if", "impl", "in", "let", "loop", "match", "mod", "move",
         "mut", "pub", "ref", "return", "self", "Self", "static", "struct", "super", "trait",
         "true", "type", "union", "unsafe", "use", "where", "while"},
        {"i8", "i16", "i32", "i64", "i128", "isize", "u8", "u16", "u32", "u64", "u128", "usize",
         "f32", "f64", "bool", "char", "str", "String", "Option", "Result", "Vec", "Box", "Rc",
         "Arc"},
        "//", "/*", "*/",
        QStringLiteral("mkdir -p {out} && {tool} {flags} %f -o {out}/%b && {out}/%b")});

    list.append({QStringLiteral("go"), QStringLiteral("Go"), {"go", "mod"},
        {"break", "default", "func", "interface", "select", "case", "defer", "go", "map",
         "struct", "chan", "else", "goto", "package", "switch", "const", "fallthrough", "if",
         "range", "type", "continue", "for", "import", "return", "var", "true", "false", "nil"},
        {"bool", "string", "int", "int8", "int16", "int32", "int64", "uint", "uint8", "uint16",
         "uint32", "uint64", "uintptr", "byte", "rune", "float32", "float64", "error", "any"},
        "//", "/*", "*/",
        // %F: o arquivo + os outros .go do pacote (sem func main() próprio), como em
        // C/C++. "go run a.go b.go" compila o pacote main sem exigir go.mod.
        QStringLiteral("{tool} run {flags} %F")});

    list.append({QStringLiteral("javascript"), QStringLiteral("JavaScript"), {"js", "mjs", "cjs"},
        {"async", "await", "break", "case", "catch", "class", "const", "continue", "debugger",
         "default", "delete", "do", "else", "export", "extends", "finally", "for", "from",
         "function", "if", "import", "in", "instanceof", "let", "new", "of", "return", "static",
         "super", "switch", "this", "throw", "try", "typeof", "var", "void", "while", "yield",
         "true", "false", "null", "undefined"},
        {"Array", "Boolean", "Date", "Error", "Function", "JSON", "Map", "Math", "Number",
         "Object", "Promise", "RegExp", "Set", "String", "Symbol", "console"},
        "//", "/*", "*/",
        QStringLiteral("{tool} {flags} %f")});

    list.append({QStringLiteral("java"), QStringLiteral("Java"), {"java"},
        {"abstract", "assert", "break", "case", "catch", "class", "const", "continue", "default",
         "do", "else", "enum", "extends", "final", "finally", "for", "goto", "if", "implements",
         "import", "instanceof", "interface", "native", "new", "package", "private", "protected",
         "public", "return", "static", "strictfp", "super", "switch", "synchronized", "this",
         "throw", "throws", "transient", "try", "volatile", "while", "true", "false", "null",
         "var", "record"},
        {"boolean", "byte", "char", "double", "float", "int", "long", "short", "void", "String",
         "Integer", "List", "Map", "Object", "System"},
        "//", "/*", "*/",
        // Compila todos os .java da pasta (javac = {tool}) e roda a classe do master
        // (%b = nome do arquivo = nome da classe pública). Sem declaração de package.
        QStringLiteral("mkdir -p {out} && {tool} {flags} %F -d {out} "
                       "&& java -cp {out} %b")});

    list.append({QStringLiteral("bash"), QStringLiteral("Shell"), {"sh", "bash"},
        {"if", "then", "else", "elif", "fi", "case", "esac", "for", "while", "until", "do",
         "done", "in", "function", "return", "local", "export", "readonly", "exit", "break",
         "continue"},
        {"echo", "printf", "read", "cd", "source", "set", "shift", "test"},
        "#", QString(), QString(),
        QStringLiteral("{tool} {flags} %f")});

    const QString compiled = QStringLiteral("mkdir -p {out} && {tool} {flags} %f -o {out}/%b && {out}/%b");
    const QString interpreted = QStringLiteral("{tool} {flags} %f");

    list.append({QStringLiteral("ruby"), QStringLiteral("Ruby"), {"rb"},
        {"alias", "and", "begin", "break", "case", "class", "def", "defined?", "do", "else", "elsif", "end",
         "ensure", "false", "for", "if", "in", "module", "next", "nil", "not", "or", "redo", "rescue", "retry",
         "return", "self", "super", "then", "true", "undef", "unless", "until", "when", "while", "yield"},
        {"puts", "print", "require", "attr_accessor", "Integer", "String", "Array", "Hash"},
        "#", "=begin", "=end", interpreted});
    list.append({QStringLiteral("perl"), QStringLiteral("Perl"), {"pl", "pm"},
        {"my", "our", "local", "sub", "if", "elsif", "else", "unless", "while", "until", "for", "foreach",
         "last", "next", "redo", "return", "use", "no", "package", "require", "and", "or", "not", "eq", "ne"},
        {"print", "printf", "say", "chomp", "split", "join", "push", "pop", "shift", "keys", "values"},
        "#", QString(), QString(), interpreted});
    list.append({QStringLiteral("lua"), QStringLiteral("Lua"), {"lua"},
        {"and", "break", "do", "else", "elseif", "end", "false", "for", "function", "goto", "if", "in",
         "local", "nil", "not", "or", "repeat", "return", "then", "true", "until", "while"},
        {"print", "pairs", "ipairs", "require", "table", "string", "math", "io"},
        "--", "--[[", "]]", interpreted});
    list.append({QStringLiteral("php"), QStringLiteral("PHP"), {"php"},
        {"abstract", "and", "array", "as", "break", "case", "catch", "class", "const", "continue", "default",
         "do", "echo", "else", "elseif", "extends", "final", "for", "foreach", "function", "if", "implements",
         "interface", "namespace", "new", "or", "private", "protected", "public", "return", "static",
         "switch", "throw", "try", "use", "while", "true", "false", "null"},
        {"int", "float", "string", "bool", "void", "mixed", "self"},
        "//", "/*", "*/", interpreted});
    list.append({QStringLiteral("r"), QStringLiteral("R"), {"r", "R"},
        {"if", "else", "repeat", "while", "function", "for", "in", "next", "break", "TRUE", "FALSE", "NULL",
         "NA", "Inf", "NaN", "return"},
        {"print", "cat", "c", "list", "vector", "data.frame", "library"},
        "#", QString(), QString(), interpreted});
    list.append({QStringLiteral("julia"), QStringLiteral("Julia"), {"jl"},
        {"begin", "end", "function", "return", "if", "elseif", "else", "for", "while", "in", "let", "local",
         "global", "const", "module", "using", "import", "struct", "mutable", "true", "false", "nothing"},
        {"Int", "Float64", "String", "Bool", "Vector", "Array", "println", "print"},
        "#", "#=", "=#", interpreted});
    list.append({QStringLiteral("haskell"), QStringLiteral("Haskell"), {"hs"},
        {"case", "class", "data", "deriving", "do", "else", "if", "import", "in", "instance", "let", "module",
         "newtype", "of", "then", "type", "where", "True", "False"},
        {"Int", "Integer", "Double", "String", "Bool", "IO", "Maybe", "putStrLn", "print"},
        "--", "{-", "-}", interpreted});
    list.append({QStringLiteral("fortran"), QStringLiteral("Fortran"), {"f90", "f95", "f03", "f08", "f"},
        {"program", "end", "implicit", "none", "integer", "real", "character", "logical", "do", "if", "then",
         "else", "call", "subroutine", "function", "module", "use", "contains", "print", "write", "read"},
        {"double", "precision", "complex"},
        "!", QString(), QString(), compiled});
    list.append({QStringLiteral("pascal"), QStringLiteral("Pascal"), {"pas", "pp"},
        {"program", "begin", "end", "var", "const", "type", "procedure", "function", "if", "then", "else",
         "while", "do", "for", "to", "downto", "repeat", "until", "case", "of", "uses", "and", "or", "not"},
        {"integer", "real", "boolean", "char", "string", "writeln", "readln"},
        "//", "{", "}",
        QStringLiteral("mkdir -p {out} && {tool} {flags} -FE{out} %f && {out}/%b")});
    // HTML e CSS: realce e reconhecimento. A pré-visualização (abrir no
    // navegador / servidor) é tratada à parte, não por um comando de shell.
    list.append({QStringLiteral("html"), QStringLiteral("HTML"), {"html", "htm", "xhtml"},
        {"html", "head", "body", "title", "meta", "link", "style", "script", "div", "span", "p",
         "a", "img", "ul", "ol", "li", "table", "thead", "tbody", "tr", "td", "th", "form", "input",
         "button", "label", "select", "option", "textarea", "h1", "h2", "h3", "h4", "h5", "h6",
         "header", "footer", "nav", "section", "article", "main", "aside", "br", "hr", "strong",
         "em", "b", "i", "u", "code", "pre", "blockquote", "iframe", "canvas", "svg", "video",
         "audio", "source", "figure", "figcaption", "small", "abbr", "details", "summary"},
        {"class", "id", "href", "src", "alt", "type", "name", "value", "rel", "content", "charset",
         "lang", "style", "width", "height", "placeholder", "action", "method", "target", "disabled",
         "checked", "selected", "readonly", "required", "for", "colspan", "rowspan", "role", "async",
         "defer", "download"},
        QString(), QStringLiteral("<!--"), QStringLiteral("-->")});
    list.append({QStringLiteral("css"), QStringLiteral("CSS"), {"css"},
        {"color", "background", "background-color", "background-image", "margin", "margin-top",
         "margin-right", "margin-bottom", "margin-left", "padding", "padding-top", "padding-right",
         "padding-bottom", "padding-left", "border", "border-radius", "border-color", "border-width",
         "border-style", "display", "position", "top", "left", "right", "bottom", "width", "height",
         "min-width", "max-width", "min-height", "max-height", "font", "font-size", "font-weight",
         "font-family", "font-style", "line-height", "text-align", "text-decoration",
         "text-transform", "letter-spacing", "flex", "flex-direction", "flex-wrap", "justify-content",
         "align-items", "align-content", "gap", "grid", "grid-template-columns", "grid-template-rows",
         "overflow", "overflow-x", "overflow-y", "z-index", "opacity", "visibility", "transition",
         "transform", "animation", "cursor", "box-shadow", "box-sizing", "content", "float", "clear",
         "white-space", "word-wrap", "list-style", "outline", "vertical-align"},
        {"none", "block", "inline", "inline-block", "absolute", "relative", "fixed", "sticky",
         "auto", "inherit", "initial", "unset", "hidden", "solid", "dashed", "dotted", "bold",
         "normal", "italic", "center", "justify", "middle", "pointer", "transparent", "wrap",
         "nowrap", "column", "row", "uppercase", "lowercase", "capitalize"},
        QString(), QStringLiteral("/*"), QStringLiteral("*/")});
    list.append({QStringLiteral("json"), QStringLiteral("JSON"), {"json", "jsonc", "geojson"},
        {"true", "false", "null"}, {}, QString(), QString(), QString()});
    list.append({QStringLiteral("xml"), QStringLiteral("XML"),
        {"xml", "svg", "xsl", "xslt", "xsd", "rss", "atom", "plist", "qrc", "ui", "kml", "gpx"},
        {}, {}, QString(), QStringLiteral("<!--"), QStringLiteral("-->")});
    list.append({QStringLiteral("markdown"), QStringLiteral("Markdown"), {"md", "markdown", "mdown", "mkd"},
        {}, {}, QString(), QString(), QString()});
    list.append({QStringLiteral("yaml"), QStringLiteral("YAML"), {"yml", "yaml"},
        {"true", "false", "null", "yes", "no", "on", "off"}, {},
        QStringLiteral("#"), QString(), QString()});
    list.append({QStringLiteral("cmake"), QStringLiteral("CMake"), {"cmake"},
        {"cmake_minimum_required", "project", "add_executable", "add_library", "add_subdirectory",
         "add_test", "add_custom_command", "add_custom_target", "add_compile_definitions",
         "add_compile_options", "add_dependencies", "target_link_libraries", "target_include_directories",
         "target_compile_definitions", "target_compile_options", "target_compile_features",
         "target_sources", "find_package", "find_library", "find_path", "find_program", "include",
         "include_directories", "link_directories", "install", "set", "unset", "option", "message",
         "if", "elseif", "else", "endif", "foreach", "endforeach", "while", "endwhile", "function",
         "endfunction", "macro", "endmacro", "return", "list", "string", "file", "configure_file",
         "enable_testing", "execute_process", "get_filename_component", "set_target_properties",
         "set_property", "get_property"},
        {"PRIVATE", "PUBLIC", "INTERFACE", "REQUIRED", "COMPONENTS", "STATIC", "SHARED", "MODULE",
         "VERSION", "LANGUAGES", "DESTINATION", "TARGETS", "FILES", "GLOB", "GLOB_RECURSE",
         "CONFIGURE_DEPENDS", "STATUS", "WARNING", "FATAL_ERROR", "ON", "OFF", "TRUE", "FALSE",
         "AND", "OR", "NOT", "DEFINED", "EQUAL", "STREQUAL", "MATCHES", "EXISTS", "CACHE", "PARENT_SCOPE"},
        QStringLiteral("#"), QString(), QString()});
    list.append({QStringLiteral("makefile"), QStringLiteral("Makefile"), {"mk", "mak"},
        {"ifeq", "ifneq", "ifdef", "ifndef", "else", "endif", "include", "-include", "define", "endef",
         "export", "unexport", "override", "vpath", ".PHONY", ".DEFAULT", ".SUFFIXES"},
        {}, QStringLiteral("#"), QString(), QString()});
    list.append({QStringLiteral("toml"), QStringLiteral("TOML"), {"toml"},
        {"true", "false"}, {}, QStringLiteral("#"), QString(), QString()});
    list.append({QStringLiteral("ini"), QStringLiteral("INI"), {"ini", "cfg", "conf", "desktop"},
        {"true", "false"}, {}, QStringLiteral("#"), QString(), QString()});
    list.append({QStringLiteral("sql"), QStringLiteral("SQL"), {"sql"},
        {"SELECT", "FROM", "WHERE", "INSERT", "INTO", "VALUES", "UPDATE", "SET", "DELETE", "CREATE",
         "TABLE", "DROP", "ALTER", "ADD", "PRIMARY", "KEY", "FOREIGN", "REFERENCES", "JOIN", "INNER",
         "LEFT", "RIGHT", "OUTER", "ON", "GROUP", "BY", "ORDER", "HAVING", "LIMIT", "OFFSET", "AND",
         "OR", "NOT", "NULL", "AS", "DISTINCT", "UNION", "INDEX", "VIEW", "DATABASE", "IF", "EXISTS",
         "DEFAULT", "UNIQUE", "CONSTRAINT", "LIKE", "IN", "BETWEEN", "IS", "ASC", "DESC", "BEGIN",
         "COMMIT", "ROLLBACK", "TRANSACTION"},
        {"INT", "INTEGER", "VARCHAR", "CHAR", "TEXT", "DATE", "DATETIME", "TIMESTAMP", "BOOLEAN",
         "BOOL", "FLOAT", "DOUBLE", "DECIMAL", "NUMERIC", "REAL", "BLOB", "SERIAL", "BIGINT",
         "SMALLINT", "COUNT", "SUM", "AVG", "MIN", "MAX"},
        QStringLiteral("--"), QStringLiteral("/*"), QStringLiteral("*/")});
    list.append({QStringLiteral("typescript"), QStringLiteral("TypeScript"), {"ts", "tsx", "mts", "cts"},
        {"abstract", "as", "async", "await", "break", "case", "catch", "class", "const", "continue",
         "declare", "default", "delete", "do", "else", "enum", "export", "extends", "finally", "for",
         "from", "function", "get", "if", "implements", "import", "in", "infer", "instanceof",
         "interface", "keyof", "let", "namespace", "new", "of", "override", "private", "protected",
         "public", "readonly", "return", "satisfies", "set", "static", "super", "switch", "this",
         "throw", "try", "type", "typeof", "var", "void", "while", "yield", "true", "false", "null",
         "undefined"},
        {"any", "bigint", "boolean", "never", "number", "object", "string", "symbol", "unknown",
         "void", "Array", "Promise", "Record", "Partial", "Readonly", "Map", "Set", "console"},
        "//", "/*", "*/"});

    struct Extra { const char *id; const char *interactive; const char *file; const char *hello; QStringList requiredTools; };
    const QList<Extra> extras{
        {"c", nullptr, "untitled.c",
         "#include <stdio.h>\n\nint main(void)\n{\n    printf(\"Hello, World!\\n\");\n    return 0;\n}\n", {}},
        {"cpp", nullptr, "untitled.cpp",
         "#include <iostream>\n\nint main()\n{\n    std::cout << \"Hello, World!\" << std::endl;\n    return 0;\n}\n", {}},
        {"python", "{tool} {flags} -i %f", "untitled.py", "print(\"Hello, World!\")\n", {}},
        {"rust", nullptr, "untitled.rs", "fn main() {\n    println!(\"Hello, World!\");\n}\n", {}},
        {"go", nullptr, "untitled.go", "package main\n\nimport \"fmt\"\n\nfunc main() {\n\tfmt.Println(\"Hello, World!\")\n}\n", {}},
        {"javascript", "{tool} {flags} -i -e \"$(cat %f)\"", "untitled.js", "console.log(\"Hello, World!\");\n", {}},
        // "java Arquivo.java" precisa do compilador (só o JRE não basta), e a
        // classe pública tem o nome do arquivo.
        {"java", nullptr, "Untitled.java",
         "public class Untitled {\n    public static void main(String[] args) {\n        System.out.println(\"Hello, World!\");\n    }\n}\n",
         {"javac"}},
        {"bash", "{tool} {flags} --rcfile %f -i", "untitled.sh", "#!/usr/bin/env bash\n\necho \"Hello, World!\"\n", {}},
        {"ruby", "irb -r ./%f", "untitled.rb", "puts \"Hello, World!\"\n", {}},
        {"perl", nullptr, "untitled.pl", "#!/usr/bin/env perl\nuse strict;\nuse warnings;\n\nprint \"Hello, World!\\n\";\n", {}},
        {"lua", "{tool} {flags} -i %f", "untitled.lua", "print(\"Hello, World!\")\n", {}},
        {"php", nullptr, "untitled.php", "<?php\n\necho \"Hello, World!\\n\";\n", {}},
        {"r", nullptr, "untitled.R", "cat(\"Hello, World!\\n\")\n", {}},
        {"julia", "{tool} {flags} -i %f", "untitled.jl", "println(\"Hello, World!\")\n", {}},
        {"haskell", nullptr, "untitled.hs", "main :: IO ()\nmain = putStrLn \"Hello, World!\"\n", {}},
        {"fortran", nullptr, "untitled.f90",
         "program hello\n    implicit none\n    print *, \"Hello, World!\"\nend program hello\n", {}},
        {"pascal", nullptr, "untitled.pas", "program Hello;\nbegin\n    writeln('Hello, World!');\nend.\n", {}},
        {"html", nullptr, "untitled.html",
         "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n    <meta charset=\"UTF-8\">\n    <meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n    <title>Hello</title>\n</head>\n<body>\n    <h1>Hello, World!</h1>\n</body>\n</html>\n", {}},
        {"css", nullptr, "untitled.css",
         "body {\n    font-family: sans-serif;\n    margin: 2rem;\n    color: #222;\n}\n", {}},
    };
    for (Language &lang : list) {
        for (const Extra &e : extras) {
            if (lang.id != QLatin1String(e.id))
                continue;
            if (e.interactive)
                lang.interactiveCommand = QString::fromUtf8(e.interactive);
            lang.newFileName = QString::fromUtf8(e.file);
            lang.helloWorld = QString::fromUtf8(e.hello);
            lang.requiredTools = e.requiredTools;
        }
    }

    // Padrões de recuo inspirados nas indentationRules do VSCode/VSCodium.
    struct IndentPat { const char *id; const char *increase; const char *decrease; };
    const QList<IndentPat> indentPats{
        // C, C++: chaves/colchetes/parênteses abertos no fim da linha.
        {"c",
         R"re(^.*(\{[^}"']*|\([^)"']*|\[[^\]"']*)$)re",
         R"re(^\s*[\}\]\)].*$)re"},
        {"cpp",
         R"re(^.*(\{[^}"']*|\([^)"']*|\[[^\]"']*)$)re",
         R"re(^\s*[\}\]\)].*$)re"},
        // Java — igual a C/C++.
        {"java",
         R"re(^.*(\{[^}"']*|\([^)"']*|\[[^\]"']*)$)re",
         R"re(^\s*[\}\]\)].*$)re"},
        // JavaScript / TypeScript — igual a C/C++.
        {"javascript",
         R"re(^.*(\{[^}"']*|\([^)"']*|\[[^\]"']*)$)re",
         R"re(^\s*[\}\]\)].*$)re"},
        {"typescript",
         R"re(^.*(\{[^}"']*|\([^)"']*|\[[^\]"']*)$)re",
         R"re(^\s*[\}\]\)].*$)re"},
        // Go: case/default + chaves/parênteses (backtick excluído).
        {"go",
         R"re(^.*(\bcase\b.*:|\bdefault\b:|(\b(func|if|else|switch|select|for|struct)\b.*)?\{[^}"'`]*|\([^)"'`]*)$)re",
         R"re(^\s*(\bcase\b.*:|\bdefault\b:|\}[)}]*[),]?|\)[,]?)$)re"},
        // Rust: chaves ou parênteses abertos.
        {"rust",
         R"re(^.*\{[^}"']*$|^.*\([^)"']*$)re",
         R"re(^\s*(\s*/\*.*\*/\s*)*[})])re"},
        // Python: dois-pontos após palavra-chave de bloco.
        {"python",
         R"re(^\s*(def|class|if|elif|else|for|while|with|try|except|finally|async\s+def|async\s+for|async\s+with).*:\s*$)re",
         nullptr},
        // Ruby: keywords de abertura de bloco.
        {"ruby",
         R"re(^\s*(def|class|module|if|unless|while|until|for|begin|do|case|rescue|ensure|else|elsif|when)\b.*$)re",
         R"re(^\s*(end|else|elsif|rescue|ensure|when)\b)re"},
        // Lua: keywords de abertura.
        {"lua",
         R"re(^((?!(--)).)*(\b(else|function|then|do|repeat)\b((?!\b(end|until)\b).)*|(\{\s*))$)re",
         R"re(^\s*((\b(elseif|else|end|until)\b)|(\})|(\))))re"},
        // Bash/Shell: keywords de abertura.
        {"bash",
         R"re(^\s*(if|then|else|elif|for|while|do|case\b.*\)|\bfunction\b).*[^;\\]\s*$)re",
         R"re(^\s*(fi|done|esac|else|elif)\b)re"},
        // HTML: tags de bloco em linha única.
        {"html",
         R"re((<(?!(?:area|base|br|col|embed|hr|img|input|keygen|link|meta|param|source|track|wbr))([a-zA-Z][^\s>]*)(?:[^>]*(?:(?!/).)>)[^<]*$))re",
         R"re(^\s*(</(?!html)[a-zA-Z][^>]*>|-->|\}))re"},
        // CSS: regra aberta.
        {"css",
         R"re(^.*\{[^}]*$)re",
         R"re(^\s*\})re"},
        // JSON: abre objeto ou array.
        {"json",
         R"re((\{+(?=((\\.|[^"\\])*"(\\.|[^"\\])*")*[^"}]*)$)|(\[+(?=((\\.|[^"\\])*"(\\.|[^"\\])*")*[^"\]]*)$))re",
         R"re(^\s*[}\]],?\s*$)re"},
        // YAML: bloco com dois-pontos/traço.
        {"yaml",
         R"re(^\s*.*(:|-) ?(&\w+)?(\{[^}"']*|\([^)"']*)?$)re",
         R"re(^\s+\}$)re"},
        // PHP: chaves/parênteses + keywords.
        {"php",
         R"re(^.*(\{[^}"']*|\([^)"']*|\[[^\]"']*)$)re",
         R"re(^\s*[\}\]\)].*$)re"},
        // Pascal: keywords de abertura.
        {"pascal",
         R"re(^\s*(begin|do|then|else|repeat)\b|(var|type|const)\s*$)re",
         R"re(^\s*(end|until)\b)re"},
        // Fortran: keywords de abertura.
        {"fortran",
         R"re(^\s*(program|subroutine|function|module|do|if.*then)\b)re",
         R"re(^\s*end\b)re"},
        // Haskell: where/do/of/let.
        {"haskell",
         R"re(\b(where|do|of|let)\s*$|=\s*$)re",
         nullptr},
        // CMake: if/foreach/while/function/macro.
        {"cmake",
         R"re(^\s*(if|foreach|while|function|macro)\s*\()re",
         R"re(^\s*(endif|endforeach|endwhile|endfunction|endmacro)\s*\()re"},
    };
    const QRegularExpression::PatternOptions caseSensitive;
    for (Language &lang : list) {
        for (const IndentPat &p : indentPats) {
            if (lang.id != QLatin1String(p.id))
                continue;
            if (p.increase)
                lang.increaseIndentPattern = QRegularExpression(QString::fromUtf8(p.increase), caseSensitive);
            if (p.decrease)
                lang.decreaseIndentPattern = QRegularExpression(QString::fromUtf8(p.decrease), caseSensitive);
        }
    }

    return list;
}

} // namespace

const QList<Language> &Language::all()
{
    static const QList<Language> languages = buildLanguages();
    return languages;
}

const Language &Language::plainText()
{
    static const Language text{QStringLiteral("text"), QCoreApplication::translate("Language", "Plain Text"),
                               {"txt"}, {}, {}, {}, {}, {}, {}};
    return text;
}

QString Language::idForSpecialFileName(const QString &fileName)
{
    const QString name = QFileInfo(fileName).fileName();
    if (name == QLatin1String("CMakeLists.txt"))
        return QStringLiteral("cmake");
    if (name == QLatin1String("Makefile") || name == QLatin1String("makefile")
        || name == QLatin1String("GNUmakefile"))
        return QStringLiteral("makefile");
    return QString();
}

const Language &Language::forFileName(const QString &fileName)
{
    if (const QString special = idForSpecialFileName(fileName); !special.isEmpty())
        for (const Language &lang : all())
            if (lang.id == special)
                return lang;
    const QString ext = QFileInfo(fileName).suffix().toLower();
    for (const Language &lang : all()) {
        if (lang.extensions.contains(ext))
            return lang;
    }
    return plainText();
}

bool Language::debuggable(const QString &id)
{
    return id == QLatin1String("python") || id == QLatin1String("c") || id == QLatin1String("cpp")
           || id == QLatin1String("rust");
}

const Language &Language::byId(const QString &id)
{
    for (const Language &lang : all()) {
        if (lang.id == id)
            return lang;
    }
    return plainText();
}

bool Language::isCompiled() const
{
    // As compiladas geram e executam {out}/<base> (pasta privada do usuário).
    return runCommand.contains(QLatin1String("{out}/%b"));
}

QString Language::commandFor(const QString &filePath, const QString &tool, const QString &flags,
                             bool interactive, bool runAfterBuild) const
{
    const QFileInfo info(filePath);
    QString cmd = (interactive && !interactiveCommand.isEmpty()) ? interactiveCommand : runCommand;
    // Compiladas sem "executar após compilar": remove o passo final de execução.
    if (!runAfterBuild)
        cmd.replace(QLatin1String(" && {out}/%b"), QString());
    // {tool} e {flags} vêm do usuário (confiáveis): entram como texto do modelo.
    cmd.replace(QLatin1String("{tool}"), tool.trimmed());
    cmd.replace(QLatin1String("{flags}"), flags.trimmed());
    cmd = cmd.simplified(); // flags vazias deixam espaços duplos

    QList<QPair<QString, QString>> values{
        {QStringLiteral("%f"), shellQuote(info.fileName())},
        {QStringLiteral("%b"), shellQuote(info.completeBaseName())},
        {QStringLiteral("%d"), shellQuote(info.absolutePath())},
        {QStringLiteral("{out}"), shellQuote(outputDir())},
    };
    // %F: o arquivo atual mais os outros fontes da mesma linguagem na pasta que
    // NÃO têm seu próprio main() — liga módulos auxiliares (ex.: calc.c) sem
    // puxar outros programas. Headers (.h/.hpp…) e o go.mod (.mod) nunca entram. Cada
    // nome leva "./" na frente: um vizinho "@x.c" ou "-fplugin=….c" não pode
    // virar opção do compilador; nomes com caracteres de controle ficam de fora.
    if (cmd.contains(QLatin1String("%F"))) {
        static const QSet<QString> headerExt{QStringLiteral("h"), QStringLiteral("hpp"),
                                              QStringLiteral("hh"), QStringLiteral("hxx"),
                                              QStringLiteral("mod")};
        QStringList sources{shellQuote(QStringLiteral("./") + info.fileName())};
        QStringList filters;
        for (const QString &ext : extensions)
            if (!headerExt.contains(ext.toLower()))
                filters << QLatin1String("*.") + ext;
        const QDir dir(info.absolutePath());
        for (const QFileInfo &fi : dir.entryInfoList(filters, QDir::Files, QDir::Name)) {
            if (fi.fileName() == info.fileName() || hasControlChars(fi.fileName())
                || definesEntryPoint(fi.absoluteFilePath()))
                continue;
            sources << shellQuote(QStringLiteral("./") + fi.fileName());
        }
        values.append({QStringLiteral("%F"), sources.join(QLatin1Char(' '))});
    }
    // Uma única passada: o texto inserido nunca é reexaminado.
    return expandOnce(cmd, values);
}

QString Language::outputDir()
{
    // Pasta privada do usuário (~/.cache/slayer-editor/slayer-editor/out), não
    // /tmp: lá outro usuário poderia criar a pasta antes e trocar o binário.
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/out");
}

bool Language::ensureOutputDir(QString *error)
{
    const QString dir = outputDir();
    if (!QDir().mkpath(dir)) {
        if (error)
            *error = QCoreApplication::translate("Language", "Could not create %1").arg(dir);
        return false;
    }
    const QFileInfo fi(dir);
    if (fi.isSymLink() || fi.ownerId() != uint(::getuid())) {
        if (error)
            *error = QCoreApplication::translate("Language", "%1 is not a private folder of yours").arg(dir);
        return false;
    }
    QFile::setPermissions(dir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    return true;
}

bool Language::hasControlChars(const QString &text)
{
    // C0 (inclui Tab, Enter, ESC, Ctrl+U), DEL e C1: digitados no terminal viram teclas.
    for (const QChar c : text) {
        const char16_t u = c.unicode();
        if (u < 0x20 || u == 0x7f || (u >= 0x80 && u <= 0x9f))
            return true;
    }
    return false;
}

Language Language::custom(const QString &name, const QStringList &extensions, bool compiled)
{
    Language lang;
    lang.id = QStringLiteral("custom:") + name;
    lang.displayName = name;
    lang.extensions = extensions;
    lang.lineComment = QStringLiteral("#");
    // Compilada: gera o binário em {out} e o executa (como C/C++).
    // Interpretada: só passa o arquivo à ferramenta.
    lang.runCommand = compiled
        ? QStringLiteral("mkdir -p {out} && {tool} {flags} %f -o {out}/%b && {out}/%b")
        : QStringLiteral("{tool} {flags} %f");
    return lang;
}

QString Language::helloWorldForTool(const QString &tool, const QString &ext)
{
    // Pelo interpretador/compilador (primeira palavra do comando, sem versão).
    QString name = tool.trimmed().section(QLatin1Char(' '), 0, 0).section(QLatin1Char('/'), -1);
    name.remove(QRegularExpression(QStringLiteral("[0-9.]+$")));
    // LLVM IR: a extensão ".ll" (ou ferramentas do LLVM) decide — "clang" sozinho
    // cairia no Hello World de C. Usa @puts para não depender de declarações extras.
    const QString e = ext.trimmed().toLower();
    if (e == QLatin1String("ll") || name == QLatin1String("lli") || name == QLatin1String("llc")
        || name == QLatin1String("llvm-as") || name == QLatin1String("opt"))
        return QStringLiteral(
            "@.str = private constant [15 x i8] c\"Hello, World!\\0A\\00\"\n\n"
            "declare i32 @puts(ptr)\n\n"
            "define i32 @main() {\n"
            "  %r = call i32 @puts(ptr @.str)\n"
            "  ret i32 0\n"
            "}\n");
    static const QHash<QString, QString> byTool{
        {"python", "python"}, {"node", "javascript"}, {"bash", "bash"}, {"sh", "bash"}, {"zsh", "bash"},
        {"ruby", "ruby"}, {"perl", "perl"}, {"lua", "lua"}, {"php", "php"}, {"Rscript", "r"}, {"julia", "julia"},
        {"runghc", "haskell"}, {"gcc", "c"}, {"clang", "c"}, {"g++", "cpp"}, {"clang++", "cpp"},
        {"gfortran", "fortran"}, {"fpc", "pascal"}, {"rustc", "rust"}, {"go", "go"}, {"java", "java"}};
    const QString id = byTool.value(name);
    if (!id.isEmpty())
        return byId(id).helloWorld;
    if (name == QLatin1String("tclsh"))
        return QStringLiteral("puts \"Hello, World!\"\n");
    if (name == QLatin1String("awk") || name == QLatin1String("gawk"))
        return QStringLiteral("BEGIN { print \"Hello, World!\" }\n");
    return QStringLiteral("Hello, World!\n");
}

QStringList Language::splitExtensions(const QString &text)
{
    QStringList out;
    for (QString e : text.split(QRegularExpression(QStringLiteral("[\\s,;]+")), Qt::SkipEmptyParts)) {
        e = e.trimmed().toLower();
        while (e.startsWith(QLatin1Char('.')))
            e.remove(0, 1);
        if (!e.isEmpty() && !out.contains(e))
            out << e;
    }
    return out;
}

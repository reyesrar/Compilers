#include <iostream>
#include <fstream>
#include <regex>
#include <string>
#include <algorithm>
#include <unordered_set>
#include <unordered_map>
#include <vector>
#include "list/arrayList.h"

using namespace std;

struct Token
{
    string type;
    string value;
    int line;
};
struct Symbol
{
    string type;
    bool isParameter;
    bool isClassVar;
    string scope;
};

static string toLowerStr(const string &s)
{
    string out = s;
    transform(out.begin(), out.end(), out.begin(), ::tolower);
    return out;
}
void logError(const string &message, int line, int col)
{
    cerr << "\033[1;31m[LEXER ERROR]\033[0m Line " << line << ", Col " << col << ": " << message << endl;
}

//"<kind>:<scope>::<name>" where kind = "class"|"method"|"global"
static string makeKey(const string &kind, const string &scope, const string &name)
{
    return kind + ":" + scope + "::" + name;
}

// comes from "this.<ident>"
static bool isThisReference(const string &line, int pos)
{
    int i = pos - 1;
    while (i >= 0 && isspace((unsigned char)line[i]))
        i--;
    if (i < 0 || line[i] != '.')
        return false;
    int j = i - 1;
    while (j >= 0 && isspace((unsigned char)line[j]))
        j--;
    if (j < 0)
        return false;
    int end = j;
    int start = j;
    while (start >= 0 && (isalnum((unsigned char)line[start]) || line[start] == '_'))
        start--;
    start++;
    if (start > end)
        return false;
    string word = line.substr(start, end - start + 1);
    return word == "this";
}

void analyze(const string &filename)
{
    ifstream file(filename);
    if (!file.is_open())
    {
        cerr << "Couldn't open file: " << filename << endl;
        return;
    }
    ofstream log("lexer.log");
    if (!log.is_open())
    {
        cerr << "Couldn't create lexer.log" << endl;
        return;
    }

    List<Token> tokens;
    unordered_map<string, Symbol> symbolTable;

    string line;
    int lineNumber = 0;
    int lexicalErrors = 0;

    bool insideParentheses = false;
    string lastTypeDetected = "";
    string currentClass = "";
    string currentMethod = "";

    string pendingMethodName = "";
    vector<string> methodStack; // for nested

    const unordered_set<string> keywords_lower_exact = {
        "if", "while", "catch", "print", "out", "for", "try",
        "public", "protected", "private", "this", "return", "void", "static", "new"};

    const unordered_set<string> types_exact = {
        "String", "int", "float", "double", "char", "boolean", "void"};

    regex reIdentifier(R"(^[A-Za-z_][A-Za-z0-9_]*)");
    regex reNumber(R"(^\d+(\.\d+)?)");
    regex reString(R"(^"(?:\\.|[^"\\])*")");
    regex reSymbol(R"(^[{}();,\[\]])");

    while (getline(file, line))
    {
        lineNumber++;
        int pos = 0;
        int len = (int)line.size();

        while (pos < len)
        {
            if (isspace((unsigned char)line[pos]))
            {
                pos++;
                continue;
            }

            string rest = line.substr(pos);
            smatch m;

            // STRINGS
            if (regex_search(rest, m, reString) && m.position() == 0)
            {
                tokens.add({"STRING", m.str(), lineNumber});
                pos += (int)m.str().length();
                continue;
            }

            // NUMBERS
            if (regex_search(rest, m, reNumber) && m.position() == 0)
            {
                tokens.add({"NUMBER", m.str(), lineNumber});
                pos += (int)m.str().length();
                continue;
            }

            // SYMBOLS
            if (regex_search(rest, m, reSymbol) && m.position() == 0)
            {
                string sym = m.str();
                tokens.add({"SYMBOL", sym, lineNumber});

                if (sym == "(")
                    insideParentheses = true;
                else if (sym == ")")
                    insideParentheses = false;
                else if (sym == "{")
                {
                    // enter method body if pendingMethodName was detected
                    if (!pendingMethodName.empty())
                    {
                        methodStack.push_back(pendingMethodName);
                        currentMethod = pendingMethodName;
                        pendingMethodName.clear();
                    }
                }
                else if (sym == "}")
                {
                    if (!methodStack.empty())
                    {
                        methodStack.pop_back();
                        if (!methodStack.empty())
                            currentMethod = methodStack.back();
                        else
                            currentMethod = "";
                    }
                }

                pos += (int)sym.length();
                continue;
            }

            // OPERATORS
            if (pos + 1 < len)
            {
                string two = line.substr(pos, 2);
                if (two == "==" || two == "!=" || two == "<=" || two == ">=" || two == "++" || two == "--")
                {
                    tokens.add({"OPERATOR", two, lineNumber});
                    pos += 2;
                    continue;
                }
            }
            char c = line[pos];
            if (c == '+' || c == '-' || c == '*' || c == '/' || c == '=' || c == '<' || c == '>' || c == '.')
            {
                if (c == '.')
                    lastTypeDetected.clear(); // avoids previously seen TYPE from contaminating next identifier
                string op(1, c);
                tokens.add({"OPERATOR", op, lineNumber});
                pos++;
                continue;
            }

            // IDENTIFIERS / KEYWORDS / TYPES / VAR / PARAM / FUNC
            if (regex_search(rest, m, reIdentifier) && m.position() == 0)
            {
                string lex = m.str();
                string lexLower = toLowerStr(lex);

                // Detects 'class' before keywords (to set currentClass)
                if (lex == "class")
                {
                    pos += (int)lex.length();
                    while (pos < len && isspace((unsigned char)line[pos]))
                        pos++;
                    string rest2 = line.substr(pos);
                    smatch m2;
                    if (regex_search(rest2, m2, reIdentifier) && m2.position() == 0)
                    {
                        currentClass = m2.str();
                        tokens.add({"CLASS", currentClass, lineNumber});
                        pos += (int)m2.str().length();
                        continue;
                    }
                    else
                    {
                        tokens.add({"CLASS", lex, lineNumber});
                        continue;
                    }
                }

                if (lex == "System")
                {
                    tokens.add({"KEYWORD", lex, lineNumber});
                    pos += (int)lex.length();
                    continue;
                }

                // Keywords
                if (keywords_lower_exact.count(lex))
                {
                    tokens.add({"KEYWORD", lex, lineNumber});
                    pos += (int)lex.length();
                    continue;
                }
                if (keywords_lower_exact.count(lexLower) && lex != lexLower)
                {
                    logError("Invalid use of keyword '" + lex + "'", lineNumber, pos + 1);
                    lexicalErrors++;
                    pos += (int)lex.length();
                    continue;
                }

                // Types
                if (types_exact.count(lex))
                {
                    lastTypeDetected = lex;
                    tokens.add({"TYPE", lex, lineNumber});
                    pos += (int)lex.length();
                    continue;
                }

                // Detect 'this.x'
                bool isThisRef = isThisReference(line, pos);

                // Detect if it is function call BEFORE the lookup
                int after = pos + (int)lex.size();
                while (after < len && isspace((unsigned char)line[after]))
                    after++;
                bool isFunction = (after < len && line[after] == '(');

                if (isFunction)
                {
                    // decide if it is declaration (set pendingMethodName) or just call
                    bool isDeclaration = false;
                    // if we saw a type just before => probably declaration
                    if (!lastTypeDetected.empty())
                        isDeclaration = true;
                    // if identifier coincides with the name of the class => constructor => declaration
                    if (lex == currentClass)
                        isDeclaration = true;

                    tokens.add({"FUNCTION", lex, lineNumber});
                    if (isDeclaration)
                    {
                        pendingMethodName = lex;
                    }
                    pos += (int)lex.size();
                    continue;
                }

                // if pending TYPE and now we are in a declaration, process declaration
                if (!lastTypeDetected.empty())
                {
                    bool isParam = insideParentheses;
                    bool isClassVar = false;
                    string declScope;

                    if (isParam)
                    {
                        // priority: currentMethod, else pendingMethodName, else class
                        if (!currentMethod.empty())
                            declScope = currentMethod;
                        else if (!pendingMethodName.empty())
                            declScope = pendingMethodName;
                        else
                            declScope = currentClass;
                        isClassVar = false;
                    }
                    else
                    {
                        if (currentMethod.empty())
                        {
                            declScope = currentClass;
                            isClassVar = true;
                        }
                        else
                        {
                            declScope = currentMethod;
                            isClassVar = false;
                        }
                    }

                    string kind = isParam ? "method" : (isClassVar ? "class" : "method");
                    string actualScope = !declScope.empty() ? declScope : (!currentClass.empty() ? currentClass : "");
                    string keyNew = makeKey(kind, actualScope, lex);

                    Symbol s = {lastTypeDetected, isParam, isClassVar, kind + ":" + actualScope};
                    symbolTable[keyNew] = s;

                    string tokenType = isParam ? "PARAMETER" : "VARIABLE";
                    tokens.add({tokenType + ":" + lastTypeDetected, lex, lineNumber});

                    lastTypeDetected.clear();

                    int afterTok = pos + (int)lex.size();
                    while (afterTok < len && isspace((unsigned char)line[afterTok]))
                        afterTok++;
                    if (afterTok < len && line[afterTok] == '(')
                    {
                        pendingMethodName = lex;
                    }

                    pos += (int)lex.size();
                    continue;
                }

                // Lookup: this.x class scope
                if (isThisRef)
                {
                    if (!currentClass.empty())
                    {
                        string keyClass = makeKey("class", currentClass, lex);
                        auto it = symbolTable.find(keyClass);
                        if (it != symbolTable.end())
                        {
                            Symbol s = it->second;
                            string tokenType = s.isParameter ? "PARAMETER" : "VARIABLE";
                            tokens.add({tokenType + ":" + s.type, lex, lineNumber});
                            pos += (int)lex.size();
                            continue;
                        }
                    }
                    // if not, continues to lookup normal
                }

                // lookup normal: method then class
                if (!currentMethod.empty())
                {
                    string keyMethod = makeKey("method", currentMethod, lex);
                    auto it = symbolTable.find(keyMethod);
                    if (it != symbolTable.end())
                    {
                        Symbol s = it->second;
                        string tokenType = s.isParameter ? "PARAMETER" : "VARIABLE";
                        tokens.add({tokenType + ":" + s.type, lex, lineNumber});
                        pos += (int)lex.size();
                        continue;
                    }
                }
                if (!currentClass.empty())
                {
                    string keyClass = makeKey("class", currentClass, lex);
                    auto it = symbolTable.find(keyClass);
                    if (it != symbolTable.end())
                    {
                        Symbol s = it->second;
                        string tokenType = s.isParameter ? "PARAMETER" : "VARIABLE";
                        tokens.add({tokenType + ":" + s.type, lex, lineNumber});
                        pos += (int)lex.size();
                        continue;
                    }
                }

                // si no cae en nada, es IDENTIFIER genérico
                tokens.add({"IDENTIFIER", lex, lineNumber});
                pos += (int)lex.size();
                continue;
            }

            // Unrecognized char
            string invalid(1, line[pos]);
            logError("Unrecognized character: '" + invalid + "'", lineNumber, pos + 1);
            lexicalErrors++;
            pos++;
        }
    }

    // Write logs
    log << "=== LEXICAL TOKENS ===" << endl;
    for (int i = 0; i < tokens.size(); i++)
    {
        Token t = tokens.get(i);
        log << "[" << t.type << "] " << t.value << " (line " << t.line << ")" << endl;
    }

    log << "\n=== SYMBOL TABLE ===" << endl;
    for (auto &p : symbolTable)
    {
        log << p.first << " -> " << p.second.type
            << (p.second.isParameter ? " (parameter)" : "")
            << (p.second.isClassVar ? " (class variable)" : "")
            << " (scope: " << p.second.scope << ")" << endl;
    }

    log << "\nTotal tokens: " << tokens.size() << endl;
    log << "Lexical errors: " << lexicalErrors << endl;

    cout << "\033[1;32mAnalysis complete.\033[0m Tokens saved in lexer.log" << endl;
    if (lexicalErrors > 0)
        cout << "\033[1;33m  " << lexicalErrors << " lexical errors detected.\033[0m" << endl;

    file.close();
    log.close();
}

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        cerr << "Usage: ./lexer <file.java>" << endl;
        return 1;
    }
    analyze(argv[1]);
    return 0;
}

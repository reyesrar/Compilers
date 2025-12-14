#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <sstream>
#include <algorithm>
#include <unordered_set>
#include <unordered_map>
#include <optional>
#include "../sintxer/tree/tree.h"
#include "../sintxer/tree/node.h"

using namespace std;

struct Token
{
    string type;
    string value;
    int line;
};

class Sintxer
{
private:
    vector<Token> tokens;
    int pos;
    Tree tree;

    const unordered_set<string> controlKeywords = {"if", "while", "for", "try", "catch", "return", "break", "continue"};

public:
    Sintxer() : pos(0) {}
    bool loadTokens(const string &filename)
    {
        ifstream file(filename);
        if (!file.is_open())
        {
            cerr << "No se pudo abrir: " << filename << "\n";
            return false;
        }
        string line;
        bool inTokens = false;
        while (getline(file, line))
        {
            if (line.find("=== LEXICAL TOKENS ===") != string::npos)
            {
                inTokens = true;
                continue;
            }
            if (!inTokens)
                continue;
            if (line.empty() || line.find("===") != string::npos)
                break;

            size_t a = line.find('['), b = line.find(']');
            size_t lp = line.find("(line ");
            if (a == string::npos || b == string::npos || lp == string::npos)
                continue;
            string rawType = line.substr(a + 1, b - a - 1);
            string val = line.substr(b + 2, lp - (b + 3));
            int lineno = stoi(line.substr(lp + 6, line.size() - lp - 7));
            auto trim = [&](string &s)
            { size_t i=s.find_first_not_of(" \t"); size_t j=s.find_last_not_of(" \t"); if (i==string::npos) s=""; else s=s.substr(i,j-i+1); };
            trim(rawType);
            trim(val);

            string type = rawType;
            if (rawType.find("VARIABLE") != string::npos || rawType.find("PARAMETER") != string::npos || rawType.find("IDENTIFIER") != string::npos)
                type = "IDENTIFIER";
            else if (rawType == "KEYWORD")
            {
                string low = val;
                transform(low.begin(), low.end(), low.begin(), ::tolower);
                if (controlKeywords.count(low))
                {
                    type = "KEYWORD";
                    val = low;
                }
                else
                    type = "IDENTIFIER";
            }
            else if (rawType.find("TYPE") != string::npos)
                type = "TYPE";
            else if (rawType == "CLASS")
                type = "CLASS";

            tokens.push_back({type, val, lineno});
        }
        file.close();
        return !tokens.empty();
    }

    // Construye un AST
    void parse()
    {
        pos = 0;
        tree.clear();
        Node *root = new Node("PROGRAM", "ROOT");
        tree.setRoot(root);

        while (pos < (int)tokens.size())
        {
            parseStatement(root);
        }
    }

    Tree &getTree() { return tree; }

private:
    Token currentToken() { return pos < (int)tokens.size() ? tokens[pos] : Token{"EOF", "", -1}; }
    Token peekToken(int off = 1)
    {
        int p = pos + off;
        return p < (int)tokens.size() ? tokens[p] : Token{"EOF", "", -1};
    }
    void advance()
    {
        if (pos < (int)tokens.size())
            pos++;
    }
    bool match(const string &type, const string &value = "")
    {
        Token t = currentToken();
        if (t.type == type && (value.empty() || t.value == value))
        {
            advance();
            return true;
        }
        return false;
    }

    void parseStatement(Node *parent)
    {
        Token t = currentToken();
        if (t.type == "SYMBOL" && t.value == "{")
        {
            parseBlock(parent);
            return;
        }
        if (t.type == "CLASS")
        {
            parseClass(parent);
            return;
        }
        if (t.type == "KEYWORD")
        {
            if (t.value == "if")
            {
                parseIf(parent);
                return;
            }
            if (t.value == "while")
            {
                parseWhile(parent);
                return;
            }
            if (t.value == "for")
            {
                parseFor(parent);
                return;
            }
            if (t.value == "try")
            {
                parseTry(parent);
                return;
            }
            if (t.value == "catch")
            {
                parseCatch(parent);
                return;
            }
            // otros: tratar como expresión
        }
        if (t.type.find("TYPE") != string::npos || t.type == "TYPE")
        {
            parseDeclaration(parent);
            return;
        }
        parseExpressionStatement(parent);
    }

    void parseClass(Node *parent)
    {
        Token t = currentToken();
        int ln = t.line;
        Node *classNode = new Node("CLASS", "", ln);
        parent->addChild(classNode);

        if (!t.value.empty())
        {
            Node *name = new Node("IDENTIFIER", t.value, t.line);
            classNode->addChild(name);
            advance();
        }
        else
        {
            advance();
            Token next = currentToken();
            if (next.type == "IDENTIFIER")
            {
                Node *name = new Node("IDENTIFIER", next.value, next.line);
                classNode->addChild(name);
                advance();
            }
        }

        if (!match("SYMBOL", "{"))
            return;
        while (pos < (int)tokens.size() && !match("SYMBOL", "}"))
        {
            Token before = currentToken();
            parseStatement(classNode);
            if (currentToken().line == before.line && currentToken().type == before.type)
                advance();
        }
    }

    void parseIf(Node *parent)
    {
        Token t = currentToken();
        int ln = t.line;
        Node *ifNode = new Node("IF", "if", ln);
        parent->addChild(ifNode);
        advance();
        match("SYMBOL", "(");
        Node *cond = parseExpression();
        if (cond && cond->childCount() > 0)
            ifNode->addChild(cond);
        match("SYMBOL", ")");
        parseBlock(ifNode);
    }

    void parseWhile(Node *parent)
    {
        Token t = currentToken();
        int ln = t.line;
        Node *whileNode = new Node("WHILE", "while", ln);
        parent->addChild(whileNode);
        advance();
        match("SYMBOL", "(");
        Node *cond = parseExpression();
        if (cond && cond->childCount() > 0)
            whileNode->addChild(cond);
        match("SYMBOL", ")");
        parseBlock(whileNode);
    }

    void parseFor(Node *parent)
    {
        Token t = currentToken();
        int ln = t.line;
        Node *forNode = new Node("FOR", "for", ln);
        parent->addChild(forNode);
        advance();
        match("SYMBOL", "(");

        Token cur = currentToken();
        if (cur.type == "TYPE")
            parseDeclaration(forNode, false);
        else
        {
            Node *init = parseExpression();
            if (init && init->childCount() > 0)
                forNode->addChild(init);
        }

        match("SYMBOL", ";");
        Node *cond = parseExpression();
        if (cond && cond->childCount() > 0)
            forNode->addChild(cond);
        match("SYMBOL", ";");
        Node *inc = parseExpression();
        if (inc && inc->childCount() > 0)
            forNode->addChild(inc);
        else
            forNode->addChild(new Node("EXPRESSION", "", ln));
        match("SYMBOL", ")");

        parseBlock(forNode);
    }

    void parseTry(Node *parent)
    {
        Token t = currentToken();
        Node *n = new Node("TRY", "try", t.line);
        parent->addChild(n);
        advance();
        parseBlock(n);
    }

    void parseCatch(Node *parent)
    {
        Token t = currentToken();
        Node *n = new Node("CATCH", "catch", t.line);
        parent->addChild(n);
        advance();
        match("SYMBOL", "(");
        Node *cond = parseExpression();
        if (cond && cond->childCount() > 0)
            n->addChild(cond);
        match("SYMBOL", ")");
        parseBlock(n);
    }

    Node *parseDeclaration(Node *parent, bool requireSemicolon = true)
    {
        Token t = currentToken();
        int ln = t.line;
        Node *decl = new Node("DECLARATION", t.value, ln);
        if (parent)
            parent->addChild(decl);
        advance();
        Token next = currentToken();
        if (next.type == "IDENTIFIER")
        {
            Node *var = new Node("VARIABLE", next.value, next.line);
            decl->addChild(var);
            advance();
            if (match("OPERATOR", "="))
            {
                Node *expr = parseExpression();
                if (expr && expr->childCount() > 0)
                    decl->addChild(expr);
            }
        }
        else
        {
            if (next.type != "EOF")
                advance();
        }
        if (requireSemicolon)
            match("SYMBOL", ";");
        return decl;
    }

    void parseBlock(Node *parent)
    {
        Token t = currentToken();
        if (!match("SYMBOL", "{"))
            return;
        Node *block = new Node("BLOCK", "", t.line);
        parent->addChild(block);
        while (pos < (int)tokens.size() && !match("SYMBOL", "}"))
        {
            Token before = currentToken();
            parseStatement(block);
            if (currentToken().line == before.line && currentToken().type == before.type)
                advance();
        }
    }

    Node *parseExpression()
    {
        Token t = currentToken();
        Node *expr = new Node("EXPRESSION", "", t.line);
        Node *last = nullptr;
        bool expectOperand = true;

        if (!(t.type == "NUMBER" || t.type == "IDENTIFIER" || t.type == "STRING" || (t.type == "SYMBOL" && t.value == "(")))
            return expr;

        while (pos < (int)tokens.size())
        {
            t = currentToken();
            if (t.type == "NUMBER" || t.type == "STRING")
            {
                Node *n = new Node(t.type, t.value, t.line);
                expr->addChild(n);
                last = n;
                expectOperand = false;
                advance();
                continue;
            }
            if (t.type == "IDENTIFIER")
            {
                string callee = t.value;
                int ln = t.line;
                advance();
                // member access a.b
                while (true)
                {
                    Token dot = currentToken();
                    if (dot.type == "OPERATOR" && dot.value == ".")
                    {
                        Token next = peekToken(1);
                        if (next.type == "IDENTIFIER")
                        {
                            advance();
                            advance();
                            callee += "." + next.value;
                            continue;
                        }
                    }
                    break;
                }
                Token after = currentToken();
                if (after.type == "SYMBOL" && after.value == "(")
                {
                    advance();
                    Node *call = new Node("CALL", callee, ln);
                    while (pos < (int)tokens.size() && !(currentToken().type == "SYMBOL" && currentToken().value == ")"))
                    {
                        Node *arg = parseExpression();
                        if (arg && arg->childCount() > 0)
                            call->addChild(arg);
                        if (!match("SYMBOL", ","))
                            break;
                    }
                    match("SYMBOL", ")");
                    expr->addChild(call);
                    last = call;
                    expectOperand = false;
                    continue;
                }
                else
                {
                    Node *idn = (callee.find('.') != string::npos) ? new Node("MEMBER", callee, ln) : new Node("IDENTIFIER", callee, ln);
                    expr->addChild(idn);
                    last = idn;
                    expectOperand = false;
                    continue;
                }
            }
            if (t.type == "SYMBOL" && t.value == "(")
            {
                advance();
                Node *sub = parseExpression();
                expr->addChild(sub);
                match("SYMBOL", ")");
                last = sub;
                expectOperand = false;
                continue;
            }
            if (t.type == "OPERATOR")
            {
                string op = t.value;
                bool isPostfix = (op == "++" || op == "--");
                Node *opn = new Node("OPERATOR", op, t.line);
                expr->addChild(opn);
                advance();
                // postfix vs infix handled in semantics
                continue;
            }
            break;
        }

        return expr;
    }

    void parseExpressionStatement(Node *parent)
    {
        Node *e = parseExpression();
        if (!e || e->childCount() == 0)
        {
            if (currentToken().type != "EOF")
                advance();
            return;
        }
        parent->addChild(e);
        match("SYMBOL", ";");
    }
};

// ---------------- Semantic Analyzer ----------------

struct SymbolInfo
{
    string type;
    int declaredLine = -1;
    bool isFunction = false;
    vector<string> paramTypes;
    string returnType;
};

class SemanticAnalyzer
{
private:
    Tree &tree;
    vector<string> errors;
    vector<unordered_map<string, SymbolInfo>> scopes;

public:
    SemanticAnalyzer(Tree &t) : tree(t) {}

    void analyze()
    {
        Node *root = tree.getRoot();
        if (!root)
        {
            errors.push_back("Árbol vacío para análisis semántico.");
            return;
        }
        pushScope(); // global
        analyzeNode(root);
        popScope();
    }

    const vector<string> &getErrors() const { return errors; }

private:
    void pushScope() { scopes.emplace_back(); }
    void popScope()
    {
        if (!scopes.empty())
            scopes.pop_back();
    }
    unordered_map<string, SymbolInfo> &currentScope() { return scopes.back(); }

    optional<SymbolInfo> lookup(const string &name)
    {
        for (int i = (int)scopes.size() - 1; i >= 0; --i)
        {
            auto &m = scopes[i];
            auto it = m.find(name);
            if (it != m.end())
                return it->second;
        }
        return nullopt;
    }

    bool declaredInCurrentScope(const string &name) { return currentScope().find(name) != currentScope().end(); }

    void declare(const string &name, const SymbolInfo &info)
    {
        if (declaredInCurrentScope(name))
        {
            errors.push_back("Línea " + to_string(info.declaredLine) + ": redeclaración de '" + name + "'.");
            return;
        }
        currentScope()[name] = info;
    }

    static bool isNumeric(const string &t) { return t == "int" || t == "float" || t == "double" || t == "long" || t == "short"; }
    static bool isString(const string &t) { return t == "string" || t == "char*"; }
    static bool isBool(const string &t) { return t == "bool"; }

    static bool typesCompatible(const string &declType, const string &exprType)
    {
        if (declType == exprType)
            return true;
        if (isNumeric(declType) && isNumeric(exprType))
            return true;
        if (isString(declType) && isString(exprType))
            return true;
        return false;
    }

    // operador binario/assignment
    string combineBinaryOp(const string &a, const string &b, const string &op, int line)
    {
        if (op == "=")
        {
            // asignación: a = b
            if (a.empty() || a == "unknown")
            {
                errors.push_back("Línea " + to_string(line) + ": lado izquierdo de '=' no es una variable conocida.");
                return "unknown";
            }
            if (!typesCompatible(a, b))
            {
                errors.push_back("Línea " + to_string(line) + ": asignación incompatible ('" + a + "' = '" + b + "').");
                return "unknown";
            }
            return a;
        }

        if (op == "+" || op == "-" || op == "*" || op == "/" || op == "%")
        {
            if (isNumeric(a) && isNumeric(b))
            {
                if (a == "double" || b == "double" || a == "float" || b == "float")
                    return "double";
                return "int";
            }
            if (op == "+" && (isString(a) || isString(b)))
                return "string";
            errors.push_back("Línea " + to_string(line) + ": operador aritmético '" + op + "' aplicado a operandos no numéricos ('" + a + "' y '" + b + "').");
            return "unknown";
        }
        if (op == "==" || op == "!=")
        {
            if (a == b || (isNumeric(a) && isNumeric(b)) || (isString(a) && isString(b)))
                return "bool";
            errors.push_back("Línea " + to_string(line) + ": comparación '" + op + "' entre tipos incompatibles ('" + a + "' y '" + b + "').");
            return "unknown";
        }
        if (op == "<" || op == "<=" || op == ">" || op == ">=")
        {
            if ((isNumeric(a) && isNumeric(b)) || (isString(a) && isString(b)))
                return "bool";
            errors.push_back("Línea " + to_string(line) + ": operador relacional '" + op + "' aplicado a tipos no comparables ('" + a + "' y '" + b + "').");
            return "unknown";
        }
        if (op == "&&" || op == "||")
        {
            if (isBool(a) && isBool(b))
                return "bool";
            errors.push_back("Línea " + to_string(line) + ": operador lógico '" + op + "' requiere booleanos.");
            return "unknown";
        }
        // otros operadores -> unknown sin error
        return "unknown";
    }

    // infiere el tipo de una expresión
    string inferExpressionType(Node *expr)
    {
        if (!expr)
            return "";
        if (expr->childCount() == 0)
            return "unknown";

        // si sólo un child y es nodo terminal
        if (expr->childCount() == 1)
        {
            Node *c = expr->getChild(0);
            if (c)
                return inferNodeType(c);
        }

        string currentType = "";
        string lastOp = "";
        for (int i = 0; i < (int)expr->childCount(); ++i)
        {
            Node *c = expr->getChild(i);
            if (!c)
                continue;
            if (c->type == "OPERATOR")
            {
                lastOp = c->value;
                continue;
            }
            string t = inferNodeType(c);
            if (currentType.empty())
                currentType = t;
            else if (!lastOp.empty())
            {
                string out = combineBinaryOp(currentType, t, lastOp, c->line);
                currentType = out.empty() ? "unknown" : out;
                lastOp.clear();
            }
            else
            {
                // secuencia operando-operdando sin operador en medio -> ignore
            }
        }
        return currentType.empty() ? "unknown" : currentType;
    }

    string inferNodeType(Node *node)
    {
        if (!node)
            return "";
        if (node->type == "NUMBER")
        {
            if (node->value.find('.') != string::npos || node->value.find('e') != string::npos || node->value.find('E') != string::npos)
                return "double";
            return "int";
        }
        if (node->type == "STRING")
            return "string";
        if (node->type == "IDENTIFIER" || node->type == "VARIABLE")
        {
            string name = node->value;
            auto sym = lookup(name);
            if (!sym.has_value())
            {
                errors.push_back("Línea " + to_string(node->line) + ": uso de identificador no declarado '" + name + "'.");
                return "unknown";
            }
            return sym->type;
        }
        if (node->type == "MEMBER")
            return "unknown";
        if (node->type == "CALL")
        {
            string callee = node->value;
            auto sym = lookup(callee);
            if (sym.has_value() && sym->isFunction)
            {
                // comprobar aridad
                if (sym->paramTypes.size() != node->childCount())
                    errors.push_back("Línea " + to_string(node->line) + ": llamada a '" + callee + "' con " + to_string(node->childCount()) + " args, se esperaban " + to_string(sym->paramTypes.size()) + ".");
                // comparar tipos de args
                for (size_t i = 0; i < node->childCount() && i < sym->paramTypes.size(); ++i)
                {
                    string at = inferExpressionType(node->getChild(i));
                    string exp = sym->paramTypes[i];
                    if (at != "unknown" && exp != "" && !typesCompatible(exp, at))
                        errors.push_back("Línea " + to_string(node->getChild(i)->line) + ": argumento " + to_string(i + 1) + " de '" + callee + "' tiene tipo '" + at + "', se esperaba '" + exp + "'.");
                }
                return sym->returnType.empty() ? "unknown" : sym->returnType;
            }
            return "unknown";
        }
        if (node->type == "EXPRESSION")
            return inferExpressionType(node);
        if (node->type == "DECLARATION")
            return node->value;
        return "unknown";
    }

    // análisis recursivo
    void analyzeNode(Node *node)
    {
        if (!node)
            return;

        if (node->type == "PROGRAM")
        {
            for (Node *c : node->children)
                analyzeNode(c);
            return;
        }

        if (node->type == "CLASS")
        {
            // declarar nombre de clase en scope actual
            if (node->childCount() > 0 && node->getChild(0)->type == "IDENTIFIER")
            {
                string cname = node->getChild(0)->value;
                SymbolInfo s;
                s.type = cname;
                s.declaredLine = node->line;
                declare(cname, s);
            }
            // abrir scope para miembros (permanece durante análisis de miembros)
            pushScope();
            size_t start = 0;
            if (node->childCount() > 0 && node->getChild(0)->type == "IDENTIFIER")
                start = 1;
            for (size_t i = start; i < node->childCount(); ++i)
                analyzeNode(node->getChild(i));
            popScope();
            return;
        }

        if (node->type == "DECLARATION")
        {
            string typ = node->value;
            int ln = node->line;
            Node *nameNode = (node->childCount() > 0) ? node->getChild(0) : nullptr;
            Node *exprNode = (node->childCount() > 1) ? node->getChild(1) : nullptr;
            if (!nameNode || nameNode->type != "VARIABLE")
            {
                errors.push_back("Línea " + to_string(ln) + ": declaración sin identificador válido.");
            }
            else
            {
                SymbolInfo info;
                info.type = typ;
                info.declaredLine = nameNode->line;
                declare(nameNode->value, info);
                if (exprNode)
                {
                    string et = inferNodeType(exprNode);
                    if (et != "unknown" && !typesCompatible(typ, et))
                        errors.push_back("Línea " + to_string(exprNode->line) + ": asignación incompatible: '" + nameNode->value + "' declarado '" + typ + "' pero se asigna '" + et + "'.");
                }
            }
            return;
        }

        if (node->type == "IF" || node->type == "WHILE")
        {
            if (node->childCount() > 0)
            {
                Node *cond = node->getChild(0);
                string ct = inferNodeType(cond);
                if (!(isBool(ct) || isNumeric(ct) || ct == "unknown"))
                    errors.push_back("Línea " + to_string(cond->line) + ": condición de '" + node->type + "' debe ser booleana o numérica (encontrado '" + ct + "').");
            }
            pushScope();
            for (size_t i = 1; i < node->childCount(); ++i)
                analyzeNode(node->getChild(i));
            popScope();
            return;
        }

        if (node->type == "FOR")
        {
            // abrir scope del for antes de evaluar la condición/incremento
            pushScope();
            // analizar inicialización, condición, incremento y cuerpo en orden
            for (size_t i = 0; i < node->childCount(); ++i)
            {
                Node *ch = node->getChild(i);
                if (i <= 2)
                {
                    // si es condición o incremento, inferir tipo (ahora la declaración ya está en el scope)
                    if (ch)
                    {
                        if (ch->type == "EXPRESSION")
                        {
                            // inferir tipo para condición (i==1) o incremento (i==2)
                            string t = inferNodeType(ch);
                            if (i == 1)
                            {
                                if (!(isBool(t) || isNumeric(t) || t == "unknown"))
                                    errors.push_back("Línea " + to_string(ch->line) + ": condición de 'for' debe ser booleana o numérica (encontrado '" + t + "').");
                            }
                        }
                        // también analizar declaraciones internas
                        analyzeNode(ch);
                    }
                }
                else
                {
                    analyzeNode(ch);
                }
            }
            popScope();
            return;
        }

        if (node->type == "TRY")
        {
            pushScope();
            for (Node *c : node->children)
                analyzeNode(c);
            popScope();
            return;
        }
        if (node->type == "CATCH")
        {
            // cheque de parametros
            if (node->childCount() > 0)
            {
                Node *param = node->getChild(0);
                if (!(param->type == "IDENTIFIER" || param->type == "EXPRESSION"))
                    errors.push_back("Línea " + to_string(node->line) + ": 'catch' debe tener IDENTIFIER o EXPRESSION como parámetro.");
            }
            pushScope();
            for (size_t i = 1; i < node->childCount(); ++i)
                analyzeNode(node->getChild(i));
            popScope();
            return;
        }

        if (node->type == "EXPRESSION")
        {
            // inferir para reportar errores de tipos/ops
            inferExpressionType(node);
            // recorrer hijos por si hay llamadas/identificadores que declaren
            for (Node *c : node->children)
                analyzeNode(c);
            return;
        }

        // default recurse
        for (Node *c : node->children)
            analyzeNode(c);
    }
};

// ---------------- main ----------------

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        cerr << "Uso: ./semxer <lexer.log>\n";
        return 1;
    }

    Sintxer parser;
    if (!parser.loadTokens(argv[1]))
        return 1;
    parser.parse();

    SemanticAnalyzer sem(parser.getTree());
    sem.analyze();

    const auto &err = sem.getErrors();
    if (err.empty())
    {
        cout << "\033[1;32m[OK]\033[0m Semántica válida. No se encontraron errores semánticos.\n";
        return 0;
    }
    for (const auto &e : err)
        cout << "\033[1;31m[SEMXER]\033[0m " << e << endl;
    return 0;
}

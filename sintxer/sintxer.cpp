#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <sstream>
#include <algorithm>
#include <unordered_set>
#include "tree/tree.h"
#include "tree/node.h"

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
    vector<string> errors;
    Tree tree;

    const unordered_set<string> controlKeywords = {"if", "while", "for", "try", "catch", "return", "break", "continue"};

public:
    Sintxer() : pos(0) {}

    bool loadTokens(const string &filename)
    {
        ifstream file(filename);
        if (!file.is_open())
        {
            cerr << "No se pudo abrir el archivo: " << filename << endl;
            return false;
        }

        string line;
        int fileLine = 0;
        bool inTokenSection = false;

        while (getline(file, line))
        {
            fileLine++;
            if (line.find("=== LEXICAL TOKENS ===") != string::npos)
            {
                inTokenSection = true;
                continue;
            }
            if (!inTokenSection)
                continue;
            if (line.empty() || line.find("===") != string::npos)
                break;

            size_t start = line.find('[');
            size_t end = line.find(']');
            size_t linePos = line.find("(line ");
            if (start == string::npos || end == string::npos || linePos == string::npos)
                continue;

            string type = line.substr(start + 1, end - start - 1);
            string value = line.substr(end + 2, linePos - end - 3);
            int lineNum = stoi(line.substr(linePos + 6, line.size() - linePos - 7));

            // Normalizar tipos
            string rawType = type;
            auto trim = [&](string &s)
            {
                size_t a = s.find_first_not_of(" \t");
                size_t b = s.find_last_not_of(" \t");
                if (a == string::npos)
                    s = "";
                else
                    s = s.substr(a, b - a + 1);
            };
            trim(rawType);
            trim(type);
            trim(value);

            if (rawType.find("VARIABLE") != string::npos || rawType.find("PARAMETER") != string::npos ||
                rawType.find("IDENTIFIER") != string::npos)
            {
                type = "IDENTIFIER";
            }
            else if (rawType == "KEYWORD")
            {
                string low = value;
                transform(low.begin(), low.end(), low.begin(), ::tolower);
                if (controlKeywords.find(low) != controlKeywords.end())
                {
                    type = "KEYWORD";
                    value = low;
                }
                else
                {
                    type = "IDENTIFIER";
                }
            }
            else if (rawType.find("TYPE") != string::npos)
            {
                type = "TYPE";
            }
            else if (rawType == "CLASS")
            {
                type = "CLASS";
            }
            else
            {
                // NUMBER, OPERATOR, SYMBOL, STRING...
            }

            tokens.push_back({type, value, lineNum});
        }

        file.close();
        return !tokens.empty();
    }

    void parse()
    {
        pos = 0;
        tree.clear();
        Node *root = new Node("PROGRAM", "ROOT");
        tree.setRoot(root);

        // Bucle principal
        while (pos < (int)tokens.size())
        {
            Token before = currentToken();
            parseStatement(root);

            // Si parseStatement no consumió tokens, registramos y avanzamos 1 para evitar loop infinito.
            Token after = currentToken();
            if (after.line == before.line && after.type == before.type)
            {
                errors.push_back("Línea " + to_string(before.line) + ": token no reconocido o parseo atascado '" + before.value + "'. Avanzando para continuar análisis.");
                advance();
            }
        }

        tree.validate(errors);

        if (errors.empty())
            cout << "\033[1;32m[OK]\033[0m Sintaxis válida. No se encontraron errores." << endl;
        else
            for (const auto &e : errors)
                cout << "\033[1;31m[ERROR]\033[0m " << e << endl;
    }

private:
    Token currentToken() { return pos < (int)tokens.size() ? tokens[pos] : Token{"EOF", "", -1}; }
    Token peekToken(int offset = 1)
    {
        int p = pos + offset;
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

        // Si encontramos un bloque directamente, tratarlo como statement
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
                parseIf(parent);
            else if (t.value == "while")
                parseWhile(parent);
            else if (t.value == "for")
                parseFor(parent);
            else if (t.value == "try")
                parseTry(parent);
            else if (t.value == "catch")
                parseCatch(parent);
            else
                parseExpressionStatement(parent);
            return;
        }

        if (t.type.find("TYPE") != string::npos || t.type == "TYPE")
        {
            parseDeclaration(parent);
            return;
        }

        // por defecto: expresión/statement normal
        parseExpressionStatement(parent);
    }

    void parseClass(Node *parent)
    {
        Token t = currentToken();
        int lineNum = t.line;
        Node *classNode = new Node("CLASS", "", lineNum);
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
            else
            {
                errors.push_back("Línea " + to_string(lineNum) + ": se esperaba identificador después de 'class'.");
            }
        }

        if (!match("SYMBOL", "{"))
        {
            errors.push_back("Línea " + to_string(lineNum) + ": 'class' sin '{' de apertura.");
            return;
        }

        while (pos < (int)tokens.size() && !match("SYMBOL", "}"))
        {
            Token before = currentToken();
            parseStatement(classNode);
            if (currentToken().line == before.line && currentToken().type == before.type)
            {
                errors.push_back("Línea " + to_string(before.line) + ": token inesperado dentro de class '" + before.value + "'. Avanzando.");
                advance();
            }
        }
    }

    void parseIf(Node *parent)
    {
        Token t = currentToken();
        int lineNum = t.line;
        Node *ifNode = new Node("IF", "if", lineNum);
        parent->addChild(ifNode);
        advance(); // consumir 'if'

        if (!match("SYMBOL", "("))
            errors.push_back("Línea " + to_string(lineNum) + ": 'if' sin '('");

        Node *cond = parseExpression();
        if (cond && cond->childCount() > 0)
            ifNode->addChild(cond);

        if (!match("SYMBOL", ")"))
            errors.push_back("Línea " + to_string(lineNum) + ": 'if' sin ')' en condición");

        parseBlock(ifNode);
    }

    void parseWhile(Node *parent)
    {
        Token t = currentToken();
        int lineNum = t.line;
        Node *whileNode = new Node("WHILE", "while", lineNum);
        parent->addChild(whileNode);
        advance(); // consumir 'while'

        if (!match("SYMBOL", "("))
            errors.push_back("Línea " + to_string(lineNum) + ": 'while' sin '('");

        Node *cond = parseExpression();
        if (cond && cond->childCount() > 0)
            whileNode->addChild(cond);

        if (!match("SYMBOL", ")"))
            errors.push_back("Línea " + to_string(lineNum) + ": 'while' sin ')' en condición");

        parseBlock(whileNode);
    }

    void parseFor(Node *parent)
    {
        Token t = currentToken();
        int lineNum = t.line;
        Node *forNode = new Node("FOR", "for", lineNum);
        parent->addChild(forNode);
        advance(); // consumir 'for'

        if (!match("SYMBOL", "("))
            errors.push_back("Línea " + to_string(lineNum) + ": 'for' sin '('");

        Token cur = currentToken();
        if (cur.type == "TYPE")
        {
            parseDeclaration(forNode, false);
        }
        else
        {
            Node *init = parseExpression();
            if (init && init->childCount() > 0)
                forNode->addChild(init);
        }

        if (!match("SYMBOL", ";"))
            errors.push_back("Línea " + to_string(lineNum) + ": 'for' sin ';' después de inicialización");

        Node *cond = parseExpression();
        if (cond && cond->childCount() > 0)
            forNode->addChild(cond);

        if (!match("SYMBOL", ";"))
            errors.push_back("Línea " + to_string(lineNum) + ": 'for' sin ';' después de condición");

        // incremento
        Node *inc = parseExpression();
        if (inc && inc->childCount() > 0)
            forNode->addChild(inc);
        else
        {
            // si no hay incremento, añadir expresión vacía para que validate vea 3 children
            Node *emptyInc = new Node("EXPRESSION", "", t.line);
            forNode->addChild(emptyInc);
        }

        if (!match("SYMBOL", ")"))
            errors.push_back("Línea " + to_string(lineNum) + ": 'for' sin ')'");

        parseBlock(forNode);
    }

    void parseTry(Node *parent)
    {
        Token t = currentToken();
        int lineNum = t.line;
        Node *tryNode = new Node("TRY", "try", lineNum);
        parent->addChild(tryNode);
        advance();
        parseBlock(tryNode);
    }

    void parseCatch(Node *parent)
    {
        Token t = currentToken();
        int lineNum = t.line;
        Node *catchNode = new Node("CATCH", "catch", lineNum);
        parent->addChild(catchNode);
        advance();

        if (!match("SYMBOL", "("))
            errors.push_back("Línea " + to_string(lineNum) + ": 'catch' sin '('");

        Node *cond = parseExpression();
        if (cond && cond->childCount() > 0)
            catchNode->addChild(cond);

        if (!match("SYMBOL", ")"))
            errors.push_back("Línea " + to_string(lineNum) + ": 'catch' sin ')' en condición");

        parseBlock(catchNode);
    }

    // parseDeclaration ahora devuelve Node* y acepta flag para requerir o no ';'
    Node *parseDeclaration(Node *parent, bool requireSemicolon = true)
    {
        Token t = currentToken();
        int lineNum = t.line;
        Node *declNode = new Node("DECLARATION", t.value, lineNum);
        if (parent)
            parent->addChild(declNode);
        advance();

        Token next = currentToken();
        if (next.type == "IDENTIFIER")
        {
            Node *varNode = new Node("VARIABLE", next.value, next.line);
            declNode->addChild(varNode);
            advance();

            if (match("OPERATOR", "="))
            {
                Node *expr = parseExpression();
                if (expr && expr->childCount() > 0)
                    declNode->addChild(expr);
            }
        }
        else
        {
            errors.push_back("Línea " + to_string(lineNum) + ": se esperaba identificador en declaración");
            if (next.type != "EOF")
                advance();
        }

        if (requireSemicolon)
        {
            if (!match("SYMBOL", ";"))
                errors.push_back("Línea " + to_string(lineNum) + ": falta ';' al final de declaración");
        }

        return declNode;
    }

    void parseBlock(Node *parent)
    {
        Token t = currentToken();
        if (!match("SYMBOL", "{"))
        {
            errors.push_back("Línea " + to_string(t.line) + ": se esperaba '{' para bloque");
            return;
        }

        while (pos < (int)tokens.size() && !match("SYMBOL", "}"))
        {
            Token before = currentToken();
            parseStatement(parent);
            // prevenir ciclo infinito
            if (currentToken().line == before.line && currentToken().type == before.type)
            {
                errors.push_back("Línea " + to_string(before.line) + ": token inesperado '" + before.value + "'. Avanzando para continuar.");
                advance();
            }
        }
    }

    Node *parseExpression()
    {
        Token t = currentToken();
        Node *exprNode = new Node("EXPRESSION", "", t.line);
        Node *lastNode = nullptr;
        bool expectOperand = true;

        if (!(t.type == "NUMBER" || t.type == "IDENTIFIER" || t.type == "STRING" || (t.type == "SYMBOL" && t.value == "(")))
        {
            return exprNode;
        }

        while (pos < (int)tokens.size())
        {
            t = currentToken();

            if (t.type == "NUMBER" || t.type == "STRING")
            {
                Node *n = new Node(t.type, t.value, t.line);
                exprNode->addChild(n);
                lastNode = n;
                expectOperand = false;
                advance();
                continue;
            }

            if (t.type == "IDENTIFIER")
            {
                string callee = t.value;
                int calleeLine = t.line;
                advance();

                while (true)
                {
                    Token dot = currentToken();
                    if (dot.type == "OPERATOR" && dot.value == ".")
                    {
                        Token after = peekToken(0);
                        Token next = peekToken(1);
                        if (next.type == "IDENTIFIER")
                        {
                            advance();
                            advance();
                            callee += ".";
                            callee += next.value;
                            continue;
                        }
                        else
                        {
                            break;
                        }
                    }
                    break;
                }

                // Si luego viene '(' -> es una llamada
                Token afterCallee = currentToken();
                if (afterCallee.type == "SYMBOL" && afterCallee.value == "(")
                {
                    advance();
                    Node *call = new Node("CALL", callee, calleeLine);
                    while (pos < (int)tokens.size() && !(currentToken().type == "SYMBOL" && currentToken().value == ")"))
                    {
                        Node *arg = parseExpression();
                        if (arg && arg->childCount() > 0)
                            call->addChild(arg);
                        if (!match("SYMBOL", ","))
                            break;
                    }
                    if (!match("SYMBOL", ")"))
                    {
                        errors.push_back("Línea " + to_string(calleeLine) + ": falta ')' en llamada a '" + callee + "'.");
                    }
                    exprNode->addChild(call);
                    lastNode = call;
                    expectOperand = false;
                    continue;
                }
                else
                {
                    Node *idnode;
                    if (callee.find('.') != string::npos)
                        idnode = new Node("MEMBER", callee, calleeLine);
                    else
                        idnode = new Node("IDENTIFIER", callee, calleeLine);

                    exprNode->addChild(idnode);
                    lastNode = idnode;
                    expectOperand = false;
                    continue;
                }
            }

            if (t.type == "SYMBOL" && t.value == "(")
            {
                advance();
                Node *sub = parseExpression();
                exprNode->addChild(sub);
                if (!match("SYMBOL", ")"))
                    errors.push_back("Línea " + to_string(t.line) + ": falta ')' en expresión");
                lastNode = sub;
                expectOperand = false;
                continue;
            }

            if (t.type == "OPERATOR")
            {
                string op = t.value;

                bool isPostfix = (op == "++" || op == "--");

                if (isPostfix)
                {
                    if (lastNode != nullptr && !expectOperand)
                    {
                        Node *opNode = new Node("OPERATOR", op, t.line);
                        exprNode->addChild(opNode);
                        expectOperand = false;
                        lastNode = opNode;
                        advance();
                        continue;
                    }
                    else
                    {
                        Node *opNode = new Node("OPERATOR", op, t.line);
                        exprNode->addChild(opNode);
                        expectOperand = true;
                        lastNode = opNode;
                        advance();
                        continue;
                    }
                }
                else
                {
                    if (expectOperand)
                    {
                        errors.push_back("Línea " + to_string(t.line) + ": operador '" + op + "' inesperado");
                        Node *opNode = new Node("OPERATOR", op, t.line);
                        exprNode->addChild(opNode);
                        lastNode = opNode;
                        expectOperand = true;
                        advance();
                        continue;
                    }
                    else
                    {
                        Node *opNode = new Node("OPERATOR", op, t.line);
                        exprNode->addChild(opNode);
                        lastNode = opNode;
                        expectOperand = true;
                        advance();
                        continue;
                    }
                }
            }

            // cualquier otro token termina la expresión
            break;
        }

        if (expectOperand && lastNode != nullptr)
            errors.push_back("Línea " + to_string(lastNode->line) + ": expresión incompleta al final");

        return exprNode;
    }

    void parseExpressionStatement(Node *parent)
    {
        Node *expr = parseExpression();

        if (!expr || expr->childCount() == 0)
        {
            Token t = currentToken();
            errors.push_back("Línea " + to_string(t.line) + ": expresión vacía o token inesperado '" + t.value + "'. Avanzando.");
            if (t.type != "EOF")
                advance();
            return;
        }

        parent->addChild(expr);

        Token t = currentToken();
        if (!match("SYMBOL", ";"))
            errors.push_back("Línea " + to_string(t.line) + ": falta ';' al final de statement");
    }
};

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        cerr << "Uso: ./sintxer <lexer.log>" << endl;
        return 1;
    }

    Sintxer parser;
    if (!parser.loadTokens(argv[1]))
        return 1;

    parser.parse();
    return 0;
}

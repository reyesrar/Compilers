#ifndef TREE_H
#define TREE_H

#include "node.h"
#include <iostream>
#include <vector>
#include <string>

using namespace std;

class Tree
{
private:
    Node *root;

public:
    Tree() : root(nullptr) {}
    ~Tree() { clear(); }

    Node *getRoot() { return root; }
    void setRoot(Node *r) { root = r; }

    // Elimina recursivamente todo el árbol
    void clear()
    {
        clearNode(root);
        root = nullptr;
    }

    // Imprime árbol (para debugging)
    void print() const
    {
        if (!root)
        {
            cout << "(empty tree)\n";
            return;
        }
        root->print(0);
    }

    // Valida la estructura del árbol y añade mensajes de error
    bool validate(vector<string> &errors)
    {
        if (!root)
        {
            errors.push_back("Árbol vacío: no se encontró el nodo raíz.");
            return false;
        }
        validateNode(root, errors);
        return errors.empty();
    }

private:
    // Eliminación recursiva
    void clearNode(Node *node)
    {
        if (!node)
            return;
        for (Node *child : node->children)
            clearNode(child);
        delete node;
    }

    // Validación para nodos
    void validateNode(Node *node, vector<string> &errors)
    {
        if (!node)
            return;

        // Validar nodos según su tipo
        if (node->type == "IF")
        {
            if (node->childCount() < 1)
            {
                pushError(errors, node->line, "'if' sin condición ni bloque.");
            }
            else
            {
                Node *cond = node->getChild(0);
                if (!cond || cond->type != "EXPRESSION")
                    pushError(errors, node->line, "'if' debe tener una EXPRESSION como primera child (la condición).");
            }
        }
        else if (node->type == "WHILE")
        {
            if (node->childCount() < 1)
            {
                pushError(errors, node->line, "'while' sin condición ni bloque.");
            }
            else
            {
                Node *cond = node->getChild(0);
                if (!cond || cond->type != "EXPRESSION")
                    pushError(errors, node->line, "'while' debe tener una EXPRESSION como primera child (la condición).");
            }
        }
        else if (node->type == "FOR")
        {
            if (node->childCount() < 3)
            {
                pushError(errors, node->line, "'for' incompleto: se esperan (init; cond; inc).");
            }
            else
            {
                Node *init = node->getChild(0);
                Node *cond = node->getChild(1);
                Node *inc = node->getChild(2);
                if (!init || !(init->type == "DECLARATION" || init->type == "EXPRESSION" || init->type == "TYPE"))
                    pushError(errors, node->line, "'for' inicialización (child 0) inválida; debe ser DECLARATION o EXPRESSION.");
                if (!cond || cond->type != "EXPRESSION")
                    pushError(errors, node->line, "'for' condición (child 1) inválida; debe ser EXPRESSION.");
                if (!inc || inc->type != "EXPRESSION")
                    pushError(errors, node->line, "'for' incremento (child 2) inválido; debe ser EXPRESSION.");
            }
        }
        else if (node->type == "CATCH")
        {
            if (node->childCount() < 1)
                pushError(errors, node->line, "'catch' sin parámetros ni bloque.");
            else
            {
                Node *param = node->getChild(0);
                if (!param || (param->type != "EXPRESSION" && param->type != "IDENTIFIER"))
                    pushError(errors, node->line, "'catch' debe tener un parámetro/condición (IDENTIFIER o EXPRESSION).");
            }
        }
        else if (node->type == "TRY")
        {
            if (node->childCount() == 0)
                pushError(errors, node->line, "'try' sin cuerpo (bloque vacío).");
        }

        // Validación de expresiones: operadores y operandos
        if (node->type == "EXPRESSION")
            validateExpression(node, errors);

        // Recurseivamente validar hijos
        for (Node *c : node->children)
            validateNode(c, errors);
    }

    // Chequea que dentro de una EXPRESSION los operandos y operadores estén alternando razonablemente.
    void validateExpression(Node *expr, vector<string> &errors)
    {
        if (!expr)
            return;
        bool expectOperand = true;
        Node *last = nullptr;

        for (Node *child : expr->children)
        {
            if (!child)
                continue;

            bool isPostfixOp = (child->type == "OPERATOR" && (child->value == "++" || child->value == "--"));

            bool isOperand = (child->type == "NUMBER" || child->type == "IDENTIFIER" ||
                              child->type == "STRING" || child->type == "EXPRESSION" ||
                              child->type == "CALL" || child->type == "MEMBER");

            bool isOperator = (child->type == "OPERATOR");

            if (expectOperand)
            {
                if (!isOperand)
                {
                    string val = child->value.empty() ? child->type : child->value;
                    pushError(errors, child->line, string("Se esperaba operando en expresión, encontrado '") + val + "'.");
                }
                else
                {
                    expectOperand = false;
                }
            }
            else
            {
                // Aquí se espera operador, si es postfix (++, --) se acepta también
                if (isPostfixOp)
                {
                    // válido: postfix aplicado al operando anterior
                }
                else if (!isOperator)
                {
                    string val = child->value.empty() ? child->type : child->value;
                    pushError(errors, child->line, string("Se esperaba operador en expresión, encontrado '") + val + "'.");
                }
                else
                {
                    // operador consumido -> ahora esperamos un operando
                    expectOperand = true;
                }
            }
            last = child;
        }

        // Si la última expectativa era un operando -> expresión terminada en operador
        if (expectOperand && last)
        {
            pushError(errors, last->line, "Expresión incompleta: termina con un operador o falta operando final.");
        }
    }

    // Helper para agregar error con contexto de línea
    void pushError(vector<string> &errors, int line, const string &msg)
    {
        ostringstream ss;
        if (line >= 0)
            ss << "Línea " << line << ": ";
        ss << msg;
        errors.push_back(ss.str());
    }
};

#endif // TREE_H

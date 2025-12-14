#ifndef NODE_H
#define NODE_H

#include <string>
#include <vector>
#include <iostream>
#include <sstream>

using namespace std;

// Nodo para un árbol sintáctico n-ario
struct Node
{
    string type;             // Tipo de nodo
    string value;            // Valor del token
    int line;                // Línea del token original
    vector<Node *> children; // Nodos hijos

    Node(const string &type_, const string &val = "", int line_ = -1)
        : type(type_), value(val), line(line_) {}

    ~Node() = default;

    // Añade hijo
    void addChild(Node *child) { children.push_back(child); }

    // Acceso a hijos
    size_t childCount() const { return children.size(); }
    Node *getChild(size_t i) const { return (i < children.size()) ? children[i] : nullptr; }

    // Comprueba tipo
    bool isType(const string &t) const { return type == t; }

    // Debugging
    string toString() const
    {
        ostringstream ss;
        ss << type;
        if (!value.empty())
            ss << ":" << value;
        if (line >= 0)
            ss << " [l" << line << "]";
        return ss.str();
    }

    // Imprimir
    void print(int indent = 0) const
    {
        for (int i = 0; i < indent; ++i)
            cout << "  ";
        cout << "- " << toString() << "\n";
        for (const Node *c : children)
            if (c)
                c->print(indent + 1);
    }
};

#endif // NODE_H

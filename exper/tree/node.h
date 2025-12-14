#ifndef NODE_H
#define NODE_H

#include <string>
#include <cctype>

using namespace std;

// Node
struct Node
{
    string value; // Number, variable, or operator
    Node *left;   // Left child
    Node *right;  // Right child

    Node(const string &val) : value(val), left(nullptr), right(nullptr) {}

    // Determines if the node is an arithmetic operator
    bool isOperator() const
    {
        return (value == "+" || value == "-" || value == "*" || value == "/");
    }

    // Determines if the node represents a number
    bool isNumber() const
    {
        if (value.empty())
            return false;
        for (char c : value)
        {
            if (!isdigit(c) && c != '.')
                return false;
        }
        return true;
    }

    // Determines if the node is a variable (neither operator nor number)
    bool isVariable() const
    {
        return !isOperator() && !isNumber();
    }
};

#endif

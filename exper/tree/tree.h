#ifndef TREE_H
#define TREE_H

#include <iostream>
#include <stack>
#include <sstream>
#include <fstream>
#include <regex>
#include <map>
#include <cmath>
#include <ctime>
#include <cstring>
#include "node.h"

using namespace std;

class ExpressionTree
{
private:
    Node *root;
    ofstream logFile;
    map<string, double> variableValues; // To store variable values

    // Priority
    int precedence(const string &op)
    {
        if (op == "+" || op == "-")
            return 1;
        if (op == "*" || op == "/")
            return 2;
        return 0;
    }

    // Shunting Yard
    vector<string> shuntingYard(const string &expr)
    {
        vector<string> output;
        stack<string> operators;
        string token;
        istringstream iss(expr);

        while (iss >> token)
        {
            if (isOperand(token))
            {
                output.push_back(token);
            }
            else if (token == "(")
            {
                operators.push(token);
            }
            else if (token == ")")
            {
                while (!operators.empty() && operators.top() != "(")
                {
                    output.push_back(operators.top());
                    operators.pop();
                }
                if (!operators.empty())
                    operators.pop();
            }
            else if (isOperator(token))
            {
                while (!operators.empty() && precedence(operators.top()) >= precedence(token))
                {
                    output.push_back(operators.top());
                    operators.pop();
                }
                operators.push(token);
            }
        }

        while (!operators.empty())
        {
            output.push_back(operators.top());
            operators.pop();
        }
        return output;
    }

    // Builds tree
    Node *buildTree(const vector<string> &postfix)
    {
        stack<Node *> stack;
        for (const string &token : postfix)
        {
            if (isOperand(token))
            {
                stack.push(new Node(token));
            }
            else if (isOperator(token))
            {
                if (stack.size() < 2)
                    return nullptr;
                Node *right = stack.top();
                stack.pop();
                Node *left = stack.top();
                stack.pop();
                Node *newNode = new Node(token);
                newNode->left = left;
                newNode->right = right;
                stack.push(newNode);
            }
        }
        return (stack.empty()) ? nullptr : stack.top();
    }

    // Checks if a token is an operator
    bool isOperator(const string &token)
    {
        return (token == "+" || token == "-" || token == "*" || token == "/");
    }

    // Checks if a token is an operand (number or variable)
    bool isOperand(const string &token)
    {
        return !isOperator(token) && token != "(" && token != ")";
    }

    // Evaluates the tree recursively
    double evaluateNode(Node *node)
    {
        if (!node)
            return 0;

        if (node->isNumber())
        {
            return stod(node->value);
        }

        if (node->isVariable())
        {
            if (variableValues.find(node->value) == variableValues.end())
            {
                double val;
                cout << "\033[1;33mIngrese el valor de " << node->value << ": \033[0m";
                cin >> val;
                variableValues[node->value] = val;
                logMessage("Variable " + node->value + " = " + to_string(val));
            }
            return variableValues[node->value];
        }

        // Evaluate subtrees
        double leftVal = evaluateNode(node->left);
        double rightVal = evaluateNode(node->right);

        if (node->value == "+")
            return leftVal + rightVal;
        if (node->value == "-")
            return leftVal - rightVal;
        if (node->value == "*")
            return leftVal * rightVal;
        if (node->value == "/")
        {
            if (rightVal == 0)
            {
                cout << "\033[1;31m[ERROR]\033[0m División entre cero detectada.\n";
                logMessage("Error: División entre cero.");
                return 0;
            }
            return leftVal / rightVal;
        }
        return 0;
    }

    // Logs a message with a timestamp
    void logMessage(const string &msg)
    {
        time_t now = time(nullptr);
        char *dt = ctime(&now);
        dt[strlen(dt) - 1] = '\0'; // Remove newline
        logFile << "[" << dt << "] " << msg << endl;
    }

public:
    ExpressionTree() : root(nullptr)
    {
        logFile.open("parser.log", ios::trunc);
    }

    ~ExpressionTree()
    {
        logFile.close();
    }

    // Builds the tree from an expression
    bool buildFromExpression(const string &expr)
    {
        string spacedExpr = addSpaces(expr);
        if (!validateExpression(spacedExpr))
        {
            cout << "\033[1;31m[ERROR]\033[0m Expresión inválida: " << expr << endl;
            logMessage("Error en expresión: " + expr);
            return false;
        }
        vector<string> postfix = shuntingYard(spacedExpr);
        root = buildTree(postfix);
        logMessage("Árbol construido para expresión: " + expr);
        return true;
    }

    // Valida estructura básica de la expresión
    bool validateExpression(const string &expr)
    {
        int balance = 0;
        bool lastWasOp = true;
        istringstream iss(expr);
        string token;

        while (iss >> token)
        {
            if (token == "(")
                balance++;
            else if (token == ")")
                balance--;
            if (balance < 0)
                return false;

            if (isOperator(token))
            {
                if (lastWasOp)
                    return false;
                lastWasOp = true;
            }
            else
            {
                lastWasOp = false;
            }
        }
        return balance == 0 && !lastWasOp;
    }

    // Evalúa el árbol completo
    double evaluateTree()
    {
        if (!root)
            return 0;
        double result = evaluateNode(root);
        cout << "\033[1;32m[RESULTADO]\033[0m " << result << endl;
        logMessage("Resultado = " + to_string(result));
        return result;
    }

    // Agrega espacios entre tokens para el parser
    string addSpaces(const string &expr)
    {
        string spaced;
        for (char c : expr)
        {
            if (c == '(' || c == ')' || c == '+' || c == '-' || c == '*' || c == '/')
                spaced += " " + string(1, c) + " ";
            else
                spaced += c;
        }
        return spaced;
    }
};

#endif

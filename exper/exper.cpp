#include <iostream>
#include <fstream>
#include <string>
#include "tree/tree.h"

using namespace std;

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        cout << "\033[1;31m[ERROR]\033[0m Debe especificar un archivo .java\n";
        return 1;
    }

    string filename = argv[1];
    ifstream file(filename);
    if (!file.is_open())
    {
        cout << "\033[1;31m[ERROR]\033[0m No se pudo abrir el archivo: " << filename << endl;
        return 1;
    }

    cout << "\033[1;34m[INFO]\033[0m Analizando archivo: " << filename << endl;

    ExpressionTree tree;
    string line, expression;
    int lineNumber = 1;

    while (getline(file, line))
    {
        for (char c : line)
        {
            if (c == ';')
            {
                if (!expression.empty())
                {
                    cout << "\033[1;36m[EXPR]\033[0m Línea " << lineNumber << ": " << expression << endl;

                    if (tree.buildFromExpression(expression))
                    {
                        tree.evaluateTree();
                    }
                    else
                    {
                        cout << "\033[1;31m[ERROR]\033[0m Estructura inválida: " << expression << endl;
                    }

                    expression.clear();
                }
            }
            else
            {
                expression += c;
            }
        }
        lineNumber++;
    }

    if (!expression.empty())
    {
        cout << "\033[1;36m[EXPR]\033[0m Línea " << lineNumber << ": " << expression << endl;
        if (tree.buildFromExpression(expression))
        {
            tree.evaluateTree();
        }
        else
        {
            cout << "\033[1;31m[ERROR]\033[0m Estructura inválida: " << expression << endl;
        }
    }

    cout << "\n\033[1;32mAnálisis completado.\033[0m\n";
    return 0;
}

#pragma once
#include <iostream>
#include "node.h"

using namespace std;

template <class T>
class List
{
private:
    Node<T> *head = nullptr;
    Node<T> *current = nullptr;
    int count = 0;

public:
    List() = default;
    void add(T object);
    T get(int index);
    void set(int index, T object);
    void deleteObj(int index);
    int size();
    T remove(int index);
    T first();
    T next();
    T prior();
    T last();
};

template <class T>
void List<T>::add(T object)
{
    Node<T> *newNode = new Node<T>(object);
    if (head == nullptr)
    {
        head = newNode;
    }
    else
    {
        Node<T> *current = head;
        while (current->getNext() != nullptr)
            current = current->getNext();
        current->setNext(newNode);
    }
    count++;
}

template <class T>
T List<T>::get(int index)
{
    Node<T> *current = head;
    for (int i = 0; i < index; i++)
        current = current->getNext();
    return current->getData();
}

template <class T>
void List<T>::set(int index, T object)
{
    if (index < 0 || index >= count)
        throw out_of_range("Index out of range");
    Node<T> *current = head;
    for (int i = 0; i < index; i++)
        current = current->getNext();
    current->setData(object);
}

template <class T>
void List<T>::deleteObj(int index)
{
    if (index < 0 || index >= count)
        throw out_of_range("Index out of range");
    Node<T> *toDelete = head;
    Node<T> *prev = nullptr;
    for (int i = 0; i < index; i++)
    {
        prev = toDelete;
        toDelete = toDelete->getNext();
    }
    if (prev == nullptr)
        head = toDelete->getNext();
    else
        prev->setNext(toDelete->getNext());
    delete toDelete;
    count--;
}

template <class T>
T List<T>::remove(int index)
{
    if (index < 0 || index >= count)
        throw out_of_range("Index out of range");
    Node<T> *toDelete = head;
    Node<T> *prev = nullptr;
    for (int i = 0; i < index; i++)
    {
        prev = toDelete;
        toDelete = toDelete->getNext();
    }
    T data = toDelete->getData();
    if (prev == nullptr)
        head = toDelete->getNext();
    else
        prev->setNext(toDelete->getNext());
    if (current == toDelete)
        current = toDelete->getNext();
    delete toDelete;
    count--;
    return data;
}

template <class T>
T List<T>::first()
{
    if (head == nullptr)
        throw out_of_range("List is empty");
    current = head;
    return current->getData();
}

template <class T>
T List<T>::next()
{
    if (current == nullptr || current->getNext() == nullptr)
        throw out_of_range("No next element");
    current = current->getNext();
    return current->getData();
}

template <class T>
T List<T>::prior()
{
    if (current == nullptr || current == head)
        throw out_of_range("No prior element");
    Node<T> *prev = head;
    while (prev != nullptr && prev->getNext() != current)
        prev = prev->getNext();
    if (prev == nullptr)
        throw out_of_range("No prior element");
    current = prev;
    return current->getData();
}

template <class T>
T List<T>::last()
{
    if (head == nullptr)
        throw out_of_range("List is empty");
    Node<T> *temp = head;
    while (temp->getNext() != nullptr)
        temp = temp->getNext();
    current = temp;
    return current->getData();
}

template <class T>
int List<T>::size()
{
    return count;
}
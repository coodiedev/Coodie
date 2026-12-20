#pragma once 
#include <vector>
#include <memory>
#include <string>
#include <string>

enum class ExprKind {
    Number,
    Var,
    Binary,
    Statement
};

enum class StmtKind
{
    Let,
    Print,
    IF_BTW
};
struct Expr {
    ExprKind kind;
    int value = 0; //Numbers
    std::string name; //Variables
    std::string operators; //Operators
    Expr* left = nullptr; // Binary
    Expr* right = nullptr; // Binary

};

// Τΰιλ: syntax.h

#ifndef SYNTAX_H
#define SYNTAX_H

#include "scanner.h"
#include "SemanticTree.h"
#include <vector>

class Syntax {
public:
    Syntax(Scanner* scanner);
    ~Syntax();
    void analyze();
    void error(const std::string& message);
    bool hasSemanticErrors() const;

private:
    Scanner* sc;
    SemanticTree* sem_tree;
    Token currentToken;
    std::vector<Token> lookahead_buffer;

    bool hasErrors;
    Node* currentFunctionNode;

    void nextToken();
    Token lookForward(int k = 1);
    void consume(TokenType expected);

    void P();
    void E();
    void F();
    void V();
    PrimitiveDataType T();
    void I(PrimitiveDataType base_type);
    void O();
    void C();
    void G();
    void S();
    void W();
    void K();
    void Z();
    void A();
    void parseReturnStatement();

    Node* Expr();
    Node* R();
    Node* N();
    Node* X();
    Node* Y();
    Node* D();
    Node* U();
    Node* J();
    Node* Op();
    Node* Const();
};

#endif // SYNTAX_H
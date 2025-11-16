// Τΰιλ: SemanticTree.h

#ifndef SEMANTIC_TREE_H
#define SEMANTIC_TREE_H

#include "defs.h"
#include <string>
#include <vector>

class Syntax;

enum TypeObject { ObjEmpty, ObjVar, ObjFunct, ObjConst, ObjType, ObjFuncPtr };
enum PrimitiveDataType { UndefinedType, IntType, CharType, DoubleType, VoidType, ErrorType };

struct Node {
    std::string id;
    TypeObject objType;
    PrimitiveDataType dataType;
    bool isConst;
    int paramCount;
    bool isInitialized;
};

std::string primTypeToString(PrimitiveDataType type);

class SemanticTree {
public:
    SemanticTree();
    ~SemanticTree();

    void enterScope();
    void exitScope();

    void semDeclareVariable(const std::string& id, PrimitiveDataType type, bool initialized, bool force = false);
    void semDeclareFunction(const std::string& id, PrimitiveDataType returnType, Syntax* parser);
    Node* findUp(const std::string& id);

    void semCheckIsLValue(Node* node, Syntax* parser);
    Node* semCheckAssignment(Node* left, Node* right, Syntax* parser);
    Node* semCheckExpression(Node* left, TokenType op, Node* right, Syntax* parser);
    void semCheckSwitchExpr(Node* expr, Syntax* parser);
    void semCheckCaseValue(Node* const_expr, Syntax* parser);
    Node* semCheckFunctionCall(Node* funcNode, Syntax* parser);
    void semCheckReturn(Node* funcNode, Node* exprNode, Syntax* parser);

    void printTree();

private:
    struct TreeNode {
        Node data;
        TreeNode* parent;
        TreeNode* left;
        TreeNode* right;
    };

    TreeNode* root;
    TreeNode* current_scope_level;
    TreeNode* current_list_tail;

    void addNode(const Node& data);
    void deleteSubTree(TreeNode* node);
    void printSubTree(TreeNode* node, int depth);

    Node* findInCurrentScope(const std::string& id);
};

#endif // SEMANTIC_TREE_H
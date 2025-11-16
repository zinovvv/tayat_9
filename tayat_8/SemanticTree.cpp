#include "SemanticTree.h"
#include "syntax.h"
#include <iostream>
#include <iomanip>
#include <stdexcept>
#include <map>


SemanticTree::SemanticTree() {
    // Создаем корень дерева, который представляет глобальную область видимости.
    root = new TreeNode{ { "<global_scope>", ObjEmpty, UndefinedType, false, 0, false }, nullptr, nullptr, nullptr };
    // У каждой области есть свой список объявлений, создаем начало этого списка.
    TreeNode* listStart = new TreeNode{ { "<list_start>", ObjEmpty, UndefinedType, false, 0, false }, root, nullptr, nullptr };
    root->left = listStart;

    // Указатели для навигации: current_scope_level - на текущий блок кода ({...}),
    // current_list_tail - на конец списка переменных в этом блоке.
    current_scope_level = root;
    current_list_tail = listStart;
}
SemanticTree::~SemanticTree() { deleteSubTree(root); }
void SemanticTree::deleteSubTree(TreeNode* node) { if (!node) return; deleteSubTree(node->left); deleteSubTree(node->right); delete node; }

// Этот метод вызывается при входе в новую область видимости (когда встречаем '{' или заголовок функции).
void SemanticTree::enterScope() {
    // Создаем в дереве новый узел для этой области, связывая его с родительской.
    TreeNode* newLevel = new TreeNode{ { "<level>", ObjEmpty, UndefinedType, false, 0, false }, current_scope_level, nullptr, nullptr };
    if (current_list_tail->left == nullptr) { current_list_tail->left = newLevel; }
    else { TreeNode* temp = current_list_tail->left; while (temp->right != nullptr) temp = temp->right; temp->right = newLevel; }
    // Внутри новой области создаем свой собственный список для будущих переменных.
    TreeNode* listStart = new TreeNode{ { "<list_start>", ObjEmpty, UndefinedType, false, 0, false }, newLevel, nullptr, nullptr };
    newLevel->left = listStart;
    // "Переезжаем" в новую, только что созданную область.
    current_scope_level = newLevel;
    current_list_tail = listStart;
}

// Вызывается при выходе из области видимости (когда встречаем '}').
void SemanticTree::exitScope() {
    if (current_scope_level->parent != nullptr) {
        // Просто "поднимаемся" на уровень выше к родительской области.
        current_scope_level = current_scope_level->parent;
        // Восстанавливаем указатель на конец списка в этой старой области.
        TreeNode* tail = current_scope_level->left;
        while (tail->right != nullptr) { tail = tail->right; }
        current_list_tail = tail;
    }
}
void SemanticTree::addNode(const Node& data) {
    TreeNode* newNode = new TreeNode{ data, current_scope_level, nullptr, nullptr };
    current_list_tail->right = newNode;
    current_list_tail = newNode;
}


Node* SemanticTree::findInCurrentScope(const std::string& id) {
    // Ищем идентификатор только в текущей области видимости.
    // Это нужно для проверки на повторное объявление переменной в том же блоке.
    for (TreeNode* p = current_scope_level->left->right; p != nullptr; p = p->right) {
        if (p->data.id == id) {
            return &p->data;
        }
    }
    return nullptr;
}

void SemanticTree::semDeclareVariable(const std::string& id, PrimitiveDataType type, bool initialized, bool force) {
    // Если это не принудительное добавление (для нейтрализации ошибок),
    // то проверяем, не была ли переменная уже объявлена в этом блоке.
    if (!force && findInCurrentScope(id)) {
        throw std::runtime_error("Семантическая ошибка: Повторное объявление идентификатора '" + id + "' в той же области видимости.");
    }
    Node newNodeData = { id, ObjVar, type, false, 0, initialized };
    addNode(newNodeData);
}

void SemanticTree::semDeclareFunction(const std::string& id, PrimitiveDataType returnType, Syntax* parser) {
    if (findInCurrentScope(id)) {
        parser->error("Семантическая ошибка: Повторное объявление идентификатора '" + id + "' в той же области видимости.");
    }
    Node newNodeData = { id, ObjFunct, returnType, false, 0, false };
    addNode(newNodeData);
}

// Главный метод поиска. Ищет идентификатор, двигаясь от текущей области "вверх" к глобальной.
Node* SemanticTree::findUp(const std::string& id) {
    // Начинаем с текущей области.
    for (TreeNode* scope = current_scope_level; scope != nullptr; scope = scope->parent) {
        // Ищем в списке переменных текущей области.
        for (TreeNode* p = scope->left->right; p != nullptr; p = p->right) {
            if (p->data.id == id) {
                // Нашли! Возвращаем самое "близкое" объявление.
                return &p->data;
            }
        }
        // Если не нашли, переходим к родительской области и повторяем поиск.
    }
    return nullptr;
}

// Проверяет, можно ли присваивать значение объекту слева от "=".
void SemanticTree::semCheckIsLValue(Node* node, Syntax* parser) {
    if (node->dataType == ErrorType) return;
    // l-value может быть только переменная.
    if (node->objType != ObjVar) {
        parser->error("Семантическая ошибка: Левый операнд присваивания должен быть переменной (l-value).");
    }
    if (node->isConst) {
        parser->error("Семантическая ошибка: Нельзя присваивать значение константе '" + node->id + "'.");
    }
}

// Проверяет совместимость типов при присваивании (a = b).
Node* SemanticTree::semCheckAssignment(Node* left, Node* right, Syntax* parser) {
    // Если один из операндов уже "испорчен" ошибкой, дальше не проверяем, чтобы не было лишних сообщений.
    if (left->dataType == ErrorType || right->dataType == ErrorType) {
        return new Node{ "<assign_result>", ObjEmpty, ErrorType, false, 0, true };
    }
    semCheckIsLValue(left, parser);

    // Специальная проверка: нельзя присвоить имя функции без вызова '()'.
    if (right->objType == ObjFuncPtr) {
        parser->error("Семантическая ошибка: нельзя присвоить функцию '" + right->id +
            "' переменной. Возможно, вы хотели вызвать функцию, добавив '()'?");
        return new Node{ "<assign_result>", ObjEmpty, ErrorType, false, 0, true };
    }

    PrimitiveDataType leftType = left->dataType;
    PrimitiveDataType rightType = right->dataType;

    bool compatible = false;

    // "Белый список" разрешенных неявных преобразований при присваивании.
    if (leftType == rightType) { // Типы полностью совпадают.
        compatible = true;
    }
    else if (leftType == DoubleType && (rightType == IntType || rightType == CharType)) { // Расширение до double.
        compatible = true;
    }
    else if (leftType == IntType && rightType == CharType) { // Расширение char до int.
        compatible = true;
    }
    else if (leftType == CharType && rightType == IntType) { // Допустимое сужение int до char.
        compatible = true;
    }

    // Если комбинация типов не попала в "белый список" - это ошибка.
    if (!compatible) {
        parser->error("Семантическая ошибка: Несовместимые типы при присваивании. Нельзя присвоить '" +
            primTypeToString(rightType) + "' переменной типа '" + primTypeToString(leftType) + "'.");
        return new Node{ "<assign_result>", ObjEmpty, ErrorType, false, 0, true };
    }

    return new Node{ "<assign_result>", ObjEmpty, leftType, false, 0, true };
}


// Проверяет совместимость типов в выражениях (a + b, c > d и т.д.).
Node* SemanticTree::semCheckExpression(Node* left, TokenType op, Node* right, Syntax* parser) {
    if (left->dataType == ErrorType || right->dataType == ErrorType) {
        return new Node{ "<expr_result>", ObjEmpty, ErrorType, false, 0, true };
    }

    PrimitiveDataType leftType = left->dataType;
    PrimitiveDataType rightType = right->dataType;

    // Таблица, которая описывает, какой тип будет у результата операции в зависимости от типов операндов.
    // Например, int + double = double.
    static const std::map<std::pair<PrimitiveDataType, PrimitiveDataType>, PrimitiveDataType> typePromotionRules = {
        // Если есть double, результат всегда double.
        {{DoubleType, DoubleType}, DoubleType},
        {{DoubleType, IntType},    DoubleType},
        {{IntType,    DoubleType}, DoubleType},
        {{DoubleType, CharType},   DoubleType},
        {{CharType,   DoubleType}, DoubleType},

        // Если нет double, но есть int, результат int.
        {{IntType,    IntType},    IntType},
        {{IntType,    CharType},   IntType},
        {{CharType,   IntType},    IntType},

        // char + char = int, по правилам C++.
        {{CharType,   CharType},   IntType}
    };

    PrimitiveDataType resultType = UndefinedType;

    switch (op) {
        // Для арифметических операций и сравнений используем общие правила повышения типов.
    case T_PLUS: case T_MINUS: case T_MUL: case T_DIV:
    case T_EQ: case T_NE: case T_LT: case T_LE: case T_GT: case T_GE:
    {
        auto it = typePromotionRules.find({ leftType, rightType });
        if (it == typePromotionRules.end()) {
            std::string op_str = (op >= T_EQ && op <= T_GE) ? "сравнения" : "арифметическая";
            parser->error("Семантическая ошибка: Недопустимая " + op_str + " операция между типами '" +
                primTypeToString(leftType) + "' и '" + primTypeToString(rightType) + "'.");
            resultType = ErrorType;
        }
        else {
            // Результат сравнения (==, < и т.д.) всегда int (0 или 1).
            resultType = (op >= T_EQ && op <= T_GE) ? IntType : it->second;
        }
        break;
    }

    // Для битовых операций и '%' нужны только целочисленные типы.
    case T_BIT_AND: case T_BIT_OR: case T_BIT_XOR: case T_MOD:
    {
        if ((leftType == IntType || leftType == CharType) && (rightType == IntType || rightType == CharType)) {
            resultType = IntType;
        }
        else {
            parser->error("Семантическая ошибка: Битовые операции и операция '%' требуют целочисленных операндов.");
            resultType = ErrorType;
        }
        break;
    }

    default:
        parser->error("Внутренняя ошибка: неизвестный оператор в semCheckExpression.");
        resultType = ErrorType;
    }
    return new Node{ "<expr_result>", ObjEmpty, resultType, false, 0, true };
}

// Проверка для оператора switch.
void SemanticTree::semCheckSwitchExpr(Node* expr, Syntax* parser) {
    if (expr->dataType == ErrorType) return;
    // Выражение в скобках switch() должно быть целым числом или символом.
    if (expr->dataType != IntType && expr->dataType != CharType) {
        parser->error("Семантическая ошибка: Выражение в операторе switch должно быть целочисленного типа.");
    }
}

// Проверка для метки case.
void SemanticTree::semCheckCaseValue(Node* const_expr, Syntax* parser) {
    if (const_expr->dataType == ErrorType) return;
    // Значение после case должно быть константой.
    if (!const_expr->isConst) parser->error("Семантическая ошибка: Выражение в case должно быть константой.");
    // И эта константа должна быть целым числом или символом.
    if (const_expr->dataType != IntType && const_expr->dataType != CharType) {
        parser->error("Семантическая ошибка: Константа в case должна быть целочисленного типа.");
    }
}

// Проверка для вызова функции, например, my_func().
Node* SemanticTree::semCheckFunctionCall(Node* funcNode, Syntax* parser) {
    if (funcNode->dataType == ErrorType) {
        return new Node{ "<func_call_result>", ObjEmpty, ErrorType, false, 0, true };
    }
    // Проверяем, что объект, который пытаются вызвать, действительно является функцией.
    if (funcNode->objType != ObjFunct) {
        parser->error("Семантическая ошибка: Идентификатор '" + funcNode->id + "' не является функцией и не может быть вызван.");
        return new Node{ "<func_call_result>", ObjEmpty, ErrorType, false, 0, true };
    }
    // Результатом вызова является значение, тип которого - это тип возврата функции.
    return new Node{ "<func_call_result>", ObjEmpty, funcNode->dataType, false, 0, true };
}

std::string primTypeToString(PrimitiveDataType type) {
    switch (type) {
    case IntType: return "int";
    case CharType: return "char";
    case DoubleType: return "double";
    case VoidType: return "void";
    case ErrorType: return "error_type";
    default: return "undefined";
    }
}

void SemanticTree::printTree() { std::cout << "\nСемантическое дерево\n"; printSubTree(root, 0); }
void SemanticTree::printSubTree(TreeNode* node, int depth) {
    if (!node) { return; }
    std::string left_child_name = (node->left) ? node->left->data.id : "nullptr";
    std::string right_sibling_name = (node->right) ? node->right->data.id : "nullptr";
    std::cout << std::string(depth * 4, ' ');
    std::cout << "Node(" << std::left << std::setw(16) << node->data.id + "):" << " L(" << std::setw(12) << left_child_name + ")," << " R(" << std::setw(12) << right_sibling_name + ")" << std::endl;
    printSubTree(node->left, depth + 1);
    printSubTree(node->right, depth);
}

// Проверка для оператора return.
void SemanticTree::semCheckReturn(Node* funcNode, Node* exprNode, Syntax* parser) {
    if (funcNode->dataType == ErrorType || exprNode->dataType == ErrorType) {
        return;
    }

    PrimitiveDataType funcReturnType = funcNode->dataType;
    PrimitiveDataType exprType = exprNode->dataType;

    bool compatible = false;
    // Правила совместимости типов здесь такие же, как при обычном присваивании.
    if (funcReturnType == exprType) compatible = true;
    else if (funcReturnType == DoubleType && (exprType == IntType || exprType == CharType)) compatible = true;
    else if (funcReturnType == IntType && exprType == CharType) compatible = true;

    if (!compatible) {
        parser->error("Семантическая ошибка: тип возвращаемого значения ('" + primTypeToString(exprType) +
            "') несовместим с типом функции ('" + primTypeToString(funcReturnType) + "').");
    }
}
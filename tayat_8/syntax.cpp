#include "syntax.h"
#include <iostream>
#include <stdexcept>
#include <iomanip>

Syntax::Syntax(Scanner* scanner) : sc(scanner), hasErrors(false), currentFunctionNode(nullptr) {
    sem_tree = new SemanticTree();
}

Syntax::~Syntax() {
    delete sem_tree;
}

// Этот метод теперь не прерывает работу, а просто выводит сообщение и ставит флаг ошибки.
// Это ключевая часть механизма нейтрализации ошибок.
void Syntax::error(const std::string& message) {
    std::cerr << "[ОШИБКА] Ошибка (строка " << currentToken.line <<
        "): " << message << ". Получен токен: '" << currentToken.text << "'" << std::endl;
    hasErrors = true;
}

bool Syntax::hasSemanticErrors() const {
    return hasErrors;
}

void Syntax::nextToken() {
    if (!lookahead_buffer.empty()) {
        currentToken = lookahead_buffer.front();
        lookahead_buffer.erase(lookahead_buffer.begin());
    }
    else {
        currentToken = sc->getNextToken();
    }
    if (currentToken.type == T_ERROR) {
        error("Синтаксическая ошибка: Недопустимый символ");
    }
}

// Заглядываем вперед в потоке токенов, чтобы принять решение о правилах грамматики.
Token Syntax::lookForward(int k) {
    while (lookahead_buffer.size() < k) {
        lookahead_buffer.push_back(sc->getNextToken());
    }
    return lookahead_buffer.at(k - 1);
}

// Проверяет, что текущий токен совпадает с ожидаемым, и считывает следующий.
// Если нет - это фатальная синтаксическая ошибка, анализ прекращается.
void Syntax::consume(TokenType expected) {
    if (currentToken.type == expected) {
        nextToken();
    }
    else {
        throw std::runtime_error("Синтаксическая ошибка (строка " + std::to_string(currentToken.line) + "): Ожидался токен типа " + tokenTypeToString(expected) + ", а получен '" + currentToken.text + "'");
    }
}

// Главный метод, запускающий анализ.
void Syntax::analyze() {
    nextToken();
    P();
    if (!hasErrors && currentToken.type != T_EOF) {
        throw std::runtime_error("Синтаксическая ошибка: Лишний текст после завершения программы");
    }
    sem_tree->printTree();
}

// P -> E* | Программа состоит из последовательности глобальных объявлений (функций или переменных).
void Syntax::P() {
    while (currentToken.type == T_INT || currentToken.type == T_CHAR || currentToken.type == T_DOUBLE) {
        E();
    }
}

// E -> F | V | Глобальное объявление - это либо функция (F), либо переменная (V).
// Решаем, что это, заглядывая на второй токен: если там (, то это функция.
void Syntax::E() {
    if (lookForward(2).type == T_LPAREN) {
        F();
    }
    else {
        V();
    }
}

// Разбор объявления и тела функции.
void Syntax::F() {
    PrimitiveDataType returnType = T();
    std::string funcName = currentToken.text;
    sem_tree->semDeclareFunction(funcName, returnType, this);
    Node* funcNode = sem_tree->findUp(funcName); // Находим узел только что объявленной функции.
    consume(T_IDENT);

    // Входим в новую область видимости для тела функции.
    sem_tree->enterScope();
    currentFunctionNode = funcNode; // Запоминаем, внутри какой функции мы находимся, для проверки return.
    consume(T_LPAREN);
    consume(T_RPAREN);

    consume(T_LBRACE);
    while (currentToken.type != T_RBRACE && currentToken.type != T_EOF) {
        G(); // Разбираем содержимое функции.
    }
    consume(T_RBRACE);
    currentFunctionNode = nullptr; // Вышли из функции, сбрасываем указатель.
    sem_tree->exitScope();
}

// V -> T I (, I)* ; | Разбор списка объявления переменных, например `int a, b=5, c;`
void Syntax::V() {
    PrimitiveDataType base_type = T();
    I(base_type);
    while (currentToken.type == T_COMMA) {
        consume(T_COMMA);
        I(base_type);
    }
    consume(T_SEMICOLON);
}

PrimitiveDataType Syntax::T() {
    switch (currentToken.type) {
    case T_INT:    nextToken(); return IntType;
    case T_CHAR:   nextToken(); return CharType;
    case T_DOUBLE: nextToken(); return DoubleType;
    default:       error("Синтаксическая ошибка: Ожидался тип данных"); return UndefinedType;
    }
}

// I -> ident (= Expr)? | Разбор одного элемента в списке объявления, например `a` или `b=5`.
void Syntax::I(PrimitiveDataType base_type) {
    std::string varName = currentToken.text;
    consume(T_IDENT);

    // Сначала объявляем переменную, чтобы получить ее узел для возможной проверки присваивания.
    try {
        sem_tree->semDeclareVariable(varName, base_type, false);
    }
    catch (const std::runtime_error& e) {
        error(e.what());
        // Если переменная уже была объявлена, просто пропускаем остаток инициализатора, чтобы не сломать парсер.
        if (currentToken.type == T_ASSIGN) {
            consume(T_ASSIGN);
            delete Expr();
        }
        return;
    }

    // Если есть инициализация (знак '=').
    if (currentToken.type == T_ASSIGN) {
        consume(T_ASSIGN);

        Node* left_node = sem_tree->findUp(varName); // Левая часть - сама переменная.
        Node* right_node = Expr();                   // Правая часть - выражение.

        // Вызываем семантическую проверку на совместимость типов.
        Node* result_node = sem_tree->semCheckAssignment(left_node, right_node, this);

        // Если все хорошо, помечаем переменную как инициализированную.
        if (left_node && left_node->dataType != ErrorType) {
            left_node->isInitialized = true;
        }

        delete right_node;
        delete result_node;
    }
}

// O -> ... | Выбор оператора для разбора (присваивание, switch, return и т.д.).
void Syntax::O() {
    switch (currentToken.type) {
    case T_IDENT:   A(); break; // Оператор начинается с идентификатора - это присваивание.
    case T_LBRACE:  C(); break; // Начинается с '{' - это составной оператор.
    case T_SWITCH:  S(); break;
    case T_SEMICOLON: consume(T_SEMICOLON); break; // Пустой оператор.
    case T_BREAK:   consume(T_BREAK); consume(T_SEMICOLON); break;
    case T_RETURN:
        parseReturnStatement(); // Начинается с 'return' - это оператор возврата.
        break;
    default:        error("Синтаксическая ошибка: Ожидался оператор"); break;
    }
}

// C -> { G* } | Разбор составного оператора (блока кода).
void Syntax::C() {
    consume(T_LBRACE);
    sem_tree->enterScope(); // Создаем для него новую область видимости.
    while (currentToken.type != T_RBRACE && currentToken.type != T_EOF) {
        G();
    }
    consume(T_RBRACE);
    sem_tree->exitScope(); // Уничтожаем область видимости при выходе из блока.
}

// G -> V | O | Содержимое блока - это либо объявление переменных (V), либо операторы (O).
void Syntax::G() {
    if (currentToken.type == T_INT || currentToken.type == T_CHAR || currentToken.type == T_DOUBLE) {
        V();
    }
    else {
        O();
    }
}

void Syntax::S() {
    consume(T_SWITCH);
    consume(T_LPAREN);
    Node* expr_node = Expr();
    sem_tree->semCheckSwitchExpr(expr_node, this);
    delete expr_node;
    consume(T_RPAREN);
    consume(T_LBRACE);
    W();
    consume(T_RBRACE);
}

void Syntax::W() {
    while (currentToken.type == T_CASE) K();
    if (currentToken.type == T_DEFAULT) Z();
}

void Syntax::K() {
    consume(T_CASE);
    Node* const_node = Const();
    sem_tree->semCheckCaseValue(const_node, this);
    delete const_node;
    consume(T_COLON);
    while (currentToken.type != T_CASE && currentToken.type != T_DEFAULT && currentToken.type != T_RBRACE && currentToken.type != T_EOF) {
        O();
    }
}

void Syntax::Z() {
    consume(T_DEFAULT);
    consume(T_COLON);
    while (currentToken.type != T_RBRACE && currentToken.type != T_EOF) {
        O();
    }
}

// A -> ident = Expr; | Разбор оператора присваивания.
void Syntax::A() {
    Token id_token = currentToken;
    Node* left_node = sem_tree->findUp(id_token.text);
    // Если переменная не найдена - это ошибка.
    if (!left_node) {
        // Сообщаем об ошибке и "лечим" ее, добавляя фиктивную переменную, чтобы не ругаться на нее снова.
        error("Семантическая ошибка: Идентификатор '" + id_token.text + "' не объявлен.");
        sem_tree->semDeclareVariable(id_token.text, ErrorType, true, true);
        left_node = sem_tree->findUp(id_token.text);
    }
    consume(T_IDENT);
    consume(T_ASSIGN);
    Node* right_node = Expr();

    Node* result_node = sem_tree->semCheckAssignment(left_node, right_node, this);

    delete right_node;
    delete result_node;

    consume(T_SEMICOLON);
}

#define PARSE_BINARY_EXPR(next_level_func, ...)\
    Node* left_node = next_level_func();\
    std::vector<TokenType> operators = {__VA_ARGS__};\
    while (true) {\
        bool found = false;\
        for(auto op_type : operators) {\
            if (currentToken.type == op_type) {\
                found = true; break;\
            }\
        }\
        if (!found) break;\
        Token op_token = currentToken;\
        nextToken();\
        Node* right_node = next_level_func();\
        Node* result_node = sem_tree->semCheckExpression(left_node, op_token.type, right_node, this);\
        delete left_node;\
        delete right_node;\
        left_node = result_node;\
    }\
    return left_node;

// Методы для разбора выражений с учетом приоритета операций.
Node* Syntax::Expr() { PARSE_BINARY_EXPR(R, T_EQ, T_NE); }
Node* Syntax::R() { PARSE_BINARY_EXPR(N, T_LT, T_LE, T_GT, T_GE); }
Node* Syntax::N() { PARSE_BINARY_EXPR(X, T_BIT_AND); }
Node* Syntax::X() { PARSE_BINARY_EXPR(Y, T_BIT_XOR); }
Node* Syntax::Y() { PARSE_BINARY_EXPR(D, T_BIT_OR); }
Node* Syntax::D() { PARSE_BINARY_EXPR(U, T_PLUS, T_MINUS); }
Node* Syntax::U() { PARSE_BINARY_EXPR(J, T_MUL, T_DIV, T_MOD); }

// Разбор унарных операций (~, -, +).
Node* Syntax::J() {
    if (currentToken.type == T_PLUS || currentToken.type == T_MINUS || currentToken.type == T_BIT_NOT) {
        nextToken();
    }
    return Op();
}

// Разбор самого простого операнда: переменной, константы, вызова функции или выражения в скобках.
Node* Syntax::Op() {
    switch (currentToken.type) {
    case T_IDENT: {
        Token id_token = currentToken;
        Node* id_node = sem_tree->findUp(id_token.text);
        if (!id_node) {
            error("Семантическая ошибка: Идентификатор '" + id_token.text + "' не объявлен.");
            sem_tree->semDeclareVariable(id_token.text, ErrorType, true, true);
            id_node = sem_tree->findUp(id_token.text);
        }
        nextToken();
        // Если за идентификатором идут скобки - это вызов функции.
        if (currentToken.type == T_LPAREN) {
            consume(T_LPAREN);
            consume(T_RPAREN);
            // Результатом является значение, которое вернет функция.
            return sem_tree->semCheckFunctionCall(id_node, this);
        }
        // Если скобок нет.
        else {
            // Если это имя переменной, то результатом является узел с ее типом.
            if (id_node->objType == ObjVar) {
                return new Node(*id_node);
            }
            // Если это имя функции без скобок - это не значение, а указатель на функцию.
            // Создаем специальный временный узел, чтобы пометить это для проверки присваивания.
            if (id_node->objType == ObjFunct) {
                return new Node{ id_node->id, ObjFuncPtr, UndefinedType, false, 0, false };
            }
            return new Node(*id_node);
        }
    }
    case T_DEC_CONST:
    case T_FLOAT_CONST:
    case T_CHAR_CONST:
        return Const();
    case T_LPAREN: {
        consume(T_LPAREN);
        Node* expr_node = Expr();
        consume(T_RPAREN);
        return expr_node;
    }
    default:
        throw std::runtime_error("Синтаксическая ошибка (строка " + std::to_string(currentToken.line) + "): Ожидался операнд");
        return nullptr;
    }
}

Node* Syntax::Const() {
    PrimitiveDataType type;
    switch (currentToken.type) {
    case T_DEC_CONST:   type = IntType; break;
    case T_FLOAT_CONST: type = DoubleType; break;
    case T_CHAR_CONST:  type = CharType; break;
    default: error("Синтаксическая ошибка: Ожидалась константа"); return nullptr;
    }
    Node* const_node = new Node{ currentToken.text, ObjConst, type, true, 0, true };
    nextToken();
    return const_node;
}

// Разбор оператора `return Expr;`
void Syntax::parseReturnStatement() {
    consume(T_RETURN);
    Node* expr_node = Expr();

    // Проверяем, что мы находимся внутри функции и что тип возвращаемого значения совпадает.
    if (currentFunctionNode) {
        sem_tree->semCheckReturn(currentFunctionNode, expr_node, this);
    }
    else {
        error("Семантическая ошибка: оператор return может использоваться только внутри функции.");
    }

    delete expr_node;
    consume(T_SEMICOLON);
}
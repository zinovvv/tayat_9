#ifndef DEFS_H
#define DEFS_H

#include <string>
#include <vector>

// Типы лексем для вашего языка
enum TokenType {
    // Ключевые слова
    T_INT, T_CHAR, T_DOUBLE, T_SWITCH, T_CASE, T_DEFAULT, T_BREAK,
    T_RETURN,
    // Идентификаторы
    T_IDENT,

    // Константы
    T_DEC_CONST,    // Целая
    T_FLOAT_CONST,  // Вещественная
    T_CHAR_CONST,   // Символьная

    // Операторы
    T_PLUS, T_MINUS, T_MUL, T_DIV, T_MOD,       // Арифметические + - * / %
    T_BIT_AND, T_BIT_OR, T_BIT_XOR, T_BIT_NOT,  // Битовые & | ^ ~
    T_EQ, T_NE, T_LT, T_LE, T_GT, T_GE,         // Сравнения == != < <= > >=
    T_ASSIGN,                                  // Присваивание =

    // Разделители
    T_SEMICOLON, T_LBRACE, T_RBRACE, T_LPAREN, T_RPAREN, T_COLON, T_COMMA,

    // Специальные лексемы
    T_EOF,      // Конец файла
    T_ERROR     // Ошибка
};

// Структура для хранения информации о лексеме
struct Token {
    TokenType type;
    std::string text;
    int line;
};

// Функция для преобразования типа токена в строку
std::string tokenTypeToString(TokenType type);

#endif // DEFS_H
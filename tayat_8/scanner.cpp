#include "scanner.h"
#include <cctype>
#include <iostream>

Scanner::Scanner(const std::string& source)
    : source_code(source), current_pos(0), current_line(1)
{
    // Здесь мы задаем список всех ключевых слов нашего языка.
    // Это нужно, чтобы отличать, например, `int` от переменной с именем `int`.
    keywords["int"] = T_INT;
    keywords["char"] = T_CHAR;
    keywords["double"] = T_DOUBLE;
    keywords["switch"] = T_SWITCH;
    keywords["case"] = T_CASE;
    keywords["default"] = T_DEFAULT;
    keywords["break"] = T_BREAK;
    keywords["return"] = T_RETURN;
}

char Scanner::peek() {
    if (current_pos >= source_code.length()) {
        return '\0';
    }
    return source_code[current_pos];
}

char Scanner::advance() {
    if (current_pos >= source_code.length()) {
        return '\0';
    }

    char current_char = source_code[current_pos];
    if (current_char == '\n') {
        current_line++;
    }
    current_pos++;
    return current_char;
}

void Scanner::skipWhitespaceAndComments() {
    while (true) {
        char c = peek();

        // Пропускаем пробелы, табы и переносы строк.
        if (isspace(c)) {
            advance();
            continue;
        }

        // Пропускаем однострочные комментарии вида // ...
        if (c == '/' && (current_pos + 1 < source_code.length() && source_code[current_pos + 1] == '/')) {
            while (peek() != '\n' && peek() != '\0') {
                advance();
            }
            continue;
        }

        // Пропускаем многострочные комментарии вида /* ... */
        if (c == '/' && (current_pos + 1 < source_code.length() && source_code[current_pos + 1] == '*')) {
            advance();
            advance();
            while (peek() != '\0') {
                if (peek() == '*' && (current_pos + 1 < source_code.length() && source_code[current_pos + 1] == '/')) {
                    advance();
                    advance();
                    break;
                }
                advance();
            }
            continue;
        }
        break;
    }
}

Token Scanner::getNextToken() {
    // Сначала всегда пропускаем все ненужное - пробелы и комментарии.
    skipWhitespaceAndComments();

    size_t start_pos = current_pos;
    int start_line = current_line;

    if (peek() == '\0') {
        return { T_EOF, "EOF", start_line };
    }

    char c = advance();

    // Блок для распознавания идентификаторов (переменных, функций) и ключевых слов.
    if (isalpha(c) || c == '_') {
        while (isalnum(peek()) || peek() == '_') {
            advance();
        }
        std::string text = source_code.substr(start_pos, current_pos - start_pos);

        // Проверяем, не является ли считанное слово ключевым.
        auto it = keywords.find(text);
        if (it != keywords.end()) {
            return { it->second, text, start_line }; // Да, это ключевое слово.
        }
        return { T_IDENT, text, start_line }; // Нет, это обычный идентификатор.
    }

    // Блок для распознавания числовых констант - как целых, так и вещественных.
    if (isdigit(c) || (c == '.' && isdigit(peek()))) {
        bool isFloat = (c == '.');
        if (!isFloat) {
            while (isdigit(peek())) {
                advance();
            }
        }
        if (peek() == '.') {
            isFloat = true;
            advance();
            while (isdigit(peek())) {
                advance();
            }
        }
        std::string text = source_code.substr(start_pos, current_pos - start_pos);
        return { isFloat ? T_FLOAT_CONST : T_DEC_CONST, text, start_line };
    }

    // Блок для распознавания символьных констант в одинарных кавычках, например, 'a'.
    if (c == '\'') {
        std::string text;
        if (peek() != '\0' && peek() != '\'') {
            text += advance();
        }
        if (peek() == '\'') {
            advance();
            return { T_CHAR_CONST, text, start_line };
        }
        return { T_ERROR, source_code.substr(start_pos, current_pos - start_pos), start_line };
    }

    // Блок для простых одно- и двухсимвольных операторов и разделителей.
    switch (c) {
    case '(': return { T_LPAREN, "(", start_line };
    case ')': return { T_RPAREN, ")", start_line };
    case '{': return { T_LBRACE, "{", start_line };
    case '}': return { T_RBRACE, "}", start_line };
    case ';': return { T_SEMICOLON, ";", start_line };
    case ':': return { T_COLON, ":", start_line };
    case ',': return { T_COMMA, ",", start_line };
    case '+': return { T_PLUS, "+", start_line };
    case '-': return { T_MINUS, "-", start_line };
    case '*': return { T_MUL, "*", start_line };
    case '/': return { T_DIV, "/", start_line };
    case '%': return { T_MOD, "%", start_line };
    case '&': return { T_BIT_AND, "&", start_line };
    case '|': return { T_BIT_OR, "|", start_line };
    case '^': return { T_BIT_XOR, "^", start_line };
    case '~': return { T_BIT_NOT, "~", start_line };
    case '=':
        if (peek() == '=') { advance(); return { T_EQ, "==", start_line }; }
        return { T_ASSIGN, "=", start_line };
    case '!':
        if (peek() == '=') { advance(); return { T_NE, "!=", start_line }; }
        break;
    case '<':
        if (peek() == '=') { advance(); return { T_LE, "<=", start_line }; }
        return { T_LT, "<", start_line };
    case '>':
        if (peek() == '=') { advance(); return { T_GE, ">=", start_line }; }
        return { T_GT, ">", start_line };
    }

    // Если мы дошли до сюда, значит, символ не подошел ни под одно правило.
    // Считаем его лексической ошибкой.
    std::string error_text(1, c);
    return { T_ERROR, error_text, start_line };
}

size_t Scanner::getPosition() {
    return current_pos;
}

int Scanner::getLine() {
    return current_line;
}

void Scanner::setPosition(size_t pos, int line) {
    current_pos = pos;
    current_line = line;
}

std::string tokenTypeToString(TokenType type) {
    switch (type) {
    case T_INT: return "T_INT";
    case T_CHAR: return "T_CHAR";
    case T_DOUBLE: return "T_DOUBLE";
    case T_SWITCH: return "T_SWITCH";
    case T_CASE: return "T_CASE";
    case T_DEFAULT: return "T_DEFAULT";
    case T_BREAK: return "T_BREAK";
    case T_RETURN: return "T_RETURN";
    case T_IDENT: return "T_IDENT";
    case T_DEC_CONST: return "T_DEC_CONST";
    case T_FLOAT_CONST: return "T_FLOAT_CONST";
    case T_CHAR_CONST: return "T_CHAR_CONST";
    case T_PLUS: return "T_PLUS";
    case T_MINUS: return "T_MINUS";
    case T_MUL: return "T_MUL";
    case T_DIV: return "T_DIV";
    case T_MOD: return "T_MOD";
    case T_BIT_AND: return "T_BIT_AND";
    case T_BIT_OR: return "T_BIT_OR";
    case T_BIT_XOR: return "T_BIT_XOR";
    case T_BIT_NOT: return "T_BIT_NOT";
    case T_ASSIGN: return "T_ASSIGN";
    case T_EQ: return "T_EQ";
    case T_NE: return "T_NE";
    case T_LT: return "T_LT";
    case T_LE: return "T_LE";
    case T_GT: return "T_GT";
    case T_GE: return "T_GE";
    case T_SEMICOLON: return "T_SEMICOLON";
    case T_LBRACE: return "T_LBRACE";
    case T_RBRACE: return "T_RBRACE";
    case T_LPAREN: return "T_LPAREN";
    case T_RPAREN: return "T_RPAREN";
    case T_COLON: return "T_COLON";
    case T_COMMA: return "T_COMMA";
    case T_EOF: return "T_EOF";
    case T_ERROR: return "T_ERROR";
    default: return "UNKNOWN_TOKEN";
    }
}
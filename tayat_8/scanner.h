#ifndef SCANNER_H
#define SCANNER_H

#include "defs.h"
#include <map>

class Scanner {
public:
    Scanner(const std::string& source);
    Token getNextToken();

    size_t getPosition();
    int getLine();
    void setPosition(size_t pos, int line);

private:
    std::string source_code;
    size_t current_pos;
    int current_line;
    std::map<std::string, TokenType> keywords;

    char peek();
    char advance();
    void skipWhitespaceAndComments();
};

#endif // SCANNER_H
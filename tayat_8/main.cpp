// Файл: main.cpp

#include <iostream>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include "scanner.h"
#include "syntax.h"

int main(int argc, char* argv[]) {
    setlocale(LC_ALL, "rus");

    if (argc < 2) {
        std::cerr << "Использование: " << argv[0] << " <filename>" << std::endl;
        return 1;
    }

    std::ifstream file(argv[1]);
    if (!file.is_open()) {
        std::cerr << "Не удалось открыть файл " << std::string(argv[1]) << std::endl;
        return 1;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string source = buffer.str();
    file.close();

    Scanner scanner(source);
    Syntax syntax_analyzer(&scanner);

    std::cout << "Начинаем Семантический анализ..." << std::endl;

    try {
        syntax_analyzer.analyze();
    }
    catch (const std::runtime_error& e) {
        std::cerr << "\n[ФАТАЛЬНАЯ ОШИБКА] " << e.what() << std::endl;
        return 1;
    }


    if (syntax_analyzer.hasSemanticErrors()) {
        std::cout << "\nСемантический анализ завершен с ошибками." << std::endl;
        return 1;
    }

    std::cout << "\nСемантический анализ успешно завершен." << std::endl;
    return 0;
}
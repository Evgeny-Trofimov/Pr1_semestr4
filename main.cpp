#include "server.h"
#include <iostream>
int main() {
    try {
        HttpServer server;
        server.run(8080);
    } catch(const std::exception& e) {
        std::cerr<<"Ошибка: "<<e.what()<<'\n';return 1;
    }
}

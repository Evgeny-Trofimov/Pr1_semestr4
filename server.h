#ifndef SERVER_H
#define SERVER_H
#include "business.h"
class HttpServer {
    BusinessLogic business;
    void handle(int fd, const std::string& ip);
public:
    void run(unsigned short port = 8080);
};
#endif

#include "protocol.h"
#include <arpa/inet.h>
#include <netinet/in.h>
#include <iostream>

struct Reply { int status; std::string body; };
Reply request(const std::string& method,const std::string& path,
              const std::string& token="",const Fields& fields={}) {
    int fd=socket(AF_INET,SOCK_STREAM,0);
    if(fd<0) throw std::runtime_error("Socket error");
    try {
        sockaddr_in addr{}; addr.sin_family=AF_INET; addr.sin_port=htons(8080);
        inet_pton(AF_INET,"127.0.0.1",&addr.sin_addr);
        timeval timeout{5,0};
        setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));
        setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout));
        if(connect(fd,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))<0)
            throw std::runtime_error("Сначала запустите сервер");
        std::string body=method=="POST"?jsonObject(fields):"";
        std::string headers=method+" "+path+" HTTP/1.1\r\nHost: 127.0.0.1:8080\r\n"
            "Connection: close\r\nContent-Type: application/json\r\nContent-Length: "+
            std::to_string(body.size())+"\r\n";
        if(!token.empty()) headers+="Authorization: Bearer "+token+"\r\n";
        sendAll(fd,headers+"\r\n"+body);
        auto m=receiveHttp(fd);
        std::istringstream start(m.firstLine);std::string version;int status=0;
        if(!(start>>version>>status))throw std::runtime_error("Invalid HTTP response");
        close(fd);return {status,m.body};
    } catch(...) { close(fd);throw; }
}
std::string prompt(const std::string& label) {
    std::cout<<label;std::string s;if(!std::getline(std::cin,s)) throw std::runtime_error("End of input");return s;
}
void printReply(const Reply& r) {
    std::cout<<"HTTP "<<r.status<<"\n"<<r.body<<"\n";
}
int main() {
    std::string token,role;
    while(std::cin) {
        try {
            std::cout<<"\n=== Безопасность жилого комплекса ===\n";
            if(token.empty()) {
                std::cout<<"1. Вход\n0. Завершить программу\n";
                auto choice=prompt("Выбор: ");
                if(choice=="0")break;
                if(choice!="1")continue;
                auto login=prompt("Логин: "),pass=prompt("Пароль: ");
                auto r=request("POST","/api/login","",{{"username",login},{"password",pass}});
                if(r.status==200) {
                    auto f=parseObject(r.body);token=field(f,"token");role=field(f,"role");
                    std::cout<<"Вход выполнен. Роль: "<<role<<"\n";
                } else printReply(r);
                continue;
            }
            std::cout<<"Роль: "<<role<<"\n"
                "1. Просмотр жильцов\n2. Добавление события доступа\n"
                "3. Просмотр журнала аудита\n4. Изменение роли пользователя\n"
                "5. Просмотр событий доступа\n6. Добавление жильца\n"
                "7. Блокировка пользователя\n8. Выход из учётной записи\n0. Завершить программу\n";
            auto choice=prompt("Выбор: ");
            Reply r{};
            if(choice=="0"||choice=="8") {
                r=request("POST","/api/logout",token);token.clear();role.clear();
                if(choice=="0")break;
            } else if(choice=="1") r=request("GET","/api/residents",token);
            else if(choice=="2") {
                auto id=prompt("ID жильца: "),type=prompt("Тип (ENTRY/EXIT): "),method=prompt("Метод (KEY/CARD/BIOMETRIC): ");
                r=request("POST","/api/access_events",token,{{"residentId",id},{"eventType",type},{"method",method}});
            } else if(choice=="3")r=request("GET","/api/audit",token);
            else if(choice=="4") {
                auto id=prompt("ID пользователя: "),newRole=prompt("Роль (Administrator/Security/Resident): ");
                r=request("POST","/api/users/role",token,{{"userId",id},{"role",newRole}});
            } else if(choice=="5")r=request("GET","/api/access_events",token);
            else if(choice=="6") {
                auto name=prompt("ФИО: "),apartment=prompt("Квартира: "),phone=prompt("Телефон: "),email=prompt("Email: ");
                r=request("POST","/api/residents",token,{{"fullName",name},{"apartmentNumber",apartment},{"phone",phone},{"email",email}});
            } else if(choice=="7") {
                auto id=prompt("ID пользователя: ");
                r=request("POST","/api/users/block",token,{{"userId",id}});
            } else continue;
            printReply(r);
            if(r.status==401){token.clear();role.clear();}
        } catch(const std::exception& e) {
            if(!std::cin)break;
            std::cerr<<"Ошибка: "<<e.what()<<"\n";
        }
    }
    return 0;
}

#include "server.h"
#include "protocol.h"
#include <netinet/in.h>
#include <arpa/inet.h>
#include <iostream>

namespace {
std::string jq(const std::string& s) { return jsonString(s); }
std::string jsonResident(const Resident& r) {
    return "{\"id\":"+std::to_string(r.id)+",\"fullName\":"+jq(r.fullName)+
        ",\"apartmentNumber\":"+jq(r.apartmentNumber)+",\"phone\":"+jq(r.phone)+",\"email\":"+jq(r.email)+"}";
}
std::string jsonEvent(const AccessEvent& e) {
    return "{\"id\":"+std::to_string(e.id)+",\"residentId\":"+std::to_string(e.residentId)+
        ",\"eventType\":"+jq(eventName(e.eventType))+",\"method\":"+jq(methodName(e.method))+
        ",\"timestamp\":"+std::to_string(e.timestamp)+",\"verifiedBy\":"+std::to_string(e.verifiedBy)+"}";
}
std::string jsonAudit(const AuditLog& a) {
    return "{\"id\":"+std::to_string(a.id)+",\"userId\":"+std::to_string(a.userId)+
        ",\"actionType\":"+jq(actionName(a.actionType))+",\"description\":"+jq(a.description)+
        ",\"ipAddress\":"+jq(a.ipAddress)+",\"timestamp\":"+std::to_string(a.timestamp)+"}";
}
template<class T,class F>
std::string jsonArray(const std::vector<T>& rows,F format) {
    std::string out="[";
    for(const auto& row:rows) { if(out.size()>1) out+=","; out+=format(row); }
    return out+"]";
}
std::string statusText(int status) {
    switch(status){
        case 200:return "OK"; case 201:return "Created"; case 400:return "Bad Request";
        case 401:return "Unauthorized"; case 403:return "Forbidden"; case 404:return "Not Found";
        default:return "Internal Server Error";
    }
}
void respond(int fd,int status,const std::string& body) {
    sendAll(fd,"HTTP/1.1 "+std::to_string(status)+" "+statusText(status)+
        "\r\nContent-Type: application/json; charset=utf-8\r\nContent-Length: "+
        std::to_string(body.size())+"\r\nConnection: close\r\nCache-Control: no-store\r\n\r\n"+body);
}
AccessEventType parseEvent(const std::string& s) {
    if(s=="ENTRY")return AccessEventType::ENTRY;
    if(s=="EXIT")return AccessEventType::EXIT;
    throw ApiError(400,"Invalid event type");
}
AccessMethod parseMethod(const std::string& s) {
    if(s=="KEY")return AccessMethod::KEY;
    if(s=="CARD")return AccessMethod::CARD;
    if(s=="BIOMETRIC")return AccessMethod::BIOMETRIC;
    throw ApiError(400,"Invalid access method");
}
}
void HttpServer::handle(int fd,const std::string& ip) {
    try {
        auto request=receiveHttp(fd);
        std::istringstream start(request.firstLine);
        std::string method,path,version;
        if(!(start>>method>>path>>version)) throw ApiError(400,"Invalid HTTP request");
        std::string token;
        auto auth=request.headers.find("authorization");
        if(auth!=request.headers.end() && auth->second.rfind("Bearer ",0)==0)
            token=auth->second.substr(7);
        Fields body;
        if(!request.body.empty()) body=parseObject(request.body);
        int status=200;
        std::string result;
        if(method=="POST" && path=="/api/login") {
            auto l=business.login(field(body,"username"),field(body,"password"),ip);
            result=jsonObject({{"token",l.token},{"role",roleName(l.role)}});
        } else if(method=="POST" && path=="/api/logout") {
            business.logout(token,ip); result=jsonObject({{"message","Logged out"}});
        } else if(method=="GET" && path=="/api/residents") {
            result=jsonArray(business.listResidents(token,ip),jsonResident);
        } else if(method=="POST" && path=="/api/residents") {
            result=jsonResident(business.addResident(token,{0,field(body,"fullName"),
                field(body,"apartmentNumber"),field(body,"phone"),field(body,"email")},ip));status=201;
        } else if(method=="POST" && path=="/api/access_events") {
            result=jsonEvent(business.addEvent(token,intField(body,"residentId"),
                parseEvent(field(body,"eventType")),parseMethod(field(body,"method")),ip));status=201;
        } else if(method=="GET" && path=="/api/access_events") {
            result=jsonArray(business.listEvents(token,ip),jsonEvent);
        } else if(method=="GET" && path=="/api/audit") {
            result=jsonArray(business.listAudit(token,ip),jsonAudit);
        } else if(method=="POST" && path=="/api/users/role") {
            business.changeRole(token,intField(body,"userId"),parseRole(field(body,"role")),ip);
            result=jsonObject({{"message","Role updated"}});
        } else if(method=="POST" && path=="/api/users/block") {
            business.blockUser(token,intField(body,"userId"),ip);
            result=jsonObject({{"message","User blocked"}});
        } else throw ApiError(404,"Endpoint not found");
        respond(fd,status,result);
    } catch(const ApiError& e) { respond(fd,e.status,jsonObject({{"error",e.what()}})); }
      catch(const std::invalid_argument& e) { respond(fd,400,jsonObject({{"error",e.what()}})); }
      catch(const std::out_of_range&) { respond(fd,400,jsonObject({{"error","Number out of range"}})); }
      catch(const std::exception& e) {
        std::cerr<<"Request error: "<<e.what()<<'\n';
        respond(fd,400,jsonObject({{"error","Request could not be processed"}}));
    }
}
void HttpServer::run(unsigned short port) {
    int fd=socket(AF_INET,SOCK_STREAM,0);
    if(fd<0) throw std::runtime_error("Cannot create socket");
    int yes=1;
    setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof(yes));
    sockaddr_in address{}; address.sin_family=AF_INET;
    address.sin_port=htons(port);address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    if(bind(fd,reinterpret_cast<sockaddr*>(&address),sizeof(address))<0 || listen(fd,16)<0) {
        close(fd);throw std::runtime_error("Cannot bind/listen on server port");
    }
    std::cout<<"Сервер запущен: http://127.0.0.1:"<<port<<std::endl;
    for(;;) {
        sockaddr_in peer{};socklen_t n=sizeof(peer);
        int client=accept(fd,reinterpret_cast<sockaddr*>(&peer),&n);
        if(client<0) { if(errno==EINTR) continue;break; }
        timeval timeout{5,0};
        setsockopt(client,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));
        setsockopt(client,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout));
        char ip[INET_ADDRSTRLEN]{};
        inet_ntop(AF_INET,&peer.sin_addr,ip,sizeof(ip));
        try { handle(client,ip); } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; }
        close(client);
    }
    close(fd);
}

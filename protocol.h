#ifndef PROTOCOL_H
#define PROTOCOL_H
// Общие функции HTTP/JSON для учебного клиента и сервера (Linux).
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#include <string>
#include <map>
#include <sstream>
#include <stdexcept>
#include <algorithm>
#include <cctype>

using Fields = std::map<std::string,std::string>;
inline std::string jsonString(const std::string& value) {
    std::string out = "\"";
    const char* hex = "0123456789abcdef";
    for (unsigned char c : value) {
        switch(c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 32) { out += "\\u00"; out += hex[c>>4]; out += hex[c&15]; }
                else out += static_cast<char>(c);
        }
    }
    return out + "\"";
}
inline std::string jsonObject(const Fields& f) {
    std::string out = "{";
    for (const auto& [key,value] : f) {
        if (out.size() > 1) out += ",";
        out += jsonString(key) + ":" + jsonString(value);
    }
    return out + "}";
}
// Разбор плоского JSON с обычными строковыми значениями и целыми числами.
inline Fields parseObject(const std::string& input) {
    size_t i = 0;
    auto ws = [&]() { while (i < input.size() && std::isspace(static_cast<unsigned char>(input[i]))) ++i; };
    auto expect = [&](char ch) {
        ws(); if (i >= input.size() || input[i++] != ch) throw std::invalid_argument("Invalid JSON");
    };
    auto str = [&]() {
        expect('"'); std::string value;
        while (i < input.size()) {
            char c = input[i++];
            if (c == '"') return value;
            if (c == '\\') {
                if (i == input.size()) break;
                char e = input[i++];
                switch(e) {
                    case '"': case '\\': case '/': value += e; break;
                    case 'n': value += '\n'; break;
                    case 'r': value += '\r'; break;
                    case 't': value += '\t'; break;
                    default: throw std::invalid_argument("Unsupported JSON escape");
                }
            } else {
                if (static_cast<unsigned char>(c) < 32) throw std::invalid_argument("Invalid JSON string");
                value += c;
            }
        }
        throw std::invalid_argument("Unterminated string");
    };
    Fields result;
    expect('{'); ws();
    if (i < input.size() && input[i] == '}') { ++i; }
    else {
        for (;;) {
            auto key = str(); expect(':'); ws();
            std::string value;
            if (i < input.size() && input[i] == '"') value = str();
            else {
                auto start = i;
                if (i < input.size() && input[i] == '-') ++i;
                auto digitStart = i;
                while (i < input.size() && std::isdigit(static_cast<unsigned char>(input[i]))) ++i;
                if (i == digitStart) throw std::invalid_argument("Expected string or integer");
                value = input.substr(start,i-start);
            }
            if (!result.emplace(key,value).second) throw std::invalid_argument("Duplicate JSON key");
            ws();
            if (i < input.size() && input[i] == '}') { ++i; break; }
            expect(',');
        }
    }
    ws(); if (i != input.size()) throw std::invalid_argument("Trailing JSON");
    return result;
}
inline std::string field(const Fields& f, const std::string& name) {
    auto it = f.find(name); if (it == f.end()) throw std::invalid_argument("Missing field: " + name);
    return it->second;
}
inline int intField(const Fields& f, const std::string& name) {
    auto s = field(f,name);
    size_t n = 0; int value = std::stoi(s,&n);
    if (n != s.size() || value <= 0) throw std::invalid_argument("Invalid ID");
    return value;
}
inline void sendAll(int fd, const std::string& message) {
    size_t offset = 0;
    while (offset < message.size()) {
        auto n = send(fd,message.data()+offset,message.size()-offset,MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) throw std::runtime_error("Socket send failed");
        offset += static_cast<size_t>(n);
    }
}
struct HttpMessage {
    std::string firstLine, body;
    Fields headers;
};
inline HttpMessage receiveHttp(int fd) {
    constexpr size_t limit = 1024*1024;
    std::string data; char buffer[4096];
    auto readMore = [&](){
        ssize_t n;
        do { n = recv(fd,buffer,sizeof(buffer),0); } while (n < 0 && errno == EINTR);
        if (n <= 0) throw std::runtime_error("Incomplete HTTP message");
        data.append(buffer,static_cast<size_t>(n));
        if (data.size() > limit) throw std::runtime_error("HTTP message too large");
    };
    size_t split;
    while ((split=data.find("\r\n\r\n")) == std::string::npos) readMore();
    std::istringstream lines(data.substr(0,split));
    HttpMessage m; std::getline(lines,m.firstLine);
    if (!m.firstLine.empty() && m.firstLine.back()=='\r') m.firstLine.pop_back();
    std::string line;
    while (std::getline(lines,line)) {
        if (!line.empty() && line.back()=='\r') line.pop_back();
        auto p = line.find(':');
        if (p==std::string::npos) throw std::runtime_error("Invalid HTTP header");
        auto key=line.substr(0,p), value=line.substr(p+1);
        std::transform(key.begin(),key.end(),key.begin(),[](unsigned char c){return std::tolower(c);});
        auto first=value.find_first_not_of(" \t");
        value=first==std::string::npos ? "" : value.substr(first);
        if (!m.headers.emplace(key,value).second) throw std::runtime_error("Duplicate HTTP header");
    }
    if (m.headers.count("transfer-encoding")) throw std::runtime_error("Unsupported transfer encoding");
    size_t length=0;
    if (m.headers.count("content-length")) {
        auto s=m.headers.at("content-length");
        if (s.empty() || !std::all_of(s.begin(),s.end(),[](unsigned char c){return std::isdigit(c);}))
            throw std::runtime_error("Invalid content length");
        length=std::stoul(s);
    }
    size_t start=split+4;
    if (length>limit-start) throw std::runtime_error("HTTP message too large");
    while (data.size()<start+length) readMore();
    m.body=data.substr(start,length);
    return m;
}
#endif

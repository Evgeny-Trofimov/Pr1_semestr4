#ifndef BUSINESS_H
#define BUSINESS_H
#include "dataaccess.h"
#include <map>
#include <stdexcept>

struct ApiError : std::runtime_error {
    int status;
    ApiError(int code, const std::string& message)
        : std::runtime_error(message), status(code) {}
};
struct LoginResult { std::string token; UserRole role; };
std::string roleName(UserRole role);
UserRole parseRole(const std::string& role);
std::string actionName(ActionType action);
std::string eventName(AccessEventType type);
std::string methodName(AccessMethod method);

class BusinessLogic {
    UserRepository users;
    ResidentRepository residents;
    AccessEventRepository events;
    AuditRepository audit;
    struct Session { int userId; std::time_t expires; };
    std::map<std::string, Session> sessions;
    SystemUser& requireUser(const std::string& token);
    void requireAdmin(const SystemUser& user);
    void log(int id, ActionType type, const std::string& description,
             const std::string& ip);
    void revoke(int id);
public:
    BusinessLogic();
    LoginResult login(const std::string& username, const std::string& password,
                      const std::string& ip);
    void logout(const std::string& token, const std::string& ip);
    std::vector<Resident> listResidents(const std::string& token, const std::string& ip);
    Resident addResident(const std::string& token, Resident resident, const std::string& ip);
    AccessEvent addEvent(const std::string& token, int residentId,
                       AccessEventType type, AccessMethod method, const std::string& ip);
    std::vector<AccessEvent> listEvents(const std::string& token, const std::string& ip);
    std::vector<AuditLog> listAudit(const std::string& token, const std::string& ip);
    void changeRole(const std::string& token, int id, UserRole role, const std::string& ip);
    void blockUser(const std::string& token, int id, const std::string& ip);
};
#endif

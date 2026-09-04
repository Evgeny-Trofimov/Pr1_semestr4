#ifndef MODELS_H
#define MODELS_H

#include <string>
#include <ctime>

using namespace std;

enum class UserRole {
    Administrator,
    Resident,
    Security
};

enum class ActionType {
    LOGIN,
    LOGOUT,
    VIEW_RESIDENTS,
    ADD_RESIDENT,
    ADD_ACCESS_EVENT,
    VIEW_AUDIT,
    CHANGE_ROLE,
    BLOCK_USER
};

enum class AccessEventType {
    ENTRY,
    EXIT
};

enum class AccessMethod {
    KEY,
    CARD,
    BIOMETRIC
};

struct SystemUser {
    int id;
    string username;
    string passwordHash;
    string fullName;
    UserRole role;
    bool isActive;
    time_t lastLogin;
};

struct Resident {
    int id;
    string fullName;
    string apartmentNumber;
    string phone;
    string email;
};

struct AccessEvent {
    int id;
    int residentId;
    AccessEventType eventType;
    AccessMethod method;
    time_t timestamp;
    int verifiedBy; // ID сотрудника охраны, если требуется
};

struct AuditLog {
    int id;
    int userId;
    ActionType actionType;
    string description;
    string ipAddress;
    time_t timestamp;
};

#endif

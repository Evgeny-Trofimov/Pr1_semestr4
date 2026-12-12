#include "business.h"
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/crypto.h>
#include <array>
#include <algorithm>

namespace {
constexpr int iterations = 200000;
std::string hex(const unsigned char* bytes, size_t count) {
    const char* digits = "0123456789abcdef";
    std::string result;
    for (size_t i = 0; i < count; ++i) {
        result += digits[bytes[i] >> 4]; result += digits[bytes[i] & 15];
    }
    return result;
}
std::string randomHex(size_t count) {
    std::vector<unsigned char> bytes(count);
    if (RAND_bytes(bytes.data(), static_cast<int>(count)) != 1)
        throw std::runtime_error("Random generator failure");
    return hex(bytes.data(), bytes.size());
}
std::string derive(const std::string& password, const std::string& salt) {
    std::array<unsigned char, 32> key{};
    if (PKCS5_PBKDF2_HMAC(password.data(), static_cast<int>(password.size()),
            reinterpret_cast<const unsigned char*>(salt.data()),
            static_cast<int>(salt.size()), iterations, EVP_sha256(),
            static_cast<int>(key.size()), key.data()) != 1)
        throw std::runtime_error("Password hashing failure");
    return hex(key.data(), key.size());
}
std::string hashPassword(const std::string& password) {
    auto salt = randomHex(16);
    return salt + "$" + derive(password, salt);
}
bool checkPassword(const std::string& password, const std::string& stored) {
    auto separator = stored.find('$');
    if (separator == std::string::npos) return false;
    auto actual = derive(password, stored.substr(0, separator));
    auto expected = stored.substr(separator + 1);
    return actual.size() == expected.size() &&
        CRYPTO_memcmp(actual.data(), expected.data(), actual.size()) == 0;
}
}
std::string roleName(UserRole r) {
    switch (r) {
        case UserRole::Administrator: return "Administrator";
        case UserRole::Resident: return "Resident";
        case UserRole::Security: return "Security";
    }
    throw ApiError(400, "Invalid role");
}
UserRole parseRole(const std::string& r) {
    if (r == "Administrator") return UserRole::Administrator;
    if (r == "Resident") return UserRole::Resident;
    if (r == "Security") return UserRole::Security;
    throw ApiError(400, "Invalid role");
}
std::string actionName(ActionType a) {
    switch (a) {
        case ActionType::LOGIN: return "LOGIN";
        case ActionType::LOGOUT: return "LOGOUT";
        case ActionType::VIEW_RESIDENTS: return "VIEW_RESIDENTS";
        case ActionType::ADD_RESIDENT: return "ADD_RESIDENT";
        case ActionType::ADD_ACCESS_EVENT: return "ADD_ACCESS_EVENT";
        case ActionType::VIEW_AUDIT: return "VIEW_AUDIT";
        case ActionType::CHANGE_ROLE: return "CHANGE_ROLE";
        case ActionType::BLOCK_USER: return "BLOCK_USER";
        case ActionType::VIEW_ACCESS_EVENTS: return "VIEW_ACCESS_EVENTS";
    }
    return "UNKNOWN";
}
std::string eventName(AccessEventType t) { return t == AccessEventType::ENTRY ? "ENTRY" : "EXIT"; }
std::string methodName(AccessMethod m) {
    switch (m) {
        case AccessMethod::KEY: return "KEY";
        case AccessMethod::CARD: return "CARD";
        case AccessMethod::BIOMETRIC: return "BIOMETRIC";
    }
    return "UNKNOWN";
}
BusinessLogic::BusinessLogic() {
    residents.add({0, "Иванов Иван", "12", "89000000001", "ivanov@example.test"});
    residents.add({0, "Петров Пётр", "25", "89000000002", "petrov@example.test"});
    users.add({1, "admin", hashPassword("admin123"), "Администратор",
               UserRole::Administrator, true, 0, 0});
    users.add({2, "security", hashPassword("guard123"), "Охранник",
               UserRole::Security, true, 0, 0});
    users.add({3, "resident", hashPassword("resident123"), "Иванов Иван",
               UserRole::Resident, true, 0, 1});
}
void BusinessLogic::log(int id, ActionType type, const std::string& d, const std::string& ip) {
    audit.add({0, id, type, d, ip, std::time(nullptr)});
}
void BusinessLogic::revoke(int id) {
    for (auto it = sessions.begin(); it != sessions.end();) {
        if (it->second.userId == id) it = sessions.erase(it); else ++it;
    }
}
SystemUser& BusinessLogic::requireUser(const std::string& token) {
    auto it = sessions.find(token);
    if (it == sessions.end()) throw ApiError(401, "Authentication required");
    if (it->second.expires <= std::time(nullptr)) {
        sessions.erase(it); throw ApiError(401, "Session expired");
    }
    auto* user = users.findById(it->second.userId);
    if (!user || !user->isActive) throw ApiError(401, "Account unavailable");
    return *user;
}
void BusinessLogic::requireAdmin(const SystemUser& u) {
    if (u.role != UserRole::Administrator) throw ApiError(403, "Administrator only");
}
LoginResult BusinessLogic::login(const std::string& name, const std::string& pass, const std::string& ip) {
    auto* u = users.findByUsername(name);
    if (!u || !u->isActive || !checkPassword(pass, u->passwordHash)) {
        // Не записываем пароль в аудит.
        log(u ? u->id : 0, ActionType::LOGIN, "Failed login", ip);
        throw ApiError(401, "Invalid login or password");
    }
    u->lastLogin = std::time(nullptr);
    auto token = randomHex(32);
    sessions[token] = {u->id, u->lastLogin + 3600};
    log(u->id, ActionType::LOGIN, "Successful login", ip);
    return {token, u->role};
}
void BusinessLogic::logout(const std::string& token, const std::string& ip) {
    auto id = requireUser(token).id;
    sessions.erase(token);
    log(id, ActionType::LOGOUT, "Logout", ip);
}
std::vector<Resident> BusinessLogic::listResidents(const std::string& s, const std::string& ip) {
    auto& u = requireUser(s);
    std::vector<Resident> result;
    for (const auto& r : residents.getAll())
        if (u.role != UserRole::Resident || r.id == u.residentId) result.push_back(r);
    log(u.id, ActionType::VIEW_RESIDENTS, "Viewed residents", ip);
    return result;
}
Resident BusinessLogic::addResident(const std::string& s, Resident r, const std::string& ip) {
    auto& u = requireUser(s); requireAdmin(u);
    if (r.fullName.empty() || r.apartmentNumber.empty())
        throw ApiError(400, "Name and apartment are required");
    r = residents.add(r);
    log(u.id, ActionType::ADD_RESIDENT, "Added resident " + std::to_string(r.id), ip);
    return r;
}
AccessEvent BusinessLogic::addEvent(const std::string& s, int id, AccessEventType t,
                                  AccessMethod m, const std::string& ip) {
    auto& u = requireUser(s);
    if (u.role == UserRole::Resident) throw ApiError(403, "Access denied");
    if (!residents.findById(id)) throw ApiError(404, "Resident not found");
    auto e = events.add({0,id,t,m,std::time(nullptr),u.id});
    log(u.id, ActionType::ADD_ACCESS_EVENT, "Added access event " + std::to_string(e.id), ip);
    return e;
}
std::vector<AccessEvent> BusinessLogic::listEvents(const std::string& s, const std::string& ip) {
    auto& u = requireUser(s);
    std::vector<AccessEvent> result;
    for (const auto& e : events.getAll())
        if (u.role != UserRole::Resident || e.residentId == u.residentId) result.push_back(e);
    log(u.id, ActionType::VIEW_ACCESS_EVENTS, "Viewed access events", ip);
    return result;
}
std::vector<AuditLog> BusinessLogic::listAudit(const std::string& s, const std::string& ip) {
    auto& u = requireUser(s); requireAdmin(u);
    log(u.id, ActionType::VIEW_AUDIT, "Viewed audit", ip);
    return audit.getAll();
}
void BusinessLogic::changeRole(const std::string& s, int id, UserRole role, const std::string& ip) {
    auto& u = requireUser(s); requireAdmin(u);
    if (u.id == id) throw ApiError(400, "Cannot change own role");
    auto* target = users.findById(id);
    if (!target) throw ApiError(404, "User not found");
    if (role == UserRole::Resident && target->residentId == 0)
        throw ApiError(400, "User has no linked resident");
    target->role = role;
    revoke(id);
    log(u.id, ActionType::CHANGE_ROLE, "Changed role of user " + std::to_string(id), ip);
}
void BusinessLogic::blockUser(const std::string& s, int id, const std::string& ip) {
    auto& u = requireUser(s); requireAdmin(u);
    if (u.id == id) throw ApiError(400, "Cannot block own account");
    auto* target = users.findById(id);
    if (!target) throw ApiError(404, "User not found");
    target->isActive = false;
    revoke(id);
    log(u.id, ActionType::BLOCK_USER, "Blocked user " + std::to_string(id), ip);
}

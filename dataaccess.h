#ifndef DATAACCESS_H
#define DATAACCESS_H
#include "models.h"
#include <vector>

class UserRepository {
    std::vector<SystemUser> rows;
public:
    SystemUser* findByUsername(const std::string& username);
    SystemUser* findById(int id);
    void add(SystemUser user);
};
class ResidentRepository {
    std::vector<Resident> rows;
public:
    const Resident* findById(int id) const;
    const std::vector<Resident>& getAll() const;
    Resident add(Resident resident);
};
class AccessEventRepository {
    std::vector<AccessEvent> rows;
public:
    AccessEvent add(AccessEvent event);
    const std::vector<AccessEvent>& getAll() const;
};
class AuditRepository {
    std::vector<AuditLog> rows;
public:
    void add(AuditLog record);
    const std::vector<AuditLog>& getAll() const;
};
#endif

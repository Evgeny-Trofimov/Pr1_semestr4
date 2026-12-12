#include "dataaccess.h"
#include <utility>
SystemUser* UserRepository::findByUsername(const std::string& name) {
    for (auto& row : rows) if (row.username == name) return &row;
    return nullptr;
}
SystemUser* UserRepository::findById(int id) {
    for (auto& row : rows) if (row.id == id) return &row;
    return nullptr;
}
void UserRepository::add(SystemUser user) {
    rows.push_back(std::move(user));
}
const Resident* ResidentRepository::findById(int id) const {
    for (const auto& row : rows) if (row.id == id) return &row;
    return nullptr;
}
const std::vector<Resident>& ResidentRepository::getAll() const { return rows; }
Resident ResidentRepository::add(Resident row) {
    row.id = static_cast<int>(rows.size()) + 1;
    rows.push_back(row); return row;
}
AccessEvent AccessEventRepository::add(AccessEvent row) {
    row.id = static_cast<int>(rows.size()) + 1;
    rows.push_back(row); return row;
}
const std::vector<AccessEvent>& AccessEventRepository::getAll() const { return rows; }
void AuditRepository::add(AuditLog row) {
    row.id = static_cast<int>(rows.size()) + 1;
    rows.push_back(std::move(row));
}
const std::vector<AuditLog>& AuditRepository::getAll() const { return rows; }

#ifndef DONATION_MGMT_DONOR_HPP
#define DONATION_MGMT_DONOR_HPP

#include <string>
#include <stdexcept>

namespace dms {

/// Strongly-typed donor classification. Mirrors the MySQL ENUM('Individual','Corporate').
enum class DonorType {
    Individual,
    Corporate
};

std::string donorTypeToString(DonorType type);
DonorType donorTypeFromString(const std::string& value);

/// Plain data model representing a row in the `donors` table.
/// Kept intentionally free of any DB/network logic (single responsibility) -
/// persistence lives in DatabaseManager.
class Donor {
public:
    Donor() = default;

    Donor(int id,
          std::string name,
          DonorType type,
          std::string contact,
          std::string registrationDate)
        : id_(id),
          name_(std::move(name)),
          type_(type),
          contact_(std::move(contact)),
          registrationDate_(std::move(registrationDate)) {
        validate();
    }

    // --- Accessors (const-correct, return by const-ref where non-trivial) ---
    int id() const noexcept { return id_; }
    const std::string& name() const noexcept { return name_; }
    DonorType type() const noexcept { return type_; }
    const std::string& contact() const noexcept { return contact_; }
    const std::string& registrationDate() const noexcept { return registrationDate_; }

    // --- Mutators ---
    void setId(int id) noexcept { id_ = id; }
    void setName(const std::string& name) {
        if (name.empty()) throw std::invalid_argument("Donor name cannot be empty.");
        name_ = name;
    }
    void setType(DonorType type) noexcept { type_ = type; }
    void setContact(const std::string& contact) {
        if (contact.empty()) throw std::invalid_argument("Donor contact cannot be empty.");
        contact_ = contact;
    }
    void setRegistrationDate(const std::string& date) { registrationDate_ = date; }

private:
    void validate() const {
        if (name_.empty()) throw std::invalid_argument("Donor name cannot be empty.");
        if (contact_.empty()) throw std::invalid_argument("Donor contact cannot be empty.");
    }

    int id_ = 0;
    std::string name_;
    DonorType type_ = DonorType::Individual;
    std::string contact_;
    std::string registrationDate_;  // ISO "YYYY-MM-DD"
};

} // namespace dms

#endif // DONATION_MGMT_DONOR_HPP

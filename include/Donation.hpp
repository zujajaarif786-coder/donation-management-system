#ifndef DONATION_MGMT_DONATION_HPP
#define DONATION_MGMT_DONATION_HPP

#include <string>
#include <stdexcept>

namespace dms {

/// Plain data model representing a row in the `donations` table
/// (joined with donor name / category name for reporting convenience).
class Donation {
public:
    Donation() = default;

    Donation(int id,
              int donorId,
              double amount,
              std::string date,
              std::string categoryName,
              std::string donorName = "",
              std::string donorType = "Individual")
        : id_(id),
          donorId_(donorId),
          amount_(amount),
          date_(std::move(date)),
          categoryName_(std::move(categoryName)),
          donorName_(std::move(donorName)),
          donorType_(std::move(donorType)) {
        validate();
    }

    int id() const noexcept { return id_; }
    int donorId() const noexcept { return donorId_; }
    double amount() const noexcept { return amount_; }
    const std::string& date() const noexcept { return date_; }
    const std::string& categoryName() const noexcept { return categoryName_; }
    const std::string& donorName() const noexcept { return donorName_; }
    const std::string& donorType() const noexcept { return donorType_; }

    void setId(int id) noexcept { id_ = id; }
    void setAmount(double amount) {
        if (amount <= 0.0) throw std::invalid_argument("Donation amount must be positive.");
        amount_ = amount;
    }

private:
    void validate() const {
        if (amount_ <= 0.0) throw std::invalid_argument("Donation amount must be positive.");
        if (donorId_ <= 0) throw std::invalid_argument("Donation must reference a valid donor id.");
        if (categoryName_.empty()) throw std::invalid_argument("Donation category cannot be empty.");
    }

    int id_ = 0;
    int donorId_ = 0;
    double amount_ = 0.0;
    std::string date_;            // ISO "YYYY-MM-DD"
    std::string categoryName_;
    std::string donorName_;       // denormalized, populated on read for reporting
    std::string donorType_;       // denormalized, populated on read for reporting
};

} // namespace dms

#endif // DONATION_MGMT_DONATION_HPP

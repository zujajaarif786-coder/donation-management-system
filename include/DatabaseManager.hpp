#ifndef DONATION_MGMT_DATABASE_MANAGER_HPP
#define DONATION_MGMT_DATABASE_MANAGER_HPP

#include <memory>
#include <string>
#include <vector>
#include <optional>
#include <stdexcept>

#include <cppconn/driver.h>
#include <cppconn/connection.h>
#include <cppconn/prepared_statement.h>
#include <cppconn/resultset.h>
#include <cppconn/exception.h>

#include "Donor.hpp"
#include "Donation.hpp"

namespace dms {

/// Thrown for any database-layer failure (connection, query, constraint).
/// Kept as a distinct type so callers can catch DB errors separately
/// from generic std::exception (e.g. validation errors thrown by Donor/Donation).
class DatabaseException : public std::runtime_error {
public:
    explicit DatabaseException(const std::string& message) : std::runtime_error(message) {}
};

struct DbConfig {
    std::string host = "tcp://127.0.0.1:3306";
    std::string user = "root";
    std::string password;
    std::string schema = "donation_management";
};

/// Encapsulates ALL MySQL Connector/C++ access. Every query is parameterized
/// via sql::PreparedStatement to eliminate SQL-injection risk. This is the
/// single seam the rest of the app talks to - no other file includes
/// <cppconn/...> headers directly (dependency inversion).
class DatabaseManager {
public:
    DatabaseManager() = default;
    ~DatabaseManager() { disconnect(); }

    // Non-copyable (owns a live network connection); movable if needed later.
    DatabaseManager(const DatabaseManager&) = delete;
    DatabaseManager& operator=(const DatabaseManager&) = delete;

    /// Establishes the connection. Throws DatabaseException on failure.
    void connect(const DbConfig& config);
    void disconnect() noexcept;
    bool isConnected() const noexcept { return connection_ != nullptr; }

    // ---------------- Donor CRUD ----------------
    int addDonor(const Donor& donor);
    bool updateDonor(const Donor& donor);
    bool deleteDonor(int donorId);
    std::optional<Donor> getDonorById(int donorId);
    std::vector<Donor> getAllDonors();

    // ---------------- Donation operations ----------------
    int addDonation(const Donation& donation, const std::string& categoryName);
    std::vector<Donation> getAllDonations();
    std::vector<Donation> getDonationsByDonor(int donorId);

    // ---------------- Categories ----------------
    std::vector<std::string> getAllCategoryNames();
    int getCategoryIdByName(const std::string& categoryName);

    /// Serializes the full donation report (joined with donor/category names)
    /// into a JSON array string, ready to hand to AnalyticsEngine -> Python.
    std::string exportDonationsAsJson();

private:
    void ensureConnected() const {
        if (!connection_) throw DatabaseException("Not connected to the database.");
    }

    std::unique_ptr<sql::Connection> connection_;
};

} // namespace dms

#endif // DONATION_MGMT_DATABASE_MANAGER_HPP

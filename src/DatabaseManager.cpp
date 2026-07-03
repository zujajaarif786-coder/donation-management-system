#include "DatabaseManager.hpp"

#include <sstream>
#include <iomanip>

namespace dms {

// ---------------------------------------------------------------------
// Connection lifecycle
// ---------------------------------------------------------------------
void DatabaseManager::connect(const DbConfig& config) {
    try {
        sql::Driver* driver = get_driver_instance();  // provided by mysqlcppconn
        connection_.reset(driver->connect(config.host, config.user, config.password));
        connection_->setSchema(config.schema);
        connection_->setAutoCommit(true);
    } catch (const sql::SQLException& e) {
        connection_.reset();
        throw DatabaseException(
            std::string("Failed to connect to MySQL: ") + e.what() +
            " (MySQL error code: " + std::to_string(e.getErrorCode()) + ")");
    }
}

void DatabaseManager::disconnect() noexcept {
    if (connection_) {
        try {
            connection_->close();
        } catch (...) {
            // Swallow - destructors / disconnects must not throw.
        }
        connection_.reset();
    }
}

// ---------------------------------------------------------------------
// Donor CRUD
// ---------------------------------------------------------------------
int DatabaseManager::addDonor(const Donor& donor) {
    ensureConnected();
    try {
        std::unique_ptr<sql::PreparedStatement> stmt(connection_->prepareStatement(
            "INSERT INTO donors (name, donor_type, contact, registration_date) "
            "VALUES (?, ?, ?, ?)"));
        stmt->setString(1, donor.name());
        stmt->setString(2, donorTypeToString(donor.type()));
        stmt->setString(3, donor.contact());
        stmt->setString(4, donor.registrationDate());
        stmt->executeUpdate();

        std::unique_ptr<sql::Statement> idStmt(connection_->createStatement());
        std::unique_ptr<sql::ResultSet> rs(idStmt->executeQuery("SELECT LAST_INSERT_ID() AS id"));
        if (rs->next()) {
            return rs->getInt("id");
        }
        throw DatabaseException("Insert succeeded but LAST_INSERT_ID() returned no row.");
    } catch (const sql::SQLException& e) {
        throw DatabaseException(std::string("addDonor failed: ") + e.what());
    }
}

bool DatabaseManager::updateDonor(const Donor& donor) {
    ensureConnected();
    try {
        std::unique_ptr<sql::PreparedStatement> stmt(connection_->prepareStatement(
            "UPDATE donors SET name = ?, donor_type = ?, contact = ?, registration_date = ? "
            "WHERE donor_id = ?"));
        stmt->setString(1, donor.name());
        stmt->setString(2, donorTypeToString(donor.type()));
        stmt->setString(3, donor.contact());
        stmt->setString(4, donor.registrationDate());
        stmt->setInt(5, donor.id());
        int affected = stmt->executeUpdate();
        return affected > 0;
    } catch (const sql::SQLException& e) {
        throw DatabaseException(std::string("updateDonor failed: ") + e.what());
    }
}

bool DatabaseManager::deleteDonor(int donorId) {
    ensureConnected();
    try {
        std::unique_ptr<sql::PreparedStatement> stmt(connection_->prepareStatement(
            "DELETE FROM donors WHERE donor_id = ?"));
        stmt->setInt(1, donorId);
        int affected = stmt->executeUpdate();
        return affected > 0;
    } catch (const sql::SQLException& e) {
        // Likely a FK constraint violation if donations still reference this donor.
        throw DatabaseException(std::string("deleteDonor failed: ") + e.what());
    }
}

std::optional<Donor> DatabaseManager::getDonorById(int donorId) {
    ensureConnected();
    try {
        std::unique_ptr<sql::PreparedStatement> stmt(connection_->prepareStatement(
            "SELECT donor_id, name, donor_type, contact, registration_date "
            "FROM donors WHERE donor_id = ?"));
        stmt->setInt(1, donorId);
        std::unique_ptr<sql::ResultSet> rs(stmt->executeQuery());
        if (rs->next()) {
            return Donor(
                rs->getInt("donor_id"),
                rs->getString("name"),
                donorTypeFromString(rs->getString("donor_type")),
                rs->getString("contact"),
                rs->getString("registration_date"));
        }
        return std::nullopt;
    } catch (const sql::SQLException& e) {
        throw DatabaseException(std::string("getDonorById failed: ") + e.what());
    }
}

std::vector<Donor> DatabaseManager::getAllDonors() {
    ensureConnected();
    std::vector<Donor> donors;
    try {
        std::unique_ptr<sql::Statement> stmt(connection_->createStatement());
        std::unique_ptr<sql::ResultSet> rs(stmt->executeQuery(
            "SELECT donor_id, name, donor_type, contact, registration_date "
            "FROM donors ORDER BY donor_id"));
        while (rs->next()) {
            donors.emplace_back(
                rs->getInt("donor_id"),
                rs->getString("name"),
                donorTypeFromString(rs->getString("donor_type")),
                rs->getString("contact"),
                rs->getString("registration_date"));
        }
    } catch (const sql::SQLException& e) {
        throw DatabaseException(std::string("getAllDonors failed: ") + e.what());
    }
    return donors;
}

// ---------------------------------------------------------------------
// Categories
// ---------------------------------------------------------------------
std::vector<std::string> DatabaseManager::getAllCategoryNames() {
    ensureConnected();
    std::vector<std::string> names;
    try {
        std::unique_ptr<sql::Statement> stmt(connection_->createStatement());
        std::unique_ptr<sql::ResultSet> rs(stmt->executeQuery(
            "SELECT category_name FROM fund_categories ORDER BY category_id"));
        while (rs->next()) {
            names.push_back(rs->getString("category_name"));
        }
    } catch (const sql::SQLException& e) {
        throw DatabaseException(std::string("getAllCategoryNames failed: ") + e.what());
    }
    return names;
}

int DatabaseManager::getCategoryIdByName(const std::string& categoryName) {
    ensureConnected();
    try {
        std::unique_ptr<sql::PreparedStatement> stmt(connection_->prepareStatement(
            "SELECT category_id FROM fund_categories WHERE category_name = ?"));
        stmt->setString(1, categoryName);
        std::unique_ptr<sql::ResultSet> rs(stmt->executeQuery());
        if (rs->next()) {
            return rs->getInt("category_id");
        }
        throw DatabaseException("Unknown fund category: '" + categoryName + "'");
    } catch (const sql::SQLException& e) {
        throw DatabaseException(std::string("getCategoryIdByName failed: ") + e.what());
    }
}

// ---------------------------------------------------------------------
// Donation operations
// ---------------------------------------------------------------------
int DatabaseManager::addDonation(const Donation& donation, const std::string& categoryName) {
    ensureConnected();
    try {
        int categoryId = getCategoryIdByName(categoryName);

        std::unique_ptr<sql::PreparedStatement> stmt(connection_->prepareStatement(
            "INSERT INTO donations (donor_id, amount, donation_date, category_id) "
            "VALUES (?, ?, ?, ?)"));
        stmt->setInt(1, donation.donorId());
        stmt->setDouble(2, donation.amount());
        stmt->setString(3, donation.date());
        stmt->setInt(4, categoryId);
        stmt->executeUpdate();

        std::unique_ptr<sql::Statement> idStmt(connection_->createStatement());
        std::unique_ptr<sql::ResultSet> rs(idStmt->executeQuery("SELECT LAST_INSERT_ID() AS id"));
        if (rs->next()) {
            return rs->getInt("id");
        }
        throw DatabaseException("Insert succeeded but LAST_INSERT_ID() returned no row.");
    } catch (const sql::SQLException& e) {
        throw DatabaseException(std::string("addDonation failed: ") + e.what());
    }
}

std::vector<Donation> DatabaseManager::getAllDonations() {
    ensureConnected();
    std::vector<Donation> donations;
    try {
        std::unique_ptr<sql::Statement> stmt(connection_->createStatement());
        std::unique_ptr<sql::ResultSet> rs(stmt->executeQuery(
            "SELECT donation_id, donor_id, donor_name, donor_type, amount, "
            "donation_date, category_name FROM v_donation_report ORDER BY donation_date"));
        while (rs->next()) {
            donations.emplace_back(
                rs->getInt("donation_id"),
                rs->getInt("donor_id"),
                rs->getDouble("amount"),
                rs->getString("donation_date"),
                rs->getString("category_name"),
                rs->getString("donor_name"),
                rs->getString("donor_type"));
        }
    } catch (const sql::SQLException& e) {
        throw DatabaseException(std::string("getAllDonations failed: ") + e.what());
    }
    return donations;
}

std::vector<Donation> DatabaseManager::getDonationsByDonor(int donorId) {
    ensureConnected();
    std::vector<Donation> donations;
    try {
        std::unique_ptr<sql::PreparedStatement> stmt(connection_->prepareStatement(
            "SELECT donation_id, donor_id, donor_name, donor_type, amount, "
            "donation_date, category_name FROM v_donation_report "
            "WHERE donor_id = ? ORDER BY donation_date"));
        stmt->setInt(1, donorId);
        std::unique_ptr<sql::ResultSet> rs(stmt->executeQuery());
        while (rs->next()) {
            donations.emplace_back(
                rs->getInt("donation_id"),
                rs->getInt("donor_id"),
                rs->getDouble("amount"),
                rs->getString("donation_date"),
                rs->getString("category_name"),
                rs->getString("donor_name"),
                rs->getString("donor_type"));
        }
    } catch (const sql::SQLException& e) {
        throw DatabaseException(std::string("getDonationsByDonor failed: ") + e.what());
    }
    return donations;
}

// ---------------------------------------------------------------------
// JSON export for the Python analytics boundary.
// A hand-rolled, dependency-free serializer is sufficient here because the
// shape is small and fully controlled by us (no need to pull in a JSON lib
// just for the C++ -> Python leg; nlohmann::json is still used for the
// return leg since that payload has richer/dynamic structure).
// ---------------------------------------------------------------------
namespace {
std::string jsonEscape(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (char c : in) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            default:   out += c;      break;
        }
    }
    return out;
}
} // namespace

std::string DatabaseManager::exportDonationsAsJson() {
    std::vector<Donation> donations = getAllDonations();

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    oss << '[';
    for (size_t i = 0; i < donations.size(); ++i) {
        const Donation& d = donations[i];
        oss << '{'
            << R"("donation_id":)" << d.id() << ','
            << R"("donor_id":)" << d.donorId() << ','
            << R"("donor_name":")" << jsonEscape(d.donorName()) << "\","
            << R"("donor_type":")" << jsonEscape(d.donorType()) << "\","
            << R"("amount":)" << d.amount() << ','
            << R"("donation_date":")" << jsonEscape(d.date()) << "\","
            << R"("category_name":")" << jsonEscape(d.categoryName()) << '"'
            << '}';
        if (i + 1 < donations.size()) oss << ',';
    }
    oss << ']';
    return oss.str();
}

} // namespace dms

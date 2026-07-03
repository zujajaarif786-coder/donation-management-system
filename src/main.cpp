// =============================================================================
// Donation Management System - CLI Entry Point
//
// Orchestrates:
//   - DatabaseManager  (MySQL Connector/C++, parameterized CRUD)
//   - AnalyticsEngine  (embedded CPython -> python/analytics.py)
//
// Design note: main.cpp only knows about the two engine classes' public
// interfaces. It never touches <cppconn/...> or <Python.h> directly - that
// isolation is what makes each module independently testable/replaceable.
// =============================================================================

#include <iostream>
#include <iomanip>
#include <limits>
#include <string>

#include <nlohmann/json.hpp>

#include "Donor.hpp"
#include "Donation.hpp"
#include "DatabaseManager.hpp"
#include "AnalyticsEngine.hpp"

using json = nlohmann::json;
using namespace dms;

namespace {

// ---------------------------------------------------------------------
// Small console I/O helpers (kept free-functions - no state, easy to test)
// ---------------------------------------------------------------------
void printHeader(const std::string& title) {
    std::cout << "\n" << std::string(60, '=') << "\n"
              << title << "\n"
              << std::string(60, '=') << "\n";
}

int readInt(const std::string& prompt) {
    while (true) {
        std::cout << prompt;
        int value;
        if (std::cin >> value) {
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            return value;
        }
        std::cin.clear();
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        std::cout << "  Invalid input - please enter a whole number.\n";
    }
}

double readDouble(const std::string& prompt) {
    while (true) {
        std::cout << prompt;
        double value;
        if (std::cin >> value && value > 0) {
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            return value;
        }
        std::cin.clear();
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        std::cout << "  Invalid input - please enter a positive number.\n";
    }
}

std::string readLine(const std::string& prompt) {
    std::cout << prompt;
    std::string line;
    std::getline(std::cin, line);
    return line;
}

DonorType readDonorType() {
    while (true) {
        std::string choice = readLine("  Donor type [1=Individual, 2=Corporate]: ");
        if (choice == "1") return DonorType::Individual;
        if (choice == "2") return DonorType::Corporate;
        std::cout << "  Invalid choice.\n";
    }
}

// ---------------------------------------------------------------------
// Feature: Donor CRUD
// ---------------------------------------------------------------------
void handleAddDonor(DatabaseManager& db) {
    printHeader("Add New Donor");
    try {
        std::string name = readLine("  Name: ");
        DonorType type = readDonorType();
        std::string contact = readLine("  Contact (email/phone): ");
        std::string regDate = readLine("  Registration date (YYYY-MM-DD): ");

        Donor donor(0, name, type, contact, regDate);  // validated in constructor
        int newId = db.addDonor(donor);
        std::cout << "  Donor added successfully with ID: " << newId << "\n";
    } catch (const std::invalid_argument& e) {
        std::cerr << "  Validation error: " << e.what() << "\n";
    } catch (const DatabaseException& e) {
        std::cerr << "  Database error: " << e.what() << "\n";
    }
}

void handleListDonors(DatabaseManager& db) {
    printHeader("All Donors");
    try {
        auto donors = db.getAllDonors();
        if (donors.empty()) {
            std::cout << "  No donors found.\n";
            return;
        }
        std::cout << std::left
                   << std::setw(6)  << "ID"
                   << std::setw(25) << "Name"
                   << std::setw(14) << "Type"
                   << std::setw(28) << "Contact"
                   << "Registered\n";
        std::cout << std::string(85, '-') << "\n";
        for (const auto& d : donors) {
            std::cout << std::left
                       << std::setw(6)  << d.id()
                       << std::setw(25) << d.name()
                       << std::setw(14) << donorTypeToString(d.type())
                       << std::setw(28) << d.contact()
                       << d.registrationDate() << "\n";
        }
    } catch (const DatabaseException& e) {
        std::cerr << "  Database error: " << e.what() << "\n";
    }
}

void handleUpdateDonor(DatabaseManager& db) {
    printHeader("Update Donor");
    try {
        int id = readInt("  Donor ID to update: ");
        auto existing = db.getDonorById(id);
        if (!existing) {
            std::cout << "  No donor found with ID " << id << ".\n";
            return;
        }
        std::cout << "  Leave blank to keep current value.\n";
        std::string name = readLine("  Name [" + existing->name() + "]: ");
        std::string contact = readLine("  Contact [" + existing->contact() + "]: ");
        std::string regDate = readLine("  Registration date [" + existing->registrationDate() + "]: ");

        Donor updated(
            id,
            name.empty() ? existing->name() : name,
            existing->type(),
            contact.empty() ? existing->contact() : contact,
            regDate.empty() ? existing->registrationDate() : regDate);

        bool ok = db.updateDonor(updated);
        std::cout << (ok ? "  Donor updated successfully.\n" : "  Update did not affect any row.\n");
    } catch (const std::invalid_argument& e) {
        std::cerr << "  Validation error: " << e.what() << "\n";
    } catch (const DatabaseException& e) {
        std::cerr << "  Database error: " << e.what() << "\n";
    }
}

void handleDeleteDonor(DatabaseManager& db) {
    printHeader("Delete Donor");
    try {
        int id = readInt("  Donor ID to delete: ");
        bool ok = db.deleteDonor(id);
        std::cout << (ok ? "  Donor deleted successfully.\n" : "  No donor found with that ID.\n");
    } catch (const DatabaseException& e) {
        std::cerr << "  Database error (donor may have existing donations): " << e.what() << "\n";
    }
}

// ---------------------------------------------------------------------
// Feature: Donation recording / reporting
// ---------------------------------------------------------------------
void handleAddDonation(DatabaseManager& db) {
    printHeader("Record New Donation");
    try {
        int donorId = readInt("  Donor ID: ");
        if (!db.getDonorById(donorId)) {
            std::cout << "  No donor found with ID " << donorId << ". Aborting.\n";
            return;
        }

        double amount = readDouble("  Amount: ");
        std::string date = readLine("  Donation date (YYYY-MM-DD): ");

        auto categories = db.getAllCategoryNames();
        std::cout << "  Fund categories:\n";
        for (size_t i = 0; i < categories.size(); ++i) {
            std::cout << "    " << (i + 1) << ". " << categories[i] << "\n";
        }
        int choice = readInt("  Select category number: ");
        if (choice < 1 || static_cast<size_t>(choice) > categories.size()) {
            std::cout << "  Invalid category selection. Aborting.\n";
            return;
        }
        std::string categoryName = categories[choice - 1];

        Donation donation(0, donorId, amount, date, categoryName);  // validated in constructor
        int newId = db.addDonation(donation, categoryName);
        std::cout << "  Donation recorded successfully with ID: " << newId << "\n";
    } catch (const std::invalid_argument& e) {
        std::cerr << "  Validation error: " << e.what() << "\n";
    } catch (const DatabaseException& e) {
        std::cerr << "  Database error: " << e.what() << "\n";
    }
}

void handleListDonations(DatabaseManager& db) {
    printHeader("Contribution Report - All Donations");
    try {
        auto donations = db.getAllDonations();
        if (donations.empty()) {
            std::cout << "  No donations found.\n";
            return;
        }
        std::cout << std::left
                   << std::setw(6)  << "ID"
                   << std::setw(22) << "Donor"
                   << std::setw(14) << "Amount"
                   << std::setw(14) << "Date"
                   << "Category\n";
        std::cout << std::string(80, '-') << "\n";

        double total = 0.0;
        for (const auto& d : donations) {
            std::cout << std::left
                       << std::setw(6)  << d.id()
                       << std::setw(22) << d.donorName()
                       << std::setw(14) << std::fixed << std::setprecision(2) << d.amount()
                       << std::setw(14) << d.date()
                       << d.categoryName() << "\n";
            total += d.amount();
        }
        std::cout << std::string(80, '-') << "\n";
        std::cout << "  TOTAL: " << std::fixed << std::setprecision(2) << total << "\n";
    } catch (const DatabaseException& e) {
        std::cerr << "  Database error: " << e.what() << "\n";
    }
}

// ---------------------------------------------------------------------
// Feature: Python-powered analytics
// ---------------------------------------------------------------------
void handleRunAnalytics(DatabaseManager& db, AnalyticsEngine& engine) {
    printHeader("Data Analysis (Python Engine)");
    try {
        std::string donationsJson = db.exportDonationsAsJson();
        std::string resultJson = engine.analyzeDonationsJson(donationsJson);

        json result = json::parse(resultJson);
        if (result.contains("error")) {
            std::cerr << "  Analytics error: " << result["error"].get<std::string>() << "\n";
            return;
        }

        std::cout << "  Total Donations   : " << std::fixed << std::setprecision(2)
                   << result["total_donations"].get<double>() << "\n";
        std::cout << "  Donation Count    : " << result["donation_count"].get<int>() << "\n";
        std::cout << "  Average Donation  : " << result["average_donation"].get<double>() << "\n";

        std::cout << "\n  Top Donor Segments:\n";
        for (const auto& seg : result["top_donor_segments"]) {
            std::cout << "    " << seg[0].get<std::string>() << ": " << seg[1].get<double>() << "\n";
        }

        std::cout << "\n  Top Donors:\n";
        for (const auto& donor : result["top_donors"]) {
            std::cout << "    " << donor[0].get<std::string>() << ": " << donor[1].get<double>() << "\n";
        }

        std::cout << "\n  Monthly Trend (month, total, growth %):\n";
        for (const auto& row : result["monthly_trend"]) {
            std::cout << "    " << row[0].get<std::string>() << "  "
                       << row[1].get<double>() << "  (" << row[2].get<double>() << "%)\n";
        }

        std::cout << "\n  Text report saved to : " << result["report_text_path"].get<std::string>() << "\n";
        std::string chartPath = result.value("report_chart_path", "");
        if (!chartPath.empty()) {
            std::cout << "  Chart report saved to: " << chartPath << "\n";
        } else {
            std::cout << "  Chart report skipped (matplotlib unavailable).\n";
        }
    } catch (const AnalyticsException& e) {
        std::cerr << "  Analytics engine error: " << e.what() << "\n";
    } catch (const DatabaseException& e) {
        std::cerr << "  Database error while exporting data: " << e.what() << "\n";
    } catch (const json::exception& e) {
        std::cerr << "  Failed to parse analytics result JSON: " << e.what() << "\n";
    }
}

void printMenu() {
    std::cout << "\n" << std::string(60, '=') << "\n"
              << "        DONATION MANAGEMENT SYSTEM\n"
              << std::string(60, '=') << "\n"
              << " 1. Add Donor\n"
              << " 2. List Donors\n"
              << " 3. Update Donor\n"
              << " 4. Delete Donor\n"
              << " 5. Record Donation\n"
              << " 6. List All Donations (Contribution Report)\n"
              << " 7. Run Data Analysis (Python)\n"
              << " 0. Exit\n"
              << std::string(60, '-') << "\n";
}

} // namespace

int main(int argc, char** argv) {
    DbConfig config;
    config.host = "tcp://127.0.0.1:3306";
    config.user = "root";
    config.password = "";  // NOTE: for a real project, read this from an env var, not source code.
    config.schema = "donation_management";

    // Allow overriding the Python module directory via CLI arg for flexible deployment.
    std::string pythonModuleDir = (argc > 1) ? argv[1] : "../python";

    DatabaseManager db;
    try {
        db.connect(config);
        std::cout << "Connected to MySQL database '" << config.schema << "'.\n";
    } catch (const DatabaseException& e) {
        std::cerr << "FATAL: Could not connect to the database.\n  " << e.what() << "\n"
                   << "  -> Check that MySQL is running and schema.sql has been applied.\n";
        return 1;
    }

    std::unique_ptr<AnalyticsEngine> analytics;
    try {
        analytics = std::make_unique<AnalyticsEngine>(pythonModuleDir);
        std::cout << "Python analytics engine initialized (module dir: " << pythonModuleDir << ").\n";
    } catch (const AnalyticsException& e) {
        std::cerr << "WARNING: Python analytics engine failed to initialize.\n  " << e.what() << "\n"
                   << "  -> The system will still run; option 7 will be unavailable.\n";
    }

    bool running = true;
    while (running) {
        printMenu();
        int choice = readInt("Select an option: ");

        switch (choice) {
            case 1: handleAddDonor(db); break;
            case 2: handleListDonors(db); break;
            case 3: handleUpdateDonor(db); break;
            case 4: handleDeleteDonor(db); break;
            case 5: handleAddDonation(db); break;
            case 6: handleListDonations(db); break;
            case 7:
                if (analytics) {
                    handleRunAnalytics(db, *analytics);
                } else {
                    std::cout << "  Analytics engine is unavailable (see startup warning).\n";
                }
                break;
            case 0:
                running = false;
                break;
            default:
                std::cout << "  Invalid option.\n";
        }
    }

    std::cout << "Shutting down. Goodbye.\n";
    return 0;
}

# Donation Management System

A C++17 command-line application that manages donor records and donations against a MySQL database, with an embedded Python analytics engine that turns raw donation data into reports and charts.

Built to practice full-stack systems thinking beyond a single language: persistent storage, a safe data-access layer, and a cross-language boundary between C++ and Python.

![C++17](https://img.shields.io/badge/C%2B%2B-17-blue) ![Python](https://img.shields.io/badge/Python-3.9%2B-yellow) ![MySQL](https://img.shields.io/badge/MySQL-8.0%2B-orange) ![CMake](https://img.shields.io/badge/CMake-%E2%89%A53.16-064F8C)

---

## Why this project

Most student CRUD apps stop at "connect to a database, do CRUD." This one adds two things I wanted to actually understand:

- **A real data-access boundary.** Every query goes through parameterized prepared statements in a dedicated `DatabaseManager` class — no string-concatenated SQL anywhere, so the app is safe from SQL injection by construction, not by convention.
- **A cross-language analytics pipeline.** Rather than reimplementing statistics and charting in C++, the app embeds a live Python interpreter (via `Python.h` / CPython's C API) and hands data across the boundary as JSON. `main.cpp` never touches Python directly — it only calls `AnalyticsEngine`, which encapsulates the embedding entirely.

## What it does

A menu-driven CLI for a nonprofit-style donation workflow:

- Add / list / update / delete donor records (individual or corporate)
- Record donations against a donor and a fund category
- Generate a full contribution report across all donations
- Run a one-command data analysis: exports donations as JSON → hands them to `analytics.py` → gets back totals, averages, per-category breakdowns, and a trend chart

```
 1. Add Donor
 2. List Donors
 3. Update Donor
 4. Delete Donor
 5. Record Donation
 6. List All Donations (Contribution Report)
 7. Run Data Analysis (Python)
 0. Exit
```

Running option 7 writes:
- `reports/donation_report.txt` — text summary (totals, averages, per-category, per-donor-type breakdown)
- `reports/donation_report.png` — a matplotlib chart of donation trends + category split (skipped gracefully if matplotlib isn't installed — the app doesn't crash, it just reports text-only)

<!-- 📸 Add 2–3 screenshots here once you have them: the CLI menu, a sample donation_report.png, and the output of option 6. This is the single highest-impact addition you can make to this README. -->

## Architecture

```
main.cpp ──> DatabaseManager ──(mysqlcppconn, prepared statements)──> MySQL
    │
    └──────> AnalyticsEngine  ──(Python.h, CPython embedding)────────> python/analytics.py
                                                                          │
                                                                          └──> reports/*.txt, *.png
```

`main.cpp` only knows the public interfaces of `DatabaseManager` and `AnalyticsEngine` — it never includes `<cppconn/...>` or `<Python.h>` directly. That isolation means either dependency (swap MySQL for PostgreSQL, or Python for another scripting runtime) could be replaced without touching business logic or the CLI.

## Tech stack

| Layer | Technology |
|---|---|
| Core application | C++17 |
| Database | MySQL 8.0+, accessed via MySQL Connector/C++ (prepared statements only) |
| Analytics | Python 3.9+, embedded via the CPython C API (`Python.h`) |
| Data interchange | JSON (`nlohmann/json` on the C++ side, `json` stdlib on the Python side) |
| Charting | matplotlib (optional — degrades to text-only report if absent) |
| Build system | CMake ≥ 3.16 |

## Skills this project demonstrates

- Relational schema design (constraints, indexes, a reporting view) — see `schema.sql`
- Safe database access patterns (parameterized queries, RAII connection handling)
- Cross-language interoperability (embedding CPython inside a C++ application)
- Defensive input validation and custom exception types (`DatabaseException`, `AnalyticsException`)
- Cross-platform build configuration (CMake + manual g++/MSVC instructions for Linux, macOS, Windows)

---

## Getting started

### Prerequisites

| Dependency | Purpose |
|---|---|
| C++17 compiler | GCC ≥ 9, Clang ≥ 10, or MSVC ≥ 19.20 |
| CMake ≥ 3.16 | build system (optional but recommended) |
| MySQL Server 8.0+ | database — run `schema.sql` once |
| MySQL Connector/C++ (`mysqlcppconn`) | DB access from C++ |
| Python 3.9+ with dev headers | embedded analytics — `Python.h` must be available |
| `matplotlib` (Python) | chart generation — optional |
| `nlohmann/json` (header-only) | JSON parsing in `main.cpp` |

**Ubuntu / Debian**
```bash
sudo apt update
sudo apt install -y build-essential cmake libmysqlcppconn-dev python3-dev python3-pip nlohmann-json3-dev
pip3 install matplotlib
```

**macOS (Homebrew)**
```bash
brew install cmake mysql-connector-c++ python nlohmann-json
pip3 install matplotlib
```

**Windows (vcpkg)**
```powershell
vcpkg install mysql-connector-cpp:x64-windows python3:x64-windows nlohmann-json:x64-windows
```

### Database setup

```bash
mysql -u root -p < schema.sql
```
This creates the `donation_management` schema, all tables/constraints, the `v_donation_report` view, and a small seed dataset.

> ⚠️ `src/main.cpp` connects with a placeholder `root` user and empty password for local demo purposes only (see the `DbConfig config` block). For anything beyond a local demo, read credentials from an environment variable instead of source code.

### Build (CMake — recommended)

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
./build/donation_management_system ./python
```

### Build manually (no CMake, Linux)

```bash
g++ -std=c++17 -O2 -Wall -Wextra \
    -Iinclude -I/usr/include/mysql-cppconn -I/usr/include/nlohmann \
    $(python3-config --includes) \
    src/main.cpp src/Donor.cpp src/DatabaseManager.cpp src/AnalyticsEngine.cpp \
    -o donation_management_system \
    -lmysqlcppconn $(python3-config --ldflags --embed)
```

Full macOS / Windows manual build commands are in [`docs/build.md`](docs/build.md).

### Testing the analytics module standalone

```bash
cd python
python3 analytics.py sample_donations.json
```
Any JSON array matching the shape in `analyze_donations_json`'s docstring works — useful for iterating on analysis logic without rebuilding the C++ layer.

---

## Error handling

- **DB connection failure** → `DatabaseManager::connect` throws `DatabaseException`; caught at startup with a clear message instead of crashing downstream.
- **Missing Python environment** → `AnalyticsEngine`'s constructor throws `AnalyticsException` if `Py_Initialize()` fails; the app still runs with analysis (option 7) disabled rather than aborting entirely.
- **Invalid input** → `Donor` / `Donation` constructors validate inputs and throw `std::invalid_argument`, caught at the CLI boundary.
- **SQL injection** → every query uses `sql::PreparedStatement` with bound parameters — no string concatenation into SQL anywhere in the codebase.

## Possible next steps

- [ ] Add unit tests for `DatabaseManager` and `AnalyticsEngine` (currently exercised manually via the CLI)
- [ ] Move DB credentials to environment variables by default
- [ ] Add a minimal REST API layer (e.g. via `httplib` or `Crow`) on top of the existing service classes

## License

MIT — see [LICENSE](LICENSE).

---

Built by [Zujaja Arif](https://www.linkedin.com/in/zujaja-arif) — Software Engineering student specializing in Generative AI & Prompt Engineering.

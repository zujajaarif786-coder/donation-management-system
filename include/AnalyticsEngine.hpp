#ifndef DONATION_MGMT_ANALYTICS_ENGINE_HPP
#define DONATION_MGMT_ANALYTICS_ENGINE_HPP

#include <string>
#include <stdexcept>

// Python.h must be included before any standard headers that might redefine
// its macros (a well-known CPython embedding gotcha). Since this header is
// meant to be included early by main.cpp, we keep the include local to the
// .cpp file instead and only forward-declare here to avoid leaking Python.h
// into every translation unit that includes AnalyticsEngine.hpp.
struct _object;
typedef _object PyObject;

namespace dms {

/// Thrown when the embedded Python interpreter fails to initialize,
/// the analytics module can't be found, or the analysis call raises.
class AnalyticsException : public std::runtime_error {
public:
    explicit AnalyticsException(const std::string& message) : std::runtime_error(message) {}
};

/// Wraps the CPython embedding API (Python.h) to call into python/analytics.py.
///
/// Lifecycle: construct once (initializes the interpreter), call
/// analyzeDonationsJson() as many times as needed, and let the destructor
/// tear the interpreter down. Only one AnalyticsEngine should exist at a
/// time within the process (CPython's global interpreter state is a
/// process-wide singleton).
class AnalyticsEngine {
public:
    /// pythonModuleDir: the directory containing analytics.py, added to sys.path.
    explicit AnalyticsEngine(const std::string& pythonModuleDir);
    ~AnalyticsEngine();

    AnalyticsEngine(const AnalyticsEngine&) = delete;
    AnalyticsEngine& operator=(const AnalyticsEngine&) = delete;

    /// Sends a JSON array of donation records to analytics.analyze_donations_json
    /// and returns the raw JSON string result (caller / DatabaseManager-agnostic).
    /// Throws AnalyticsException on any Python-side error.
    std::string analyzeDonationsJson(const std::string& donationsJson);

private:
    PyObject* analyticsModule_ = nullptr;
    PyObject* analyzeFunction_ = nullptr;
    bool interpreterOwned_ = false;

    void raiseIfPythonError(const std::string& context) const;
};

} // namespace dms

#endif // DONATION_MGMT_ANALYTICS_ENGINE_HPP

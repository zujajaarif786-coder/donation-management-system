// Python.h must be the FIRST include in this translation unit: it defines
// preprocessor macros (e.g. around ssize_t / _POSIX_C_SOURCE) that must win
// against whatever the standard library headers would set up otherwise.
#include <Python.h>

#include "AnalyticsEngine.hpp"

namespace dms {

AnalyticsEngine::AnalyticsEngine(const std::string& pythonModuleDir) {
    if (!Py_IsInitialized()) {
        Py_Initialize();
        interpreterOwned_ = true;
    }
    if (!Py_IsInitialized()) {
        throw AnalyticsException("Failed to initialize the embedded Python interpreter. "
                                  "Verify that a Python 3 runtime and Python.h are installed.");
    }

    // Extend sys.path so `import analytics` resolves to python/analytics.py.
    PyObject* sysPath = PySys_GetObject("path");  // borrowed reference
    PyObject* dirObj = PyUnicode_FromString(pythonModuleDir.c_str());
    if (!dirObj || !sysPath || PyList_Append(sysPath, dirObj) != 0) {
        Py_XDECREF(dirObj);
        raiseIfPythonError("extending sys.path with the analytics module directory");
    }
    Py_XDECREF(dirObj);

    analyticsModule_ = PyImport_ImportModule("analytics");
    if (!analyticsModule_) {
        raiseIfPythonError(
            "importing 'analytics' module - check that analytics.py exists in: " + pythonModuleDir);
    }

    analyzeFunction_ = PyObject_GetAttrString(analyticsModule_, "analyze_donations_json");
    if (!analyzeFunction_ || !PyCallable_Check(analyzeFunction_)) {
        raiseIfPythonError("locating callable 'analyze_donations_json' in analytics.py");
    }
}

AnalyticsEngine::~AnalyticsEngine() {
    Py_XDECREF(analyzeFunction_);
    Py_XDECREF(analyticsModule_);
    if (interpreterOwned_ && Py_IsInitialized()) {
        Py_Finalize();
    }
}

void AnalyticsEngine::raiseIfPythonError(const std::string& context) const {
    if (!PyErr_Occurred()) return;

    PyObject *type = nullptr, *value = nullptr, *traceback = nullptr;
    PyErr_Fetch(&type, &value, &traceback);
    PyErr_NormalizeException(&type, &value, &traceback);

    std::string message = "Python error while " + context + ": ";
    if (value) {
        PyObject* strRepr = PyObject_Str(value);
        if (strRepr) {
            const char* utf8 = PyUnicode_AsUTF8(strRepr);
            message += utf8 ? utf8 : "<unrepresentable Python error>";
            Py_DECREF(strRepr);
        }
    } else {
        message += "<no error value available>";
    }

    Py_XDECREF(type);
    Py_XDECREF(value);
    Py_XDECREF(traceback);
    PyErr_Clear();

    throw AnalyticsException(message);
}

std::string AnalyticsEngine::analyzeDonationsJson(const std::string& donationsJson) {
    if (!analyzeFunction_) {
        throw AnalyticsException("AnalyticsEngine was not initialized correctly "
                                  "(analyze_donations_json is unavailable).");
    }

    PyObject* args = PyTuple_New(1);
    PyObject* jsonArg = PyUnicode_FromString(donationsJson.c_str());
    if (!args || !jsonArg) {
        Py_XDECREF(args);
        Py_XDECREF(jsonArg);
        raiseIfPythonError("building arguments for analyze_donations_json");
    }
    // PyTuple_SetItem steals the reference to jsonArg on success.
    PyTuple_SetItem(args, 0, jsonArg);

    PyObject* resultObj = PyObject_CallObject(analyzeFunction_, args);
    Py_DECREF(args);

    if (!resultObj) {
        raiseIfPythonError("calling analyze_donations_json");
    }

    if (!PyUnicode_Check(resultObj)) {
        Py_DECREF(resultObj);
        throw AnalyticsException("analyze_donations_json did not return a string as expected.");
    }

    const char* utf8Result = PyUnicode_AsUTF8(resultObj);
    std::string result = utf8Result ? utf8Result : "";
    Py_DECREF(resultObj);

    if (result.empty()) {
        throw AnalyticsException("analyze_donations_json returned an empty result.");
    }

    return result;
}

} // namespace dms

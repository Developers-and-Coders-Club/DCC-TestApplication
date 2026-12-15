#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/functional.h>
#include <pybind11/detail/exception_translation.h>
#include <sstream>
#include "parser.h"
#include "network.h"
#include "crypto.h"
#include "collator.h"

namespace py = pybind11;
using namespace dcc;

// --- Exception translation ---
struct ParseErrorTranslator {
    static void translate(const ParseError& e) {
        PyErr_SetString(PyExc_ValueError, e.what());
    }
};

struct RuntimeErrorTranslator {
    static void translate(const std::runtime_error& e) {
        PyErr_SetString(PyExc_RuntimeError, e.what());
    }
};

// --- Helper for __repr__ ---
template <typename T>
std::string repr_string(const T& obj, const std::string& class_name) {
    std::ostringstream oss;
    oss << "<" << class_name << " at 0x" << reinterpret_cast<uintptr_t>(&obj) << ">";
    return oss.str();
}

std::string option_repr(const Option& o) {
    std::ostringstream oss;
    oss << "Option(id='" << o.id << "', text='" << o.text << "')";
    return oss.str();
}

std::string question_repr(const Question& q) {
    std::ostringstream oss;
    oss << "Question(id='" << q.id << "', type='" << q.type << "', prompt='" 
        << (q.prompt.size() > 40 ? q.prompt.substr(0, 40) + "..." : q.prompt) 
        << "', points=" << q.points << ")";
    return oss.str();
}

std::string section_repr(const Section& s) {
    std::ostringstream oss;
    oss << "Section(name='" << s.name << "', questions=" << s.questions.size() << ")";
    return oss.str();
}

std::string testpaper_repr(const TestPaper& p) {
    std::ostringstream oss;
    size_t total_q = 0;
    for (const auto& sec : p.sections) total_q += sec.questions.size();
    oss << "TestPaper(title='" << p.title << "', sections=" << p.sections.size() 
        << ", total_questions=" << total_q << ", duration=" << p.duration_minutes << "min";
    if (!p.available_from.empty()) {
        oss << ", available_from='" << p.available_from << "'";
    }
    oss << ")";
    return oss.str();
}

std::string encryptedblob_repr(const EncryptedBlob& b) {
    std::ostringstream oss;
    oss << "EncryptedBlob(ciphertext=" << b.ciphertext.size() << "B, iv=" << b.iv.size() 
        << "B, tag=" << b.tag.size() << "B, salt=" << b.salt.size() << "B)";
    return oss.str();
}

std::string networkmonitor_repr(const NetworkMonitor& n) {
    std::ostringstream oss;
    oss << "NetworkMonitor(is_online=" << (n.isOnline() ? "True" : "False") << ")";
    return oss.str();
}

// --- Option equality ---
bool option_eq(const Option& a, const Option& b) {
    return a.id == b.id && a.text == b.text;
}

// --- Question equality ---
bool question_eq(const Question& a, const Question& b) {
    if (a.id != b.id || a.type != b.type || a.prompt != b.prompt 
        || a.answer_key != b.answer_key || a.points != b.points 
        || a.options.size() != b.options.size()) {
        return false;
    }
    for (size_t i = 0; i < a.options.size(); ++i) {
        if (!option_eq(a.options[i], b.options[i])) return false;
    }
    return true;
}

// --- Section equality ---
bool section_eq(const Section& a, const Section& b) {
    if (a.name != b.name || a.questions.size() != b.questions.size()) {
        return false;
    }
    for (size_t i = 0; i < a.questions.size(); ++i) {
        if (!question_eq(a.questions[i], b.questions[i])) return false;
    }
    return true;
}

// --- TestPaper equality ---
bool testpaper_eq(const TestPaper& a, const TestPaper& b) {
    if (a.title != b.title || a.description != b.description 
        || a.duration_minutes != b.duration_minutes 
        || a.available_from != b.available_from
        || a.sections.size() != b.sections.size()) {
        return false;
    }
    for (size_t i = 0; i < a.sections.size(); ++i) {
        if (!section_eq(a.sections[i], b.sections[i])) return false;
    }
    return true;
}

// --- EncryptedBlob equality ---
bool encryptedblob_eq(const EncryptedBlob& a, const EncryptedBlob& b) {
    return a.ciphertext == b.ciphertext && a.iv == b.iv 
        && a.tag == b.tag && a.salt == b.salt;
}

// --- NetworkMonitor context manager ---
class NetworkMonitorContext {
public:
    explicit NetworkMonitorContext(NetworkMonitor* monitor, int interval_ms = 2000)
        : monitor_(monitor), interval_ms_(interval_ms) {}
    
    NetworkMonitorContext(const NetworkMonitorContext&) = delete;
    NetworkMonitorContext& operator=(const NetworkMonitorContext&) = delete;
    
    NetworkMonitorContext(NetworkMonitorContext&& other) noexcept
        : monitor_(other.monitor_), interval_ms_(other.interval_ms_) {
        other.monitor_ = nullptr;
    }
    
    ~NetworkMonitorContext() {
        if (monitor_) {
            monitor_->stop();
        }
    }
    
    NetworkMonitor* operator->() { return monitor_; }
    NetworkMonitor& operator*() { return *monitor_; }
    
    NetworkMonitor* get() { return monitor_; }
    
    void start() {
        if (monitor_) monitor_->start(interval_ms_);
    }
    
    void stop() {
        if (monitor_) monitor_->stop();
    }
    
private:
    NetworkMonitor* monitor_;
    int interval_ms_;
};

// Custom deleter for Python-managed NetworkMonitor instances.
// Lifecycle requirement: Callers must explicitly stop active NetworkMonitor
// instances (via stop() or a `with` context manager) before Python interpreter
// finalization. Destroying an active monitor during interpreter shutdown is not
// safe because cleaning up or invoking a Python callback requires the GIL.
struct NetworkMonitorDeleter {
    void operator()(NetworkMonitor* monitor) const {
        if (!monitor) {
            return;
        }
        bool release_gil = false;
        if (Py_IsInitialized()) {
#if PY_VERSION_HEX >= 0x030D0000
            const bool finalizing = Py_IsFinalizing() != 0;
#else
            const bool finalizing = _Py_IsFinalizing() != 0;
#endif
            release_gil = !finalizing && (PyGILState_Check() != 0);
        }
        if (release_gil) {
            py::gil_scoped_release release;
            delete monitor;
        } else {
            delete monitor;
        }
    }
};

PYBIND11_MODULE(dcc_core, m) {
    m.doc() = "DCC Offline Test-Taking Core Engine";
    
    // Register exception translators
    py::register_exception_translator([](std::exception_ptr p) {
        try {
            if (p) std::rethrow_exception(p);
        } catch (const ParseError& e) {
            PyErr_SetString(PyExc_ValueError, e.what());
        } catch (const std::runtime_error& e) {
            PyErr_SetString(PyExc_RuntimeError, e.what());
        } catch (const std::exception& e) {
            PyErr_SetString(PyExc_RuntimeError, e.what());
        }
    });
    
    // --- Option ---
    py::class_<Option>(m, "Option")
        .def(py::init<>())
        .def_readwrite("id", &Option::id)
        .def_readwrite("text", &Option::text)
        .def("__repr__", &option_repr)
        .def("__eq__", &option_eq)
        .def("__ne__", [](const Option& a, const Option& b) { return !option_eq(a, b); });
    
    // --- Question ---
    py::class_<Question>(m, "Question")
        .def(py::init<>())
        .def_readwrite("id", &Question::id)
        .def_readwrite("type", &Question::type)
        .def_readwrite("prompt", &Question::prompt)
        .def_readwrite("options", &Question::options)
        .def_readwrite("answer_key", &Question::answer_key)
        .def_readwrite("points", &Question::points)
        .def("__repr__", &question_repr)
        .def("__eq__", &question_eq)
        .def("__ne__", [](const Question& a, const Question& b) { return !question_eq(a, b); });
    
    // --- Section ---
    py::class_<Section>(m, "Section")
        .def(py::init<>())
        .def_readwrite("name", &Section::name)
        .def_readwrite("questions", &Section::questions)
        .def("__repr__", &section_repr)
        .def("__eq__", &section_eq)
        .def("__ne__", [](const Section& a, const Section& b) { return !section_eq(a, b); })
        .def("__len__", [](const Section& s) { return s.questions.size(); })
        .def("__getitem__", [](const Section& s, size_t i) { 
            if (i >= s.questions.size()) throw py::index_error();
            return s.questions[i]; 
        })
        .def("__iter__", [](const Section& s) { 
            return py::make_iterator(s.questions.begin(), s.questions.end()); 
        }, py::keep_alive<0, 1>());
    
    // --- TestPaper ---
    py::class_<TestPaper>(m, "TestPaper")
        .def(py::init<>())
        .def_readwrite("title", &TestPaper::title)
        .def_readwrite("description", &TestPaper::description)
        .def_readwrite("duration_minutes", &TestPaper::duration_minutes)
        .def_readwrite("available_from", &TestPaper::available_from)
        .def_readwrite("sections", &TestPaper::sections)
        .def("__repr__", &testpaper_repr)
        .def("__eq__", &testpaper_eq)
        .def("__ne__", [](const TestPaper& a, const TestPaper& b) { return !testpaper_eq(a, b); })
        .def("total_questions", [](const TestPaper& p) {
            size_t total = 0;
            for (const auto& sec : p.sections) total += sec.questions.size();
            return total;
        })
        .def("__len__", [](const TestPaper& p) { return p.sections.size(); })
        .def("__getitem__", [](const TestPaper& p, size_t i) { 
            if (i >= p.sections.size()) throw py::index_error();
            return p.sections[i]; 
        })
        .def("__iter__", [](const TestPaper& p) { 
            return py::make_iterator(p.sections.begin(), p.sections.end()); 
        }, py::keep_alive<0, 1>());
    
    // --- TestParser ---
    py::class_<TestParser>(m, "TestParser")
        .def_static("parse", &TestParser::parse, py::arg("yaml_path"))
        .def_static("parse_from_string", &TestParser::parse_from_string, py::arg("yaml_content"));
    
    // --- NetworkMonitor ---
    py::class_<NetworkMonitor, std::unique_ptr<NetworkMonitor, NetworkMonitorDeleter>>(
        m,
        "NetworkMonitor",
        "Network connectivity monitor. Stop active monitors before Python interpreter finalization.")
        .def(py::init([]() {
            return std::unique_ptr<NetworkMonitor, NetworkMonitorDeleter>(new NetworkMonitor());
        }))
        .def("start", &NetworkMonitor::start, py::arg("interval_ms") = 2000, py::arg("callback") = py::none(),
             py::call_guard<py::gil_scoped_release>())
        .def("stop", &NetworkMonitor::stop, py::call_guard<py::gil_scoped_release>())
        .def("is_online", &NetworkMonitor::isOnline, py::call_guard<py::gil_scoped_release>())
        .def("__repr__", &networkmonitor_repr)
        // Context manager support
        .def("__enter__", [](NetworkMonitor& self, int interval_ms = 2000) -> NetworkMonitor& {
            self.start(interval_ms);
            return self;
        }, py::arg("interval_ms") = 2000, py::call_guard<py::gil_scoped_release>())
        .def("__exit__", [](NetworkMonitor& self, const py::object&, const py::object&, const py::object&) {
            py::gil_scoped_release release;
            self.stop();
        })
        // Alternative: context manager that auto-starts/stops
        .def_static("monitoring", [](int interval_ms = 2000) {
            auto monitor = std::unique_ptr<NetworkMonitor, NetworkMonitorDeleter>(new NetworkMonitor());
            monitor->start(interval_ms);
            return monitor;
        }, py::arg("interval_ms") = 2000, py::call_guard<py::gil_scoped_release>());
    
    // --- EncryptedBlob ---
    py::class_<EncryptedBlob>(m, "EncryptedBlob")
        .def(py::init<>())
        .def_readwrite("ciphertext", &EncryptedBlob::ciphertext)
        .def_readwrite("iv", &EncryptedBlob::iv)
        .def_readwrite("tag", &EncryptedBlob::tag)
        .def_readwrite("salt", &EncryptedBlob::salt)
        .def("serialize", &EncryptedBlob::serialize)
        .def_static("deserialize", [](const std::vector<uint8_t>& data) {
            return EncryptedBlob::deserialize(data);
        }, py::arg("data"))
        .def("save_to_file", &EncryptedBlob::saveToFile)
        .def_static("load_from_file", &EncryptedBlob::loadFromFile)
        .def("__repr__", &encryptedblob_repr)
        .def("__eq__", &encryptedblob_eq)
        .def("__ne__", [](const EncryptedBlob& a, const EncryptedBlob& b) { return !encryptedblob_eq(a, b); })
        .def("__len__", [](const EncryptedBlob& b) { return b.ciphertext.size(); });
    
    // --- CryptoEngine ---
    py::class_<CryptoEngine>(m, "CryptoEngine")
        .def_static("derive_key", &CryptoEngine::derive_key, py::arg("password"), py::arg("salt"))
        .def_static("encrypt", &CryptoEngine::encrypt, py::arg("plaintext"), py::arg("password"))
        .def_static("decrypt", &CryptoEngine::decrypt, py::arg("blob"), py::arg("password"))
        .def_static("encrypt_submission", &CryptoEngine::encryptSubmission, py::arg("json"), py::arg("password"))
        .def_static("decrypt_submission", &CryptoEngine::decryptSubmission, py::arg("blob"), py::arg("password"))
        .def_static("encrypt_file", &CryptoEngine::encryptFile, py::arg("input_path"), py::arg("output_path"), py::arg("password"))
        .def_static("decrypt_file", &CryptoEngine::decryptFile, py::arg("input_path"), py::arg("output_path"), py::arg("password"))
        .def_static("decrypt_and_parse", &CryptoEngine::decrypt_and_parse, py::arg("enc_path"), py::arg("password"))
        .def_static("constant_time_equal", [](const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
            return CryptoEngine::constantTimeEqual(a, b);
        }, py::arg("a"), py::arg("b"))
        .def_static("verify_test_vectors", &CryptoEngine::verifyTestVectors);
    
    // --- Collator ---
    py::class_<Collator>(m, "Collator")
        .def_static("run", &Collator::run,
            py::arg("input_dir"),
            py::arg("output_dir"),
            py::arg("master_password"),
            py::arg("num_checkers"),
            py::arg("format") = "html",
            py::arg("test_paper_path") = "");
    
    // --- Module-level constants ---
    m.attr("DEFAULT_POLL_INTERVAL_MS") = 2000;
    m.attr("DEFAULT_PBKDF2_ITERATIONS") = 100000;
    m.attr("AES_KEY_SIZE") = 32;
    m.attr("GCM_IV_SIZE") = 12;
    m.attr("GCM_TAG_SIZE") = 16;
    m.attr("SALT_SIZE") = 16;
    
    // Supported formats
    py::list supported_formats;

    supported_formats.append("html");

    supported_formats.append("all");
    m.attr("SUPPORTED_FORMATS") = supported_formats;
}
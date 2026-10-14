#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/functional.h>
#include "parser.h"
#include "network.h"
#include "crypto.h"
#include "collator.h"

namespace py = pybind11;
using namespace dcc;

PYBIND11_MODULE(dcc_core, m) {
    m.doc() = "DCC Offline Test-Taking Core Engine";

    // Option
    py::class_<Option>(m, "Option")
        .def(py::init<>())
        .def_readwrite("id", &Option::id)
        .def_readwrite("text", &Option::text);

    // Question
    py::class_<Question>(m, "Question")
        .def(py::init<>())
        .def_readwrite("id", &Question::id)
        .def_readwrite("type", &Question::type)
        .def_readwrite("prompt", &Question::prompt)
        .def_readwrite("options", &Question::options)
        .def_readwrite("answer_key", &Question::answer_key)
        .def_readwrite("points", &Question::points);

    // Section
    py::class_<Section>(m, "Section")
        .def(py::init<>())
        .def_readwrite("name", &Section::name)
        .def_readwrite("questions", &Section::questions);

    // TestPaper
    py::class_<TestPaper>(m, "TestPaper")
        .def(py::init<>())
        .def_readwrite("title", &TestPaper::title)
        .def_readwrite("description", &TestPaper::description)
        .def_readwrite("duration_minutes", &TestPaper::duration_minutes)
        .def_readwrite("sections", &TestPaper::sections);

    // TestParser
    py::class_<TestParser>(m, "TestParser")
        .def_static("parse", &TestParser::parse, py::arg("yaml_path"));

    // NetworkMonitor
    py::class_<NetworkMonitor>(m, "NetworkMonitor")
        .def(py::init<>())
        .def("start", &NetworkMonitor::start, py::arg("interval_ms") = 2000, py::arg("callback") = py::none())
        .def("stop", &NetworkMonitor::stop)
        .def("is_online", &NetworkMonitor::isOnline);

    // EncryptedBlob
    py::class_<EncryptedBlob>(m, "EncryptedBlob")
        .def(py::init<>())
        .def_readwrite("ciphertext", &EncryptedBlob::ciphertext)
        .def_readwrite("iv", &EncryptedBlob::iv)
        .def_readwrite("tag", &EncryptedBlob::tag)
        .def_readwrite("salt", &EncryptedBlob::salt);

    // CryptoEngine
    py::class_<CryptoEngine>(m, "CryptoEngine")
        .def_static("derive_key", &CryptoEngine::derive_key, py::arg("password"), py::arg("salt"))
        .def_static("encrypt", &CryptoEngine::encrypt, py::arg("plaintext"), py::arg("password"))
        .def_static("decrypt", &CryptoEngine::decrypt, py::arg("blob"), py::arg("password"))
        .def_static("encrypt_submission", &CryptoEngine::encryptSubmission, py::arg("json"), py::arg("password"))
        .def_static("decrypt_submission", &CryptoEngine::decryptSubmission, py::arg("blob"), py::arg("password"));

    // Collator
    py::class_<Collator>(m, "Collator")
        .def_static("run", &Collator::run,
            py::arg("input_dir"),
            py::arg("output_dir"),
            py::arg("master_password"),
            py::arg("num_checkers"),
            py::arg("format") = "csv");
}
# Implementation Milestones

## Project: Offline Test-Taking App (DCC)

---

### ✅ Milestone 1: Project Scaffolding & CMake — **COMPLETED**

**Status:** Done  
**Date:** 2026-10-14

**Deliverables:**
- `CMakeLists.txt` with C++17, pybind11, yaml-cpp, OpenSSL
- Vendored dependencies in `extern/` (pybind11 v2.13.6, yaml-cpp 0.8.0)
- Source structure: `src/parser.h/.cpp`, `network.h/.cpp`, `crypto.h/.cpp`, `collator.h/.cpp`, `bindings.cpp`
- Tests: `tests/test_parser.cpp` + `tests/CMakeLists.txt`
- Python module `dcc_core` builds and imports successfully
- YAML parser reads test structure (MCQ, fill-blank, short-answer)
- AES-256-GCM encryption/decryption with PBKDF2 key derivation
- Network monitor stub (returns offline)
- All CMake deprecation warnings suppressed
- Build verified: `cmake --build build -- -j$(nproc)` ✓
- Tests pass: `./build/tests/test_parser` ✓

---

### ✅ Milestone 2: YAML Parser Implementation — **COMPLETED**

**Status:** Done  
**Date:** 2026-10-14

**Deliverables:**
- Full YAML schema validation in `TestParser::parse()` with descriptive error messages
- Required field validation: title, sections, questions, id, type, prompt
- Question type support: `mcq`, `fill_blank`, `short_answer`
- MCQ validation: minimum 2 options, unique option IDs, answer_key must match an option
- Non-MCQ questions reject `options` field
- Duplicate detection: question IDs within section, section names, option IDs
- Optional fields: `description`, `duration_minutes`, `points` (default 1), `answer_key` for non-MCQ
- Points per question (integer, default 1)
- Comprehensive error messages with context path (e.g., `root:section[0]:question[1]:option[2]`)
- Python bindings updated for new `points` field
- All validation tests pass, C++ and Python tests pass

---

### ✅ Milestone 3: Network Monitor (Platform Backends) — **COMPLETED**

**Status:** Done  
**Date:** 2026-10-14

**Deliverables:**
- Platform-specific `check_os_network()` implementations:
  - **Linux**: Scans `/sys/class/net/*/operstate` and `/carrier`, filters loopback/virtual interfaces (lo, docker*, veth*, br-*, virbr*, tun*, tap*)
  - **Windows**: Uses `GetAdaptersAddresses` API, checks `IfOperStatusUp`, filters loopback/tunnel interfaces, validates IPv4/IPv6 addresses
  - **macOS**: Uses `SCNetworkReachabilityCreateWithName` to test reachability to 8.8.8.8, checks flags for active connection
- Callback-based polling with configurable interval (default 2000ms)
- Thread-safe atomic state management
- Python bindings: `start(interval_ms, callback)`, `stop()`, `is_online()`
- Verified on Linux: detects active Ethernet/WiFi, returns `True` when online
- All existing tests pass

---

### ✅ Milestone 4: Crypto Engine Hardening — **COMPLETED**

**Status:** Done  
**Date:** 2026-10-14

**Deliverables:**
- **Binary serialization for `EncryptedBlob`**: Length-prefixed format (4-byte length + data) for salt, IV, tag, ciphertext. Methods: `serialize()`, `deserialize()`, `saveToFile()`, `loadFromFile()`.
- **PBKDF2 test vectors**: RFC 6070 test vectors included in `getPBKDF2TestVectors()`, verification framework in `verifyTestVectors()`.
- **Constant-time comparison**: `constantTimeEqual()` using OpenSSL's `CRYPTO_memcmp` for timing-attack resistance.
- **Secure memory clearing**: `secureClear()` using `OPENSSL_cleanse` for `std::vector<uint8_t>` and `std::string` (C++ only; Python bindings omitted due to memory model differences).
- **File encryption/decryption (streaming)**: `encryptFile()` / `decryptFile()` for large payloads using 64KB chunks, AES-256-GCM with tag at end of file. Format: `salt_len|salt|iv_len|iv|ciphertext|tag_len|tag`.
- **Python bindings**: All new methods exposed except `secureClear` (not practical in Python).
- All tests pass: basic encrypt/decrypt, serialization round-trip, file I/O, constant-time equality, file streaming (small + large), wrong password rejection.

---

### ✅ Milestone 5: Collator & Grading Splitter — **COMPLETED**

**Status:** Done  
**Date:** 2026-10-14

**Deliverables:**
- **`Collator::run()` implementation**: Scans input directory for `.exam` files, decrypts with master password using `CryptoEngine::decryptSubmission()`, parses JSON submissions.
- **Fisher-Yates shuffle**: Submissions randomly shuffled using `std::mt19937` for fair distribution.
- **Even bucket splitting**: Round-robin distribution into `M` checker buckets (handles uneven counts gracefully).
- **Multi-format export**: CSV (spreadsheet-compatible), HTML (styled table with answers), PDF (minimal placeholder with HTML fallback).
- **Per-checker folders**: Creates `output_dir/Checker_N/` with submissions.csv, submissions.html, submissions.pdf, individual submission JSON files.
- **Manifest generation**: `manifest.json` with total submissions, checker count, per-checker student lists, and folder mapping.
- **Error handling**: Validates input directory exists, master password works, num_checkers > 0, at least one valid submission.
- **Python bindings**: `Collator.run(input_dir, output_dir, master_password, num_checkers, format)` with format options: "csv", "html", "pdf", "all".
- **Verified**: 6 submissions split into 3 checkers (2 each), all formats generated, manifest correct, error cases tested.

---

### ✅ Milestone 6: pybind11 Bindings Completion — **COMPLETED**

**Status:** Done  
**Date:** 2026-10-14

**Deliverables:**
- **`__repr__` for all types**: Option, Question, Section, TestPaper, EncryptedBlob, NetworkMonitor with informative output
- **`__eq__` / `__ne__` for all types**: Deep equality comparison for Option, Question, Section, TestPaper, EncryptedBlob
- **Sequence protocol**: `__len__`, `__getitem__`, `__iter__` for Section (questions), TestPaper (sections), EncryptedBlob (ciphertext length)
- **NetworkMonitor context manager**: `with NetworkMonitor() as nm:` auto-starts/stops polling; `__enter__`/`__exit__` support
- **Exception translation**: C++ `ParseError` → Python `ValueError`, `std::runtime_error` → Python `RuntimeError`
- **Module constants**: `DEFAULT_POLL_INTERVAL_MS`, `DEFAULT_PBKDF2_ITERATIONS`, `AES_KEY_SIZE`, `GCM_IV_SIZE`, `GCM_TAG_SIZE`, `SALT_SIZE`, `SUPPORTED_FORMATS`
- **Type hints stubs**: `dcc_core.pyi` with full type annotations for IDE support (completion, type checking)
- **All existing functionality preserved**: Parser, Crypto, Network, Collator bindings work identically

---

### ⬜ Milestone 7: Python UI Scaffold & Main Window

**Status:** Pending  
**Scope:** `ui/main.py` with `QApplication`, `QMainWindow`, stacked widget for Student/Admin modes, global stylesheet, high-DPI scaling, application icon, command-line args (--admin, --test-file).

---

### ⬜ Milestone 8: Student Exam View

**Status:** Pending  
**Scope:** `ui/student_view.py`: dynamic question rendering (radio for MCQ, line edit for fill-blank, text edit for short-answer), countdown timer (MM:SS), progress bar, network monitor integration (modal lock overlay when online), auto-save draft answers.

---

### ⬜ Milestone 9: Submission Export

**Status:** Pending  
**Scope:** On exam finish: collect answers + metadata (student name/ID, timestamp, test title) → JSON → `CryptoEngine.encrypt_submission()` → save `.exam` file via `QFileDialog`. Success toast + copy-to-USB hint.

---

### ⬜ Milestone 10: Admin Mode View

**Status:** Pending  
**Scope:** `ui/admin_view.py`: folder picker for `.exam` files, master password entry (masked), checker count spinner (1–20), format selector (CSV/HTML/PDF), progress dialog during collation, result tree view showing `Checker_N/` folders.

---

### ⬜ Milestone 11: Python Packaging (pyproject.toml / setup.py)

**Status:** Pending  
**Scope:** `pyproject.toml` with `pybind11` build backend, `setuptools` config, entry point `dcc-exam = ui.main:main`, dependencies (PyQt6), package data includes `.so` module, man page, desktop entry.

---

### ⬜ Milestone 12: PyInstaller Spec & Hooks

**Status:** Pending  
**Scope:** `dcc.spec` with hiddenimports, binary deps (OpenSSL, yaml-cpp), Qt plugins, datas (icons, styles), one-dir + onefile modes, UPX compression, version file, icon. Test cold start < 3s.

---

### ⬜ Milestone 13: Platform Installers

**Status:** Pending  
**Scope:** 
- Windows: NSIS installer (`installer.nsi`) with admin shortcut, uninstaller
- macOS: `create-dmg` script → `.dmg` with code-signing placeholder
- Linux: `linuxdeploy` + `appimagetool` → `.AppImage`, `.deb` via `dpkg-deb`

---

### ⬜ Milestone 14: Smoke Test & CI

**Status:** Pending  
**Scope:** `tests/smoke_test.py` end-to-end: parse sample YAML → simulate exam → encrypt submission → run collator on temp dir → verify CSV output structure. GitHub Actions workflow for Linux build + test.

---

## Progress Summary

| # | Milestone | Status |
|---|-----------|--------|
| 1 | Project Scaffolding & CMake | ✅ **Done** |
| 2 | YAML Parser Implementation | ✅ **Done** |
| 3 | Network Monitor (Platform Backends) | ✅ **Done** |
| 4 | Crypto Engine Hardening | ✅ **Done** |
| 5 | Collator & Grading Splitter | ✅ **Done** |
| 6 | pybind11 Bindings Completion | ✅ **Done** |
| 7 | Python UI Scaffold & Main Window | ⬜ Pending |
| 8 | Student Exam View | ⬜ Pending |
| 9 | Submission Export | ⬜ Pending |
| 10 | Admin Mode View | ⬜ Pending |
| 11 | Python Packaging | ⬜ Pending |
| 12 | PyInstaller Spec & Hooks | ⬜ Pending |
| 13 | Platform Installers | ⬜ Pending |
| 14 | Smoke Test & CI | ⬜ Pending |

---

**Next:** Awaiting approval to proceed with **Milestone 7**.
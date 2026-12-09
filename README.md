# DCC Exam - Offline Test-Taking Application

A fully offline, cross-platform desktop application designed for secure test-taking. The application enforces a strict zero-network environment, parses test papers from YAML files, and generates encrypted submission files for physical transfer (e.g., via USB drive).

## 🎯 Project Overview

**DCC Exam** provides a secure examination environment where:
- **Students** take exams in a network-isolated environment
- **Administrators** create tests in human-readable YAML format
- **Question Papers** can be encrypted (`.enc`) for secure distribution to students
- **Submissions** are encrypted and exported as `.exam` files for offline transfer
- **Graders** receive distributed, anonymized submissions for manual evaluation

## 🏗️ Architecture

```
┌─────────────────────────────────────────────────────────────────┐
│                        Python UI Layer (PyQt6)                  │
│  ┌─────────────┐  ┌─────────────┐  ┌─────────────┐              │
│  │   Student   │  │    Admin    │  │   Dialogs   │              │
│  │   Exam View │  │  Collation  │  │  (Info/     │              │
│  │             │  │             │  │   Submit)   │              │
│  └──────┬──────┘  └──────┬──────┘  └──────┬──────┘              │
│         │                │                │                      │
│         └────────────────┼────────────────┘                      │
│                          ▼                                       │
│              ┌─────────────────────┐                             │
│              │   dcc_core (C++)    │ ◄── pybind11 bindings       │
│              │  ┌───────────────┐  │                             │
│              │  │ Test Parser   │  │  • YAML parsing            │
│              │  │ (MCQ, Fill,   │  │  • Schema validation       │
│              │  │  Short Answer)│  │                             │
│              │  ├───────────────┤  │                             │
│              │  │ Network       │  │  • OS-level network check  │
│              │  │ Monitor       │  │  • Linux/Windows/macOS     │
│              │  ├───────────────┤  │                             │
│              │  │ Crypto Engine │  │  • AES-256-GCM + PBKDF2    │
│              │  │               │  │  • encrypt/decrypt files   │
│              │  ├───────────────┤  │                             │
│              │  │ Collator      │  │  • Decrypt + shuffle +     │
│              │  │               │  │    split + export (CSV/    │
│              │  └───────────────┘  │    HTML/PDF)               │
│              └─────────────────────┘                             │
└─────────────────────────────────────────────────────────────────┘
```

### Technology Stack

| Layer | Technology |
|-------|------------|
| **UI** | Python 3.10+ / PyQt6 |
| **Core** | C++17 / pybind11 |
| **Parsing** | yaml-cpp |
| **Crypto** | OpenSSL (AES-256-GCM, PBKDF2) |
| **Build** | CMake / Ninja |
| **Packaging** | PyInstaller / NSIS (Win) / create-dmg (macOS) / AppImage (Linux) |

## 🖥️ Admin Mode Tabs

| Tab | Purpose |
|-----|---------|
| **Collation** | Decrypt `.exam` submissions, split among checkers, export CSV/HTML/PDF |
| **Results** | Browse checker folders, preview submission files |
| **Distribution** | **Encrypt** YAML → `.enc` for students; **Decrypt** for testing |
| **Settings** | Default checkers, export format, network enforcement, auto-open output |

### Distribution Tab Details

| Action | Description |
|--------|-------------|
| **Encrypt Question Paper** | Select `exam.yaml` → enter password → save as `exam.enc` |
| **Decrypt Question Paper** | Select `exam.enc` → enter password → save as `exam_decrypted.yaml` (for verification) |
| **Algorithm** | AES-256-GCM + PBKDF2 (100k iterations) — same as submission encryption |

## 🔐 Encrypted Question Paper Distribution

Administrators can encrypt question papers for secure distribution:

| Feature | Description |
|---------|-------------|
| **Encrypt YAML** | Convert `exam.yaml` → `exam.enc` using admin-provided password |
| **Decrypt (testing)** | Verify encryption works by decrypting back to YAML |
| **In-Memory Decryption** | Students open `.enc` files; decryption + parsing happens in RAM (no temp files) |
| **Same Algorithm** | Uses identical AES-256-GCM + PBKDF2 as submission encryption |
| **Streaming Format** | Compatible with `encryptFile`/`decryptFile` for large files |

### Distribution Workflow

```
Admin                          Student
─────────────────────────────────────────────────
1. Create exam.yaml                   
2. Admin Mode → Distribution tab      
3. Select YAML + password             
4. Save as exam.enc  ──────────────►  5. Receive exam.enc (USB)
                                               6. Student Mode → Select .enc
                                               7. Enter password
                                               8. Exam loads (in-memory decrypt)
```

### Command Line Usage

```bash
# Start student mode with encrypted exam
dcc-exam --test-file exam.enc

# Start student mode with plain YAML (also works)
dcc-exam --test-file exam.yaml
```

## 🚀 Quick Start

### Prerequisites

- **Python 3.10+**
- **CMake 3.20+**
- **C++17 compiler** (GCC 11+, Clang 13+, MSVC 19.3+)
- **Ninja** (recommended) or Make
- **OpenSSL** development headers
- **Qt6** development libraries

### Linux (Ubuntu/Debian)

```bash
# Install dependencies
sudo apt update && sudo apt install -y \
    python3.12 python3.12-venv \
    cmake ninja-build g++ \
    libssl-dev libqt6widgets6 libqt6core6 \
    qt6-base-dev qt6-tools-dev

# Clone and build
git clone <repo>
cd DCC_test_app

# Build C++ core
cmake -B build -S . -GNinja -DCMAKE_BUILD_TYPE=Release
cmake --build build -- -j$(nproc)

# Set up Python environment
cd ui
python3 -m venv env
source env/bin/activate
pip install -r requirements.txt

# Run
PYTHONPATH=../build:$PYTHONPATH python -m ui.main
```

### Windows (PowerShell)

```powershell
# Install dependencies via Chocolatey
choco install python cmake ninja openssl qt6

# Build C++ core
cmake -B build -S . -GNinja -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release

# Set up Python environment
cd ui
python -m venv env
.\env\Scripts\Activate.ps1
pip install -r requirements.txt

# Run
$env:PYTHONPATH = "..\build;" + $env:PYTHONPATH
python -m ui.main
```

### macOS

```bash
# Install dependencies
brew install python cmake ninja openssl qt6

# Build C++ core
cmake -B build -S . -GNinja -DCMAKE_BUILD_TYPE=Release
cmake --build build -- -j$(sysctl -n hw.ncpu)

# Set up Python environment
cd ui
python3 -m venv env
source env/bin/activate
pip install -r requirements.txt

# Run
PYTHONPATH=../build:$PYTHONPATH python -m ui.main
```

## 🔒 Security Features

| Feature | Implementation |
|---------|----------------|
| **Network Isolation** | Continuous OS-level polling (2s interval), exam locks immediately if network detected |
| **Encryption** | AES-256-GCM with PBKDF2 (100,000 iterations), unique salt/IV per submission |
| **Tamper Resistance** | Authenticated encryption (GCM tag), constant-time comparison |
| **Offline Operation** | Zero network dependencies after launch |
| **Physical Transfer** | `.exam` files copied via USB, no network transmission |
| **In-Memory Decryption** | `.enc` question papers decrypted + parsed in RAM; zero temp files; plaintext zeroed immediately |

## 🧪 Testing

### Run C++ Tests

```bash
cd build
./tests/test_parser
```

### Run Python UI Tests

```bash
cd ui
PYTHONPATH=../build:$PYTHONPATH python -m pytest tests/ -v
```

### Integration Test (Full Flow)

```bash
# Terminal 1: Run app
PYTHONPATH=../build:$PYTHONPATH python -m ui.main

# Terminal 2: Simulate exam submission
python -c "
import dcc_core, json
test = dcc_core.TestParser.parse('sample_test.yaml')
# ... load exam, answer questions, export ...
"
```

## 📦 Building Distributables

### Python Wheel

```bash
pip wheel . -w dist/
pip install dist/dcc_exam-1.0.0-py3-none-any.whl
dcc-exam --help
```

### Standalone Executables (PyInstaller)

```bash
cd ui
pyinstaller dcc.spec --clean
# Output: dist/dcc-exam (onefile) or dist/dcc-exam/ (onedir)
```

### Platform Installers

| Platform | Tool | Output |
|----------|------|--------|
| Windows | NSIS | `dcc-exam-setup.exe` |
| macOS | create-dmg | `DCC Exam.dmg` |
| Linux | linuxdeploy | `dcc-exam.AppImage` |
| Linux | dpkg-deb | `dcc-exam_1.0.0_amd64.deb` |

See `milestones.md` tasks 11-13 for detailed packaging steps.

## 🛠️ Development

### Adding Question Types

1. Add C++ struct in `src/parser.h`
2. Update parser in `src/parser.cpp`
3. Add Python bindings in `src/bindings.cpp`
4. Create widget in `ui/widgets/question_widget.py`
5. Register in `create_question_widget()` factory

### Modifying Styles

Edit modular theme files in `ui/utils/styles/`:
- `colors.py` — Color palette
- `base.py` — Widget QSS components
- `accent.py` — Alternative accent colors
- `highdpi.py` — Application helpers

### Code Style

```bash
# Format Python
black ui/

# Lint Python
ruff check ui/

# Type check
mypy ui/
```

## 📋 Important Notes

### Environment Variables

| Variable | Purpose |
|----------|---------|
| `PYTHONPATH` | Must include `build/` directory for `dcc_core` import |
| `QT_QPA_PLATFORM` | Force platform (e.g., `offscreen` for CI) |
| `DCC_OFFLINE_MODE` | Bypass network checks (testing only). Set to `1`, `true`, or `yes` |

**Development usage:**
```bash
# Start from the repository root with the UI virtual environment activated
python run_app.py --offline

# From source (bypasses network checks for testing)
DCC_OFFLINE_MODE=1 PYTHONPATH=build:$PYTHONPATH python -m ui.main

# From installed wheel
DCC_OFFLINE_MODE=1 dcc-exam
```

### Network Enforcement

- Default poll interval: **2 seconds**
- Linux: scans `/sys/class/net/*/operstate`
- Windows: `GetAdaptersAddresses` API
- macOS: `SCNetworkReachability` to 8.8.8.8
- Blocks exam UI completely when online detected

### Test File Format

See [`TEST_YAML_GUIDE.md`](TEST_YAML_GUIDE.md) for the full schema and `sample_test.yaml` for a working example. Key requirements:
- All questions must have unique IDs within section
- MCQ: minimum 2 options, `answer_key` must match an option ID
- Fill-blank/Short-answer: reject `options` field
- Points default to 1, must be positive integer

### Encrypted Exam Files (`.enc` / `.encrypted`)

- Created via **Admin Mode → Distribution tab**
- Same format as student `.exam` submissions (streaming AES-256-GCM)
- Students open directly in Student Mode — password prompt appears automatically
- Decryption + parsing happens **entirely in memory** (no temporary files)
- Compatible with CLI: `dcc-exam --test-file exam.enc`

## 🤝 Contributing

1. Fork the repository
2. Create feature branch (`git checkout -b feature/amazing-feature`)
3. Commit changes (`git commit -m 'Add amazing feature'`)
4. Push to branch (`git push origin feature/amazing-feature`)
5. Open Pull Request

## 📞 Support

- **Issues**: GitHub Issues
- **Documentation**: See `milestones.md` and `UI_milestones.md`
- **Architecture Decisions**: Check C++ headers for API documentation

---

**Built with ❤️ for secure, offline examinations**
# Software Requirements Specification: Offline Test-Taking App

## 1. Project Overview
A fully offline, cross-platform desktop application designed for secure test-taking. The application enforces a strict zero-network environment, parses test papers from easily readable files, and generates encrypted submission files for physical transfer (e.g., via USB drive).

## 2. Tech Stack & Architecture
* **Frontend UI:** Python with PyQt6/PySide6.
* **Core Engine:** C++ (handles OS-level network checks, encryption, and file parsing).
* **Bridge:** `pybind11` (compiles the C++ core into a Python-importable module).
* **Packaging & Deployment:** The application must be distributed as a standalone installable executable for end-users (avoiding manual Python script execution).
  * **Windows:** `.exe` installer (via PyInstaller + Inno Setup or NSIS).
  * **macOS:** `.dmg` application bundle.
  * **Linux:** `.deb` package or `.AppImage`.

## 3. Core Features & Requirements

### 3.1. Test Creation (No-Code Input)
* Test papers are written in **YAML** format to ensure readability for non-technical organizers.
* Supported question types:
  * Multiple Choice Questions (MCQ)
  * Fill in the blanks
  * Short answer
* The C++ core parses the YAML file and passes the structured data to the Python UI.

### 3.2. Strict Security (Network Killswitch)
* The application enforces a 100% offline environment.
* The C++ core continuously polls OS-level network interfaces (using OS-specific APIs).
* If any active Wi-Fi or Ethernet connection is detected before or during the exam, the UI immediately locks the exam interface until the network is disabled.

### 3.3. Offline Submission & Data Security
* **Encrypted Payload:** Upon test completion, student answers and metadata are combined and encrypted (e.g., using AES encryption in C++).
* **Local Export:** The app generates a single, tamper-proof binary file (e.g., `student_name.exam`) saved locally to the machine.
* **Physical Transfer:** Students manually submit this file to the organizers via a USB flash drive or similar physical media. No network transmission is required.

### 3.4. Admin Collation & Grading Distribution
* The application includes an "Admin Mode" for test organizers.
* **Decryption:** The admin points the software to a master folder containing all collected `.exam` files, which the C++ core decrypts.
* **Uniform Division:** The software shuffles the decrypted submissions and divides them evenly among `M` number of manual human checkers.
* **Checker Export:** The divided batches are exported into easily readable formats (CSV, HTML, or PDF) organized into separate folders (e.g., `Checker_1`, `Checker_2`) for manual grading.
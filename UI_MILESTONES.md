# UI Implementation Milestones (Granular)

These granular milestones break down the main UI milestones (7-10) into smaller, atomic tasks that can be completed independently.

---

## Milestone 7: Python UI Scaffold & Main Window (Main MS #7)

| Task | Description | Files | Dependencies |
|------|-------------|-------|--------------|
| **7.1** | **Project structure & config** | `ui/__init__.py`, `ui/utils/config.py` | MS #6 (bindings) |
| **7.2** | **Dark theme stylesheet** | `ui/utils/styles.py` | 7.1 |
| **7.3** | **Main entry point** | `ui/main.py` | 7.1, 7.2 |
| **7.4** | **MainWindow with stacked modes** | `ui/main_window.py` | 7.3 |
| **7.5** | **Network indicator widget** | `ui/widgets/network_indicator.py` | 7.4 |
| **7.6** | **Menu bar, toolbar, status bar** | `ui/main_window.py` | 7.4 |
| **7.7** | **Command-line argument parsing** | `ui/main.py` | 7.3 |
| **7.8** | **Welcome screen with mode selection** | `ui/main_window.py` | 7.4 |
| **7.9** | **Integration test & verification** | All UI files | 7.1-7.8 |

---

## Milestone 8: Student Exam View (Main MS #8)

| Task | Description | Files | Dependencies |
|------|-------------|-------|--------------|
| **8.1** | **QuestionWidget base & MCQ** | `ui/widgets/question_widget.py` | MS #7 |
| **8.2** | **Fill-blank question widget** | `ui/widgets/question_widget.py` | 8.1 |
| **8.3** | **Short-answer question widget** | `ui/widgets/question_widget.py` | 8.1 |
| **8.4** | **StudentExamView layout & navigation** | `ui/widgets/student_view.py` | 8.1-8.3 |
| **8.5** | **Countdown timer (MM:SS)** | `ui/widgets/student_view.py` | 8.4 |
| **8.6** | **Progress bar & question navigator** | `ui/widgets/student_view.py` | 8.4 |
| **8.7** | **Student info dialog** | `ui/dialogs/student_info.py` | MS #7 |
| **8.8** | **Exam start flow** | `ui/widgets/student_view.py` | 8.4, 8.7 |
| **8.9** | **Network lock overlay** | `ui/widgets/student_view.py` | 8.4, MS #3 |
| **8.10** | **Submit confirmation dialog** | `ui/dialogs/submit_confirm.py` | 8.4 |
| **8.11** | **Auto-save draft answers** | `ui/widgets/student_view.py` | 8.4 |
| **8.12** | **End-to-end student flow test** | All student files | 8.1-8.11 |

---

## Milestone 9: Submission Export (Main MS #9)

| Task | Description | Files | Dependencies |
|------|-------------|-------|--------------|
| **9.1** | **Collect answers + metadata** | `ui/widgets/student_view.py` | MS #8 |
| **9.2** | **Build submission JSON** | `ui/widgets/student_view.py` | 9.1 |
| **9.3** | **Encrypt with CryptoEngine** | `ui/widgets/student_view.py` | 9.2, MS #4 |
| **9.4** | **Save .exam file via QFileDialog** | `ui/widgets/student_view.py` | 9.3 |
| **9.5** | **Success toast notification** | `ui/widgets/student_view.py` | 9.4 |
| **9.6** | **Copy-to-USB hint** | `ui/widgets/student_view.py` | 9.5 |
| **9.7** | **Submission export test** | All submission files | 9.1-9.6 |

---

## Milestone 10: Admin Mode View (Main MS #10)

| Task | Description | Files | Dependencies |
|------|-------------|-------|--------------|
| **10.1** | **AdminView base layout & tabs** | `ui/widgets/admin_view.py` | MS #7 |
| **10.2** | **Collation tab: input folder picker** | `ui/widgets/admin_view.py` | 10.1 |
| **10.3** | **Collation tab: master password field** | `ui/widgets/admin_view.py` | 10.1 |
| **10.4** | **Collation tab: output folder picker** | `ui/widgets/admin_view.py` | 10.1 |
| **10.5** | **Collation tab: checkers spinner & format** | `ui/widgets/admin_view.py` | 10.1 |
| **10.6** | **Collation worker thread** | `ui/widgets/admin_view.py` | 10.1, MS #5 |
| **10.7** | **Progress dialog during collation** | `ui/widgets/admin_view.py` | 10.6 |
| **10.8** | **Results tab: checker tree view** | `ui/widgets/admin_view.py` | 10.6 |
| **10.9** | **Results tab: submission preview** | `ui/widgets/admin_view.py` | 10.8 |
| **10.10** | **Settings tab** | `ui/widgets/admin_view.py` | 10.1 |
| **10.11** | **Admin end-to-end test** | All admin files | 10.1-10.10 |

---

## Milestone 11: Python Packaging (Main MS #11)

| Task | Description | Files | Dependencies |
|------|-------------|-------|--------------|
| **11.1** | **pyproject.toml with pybind11 backend** | `pyproject.toml` | All prior |
| **11.2** | **setuptools config & entry point** | `pyproject.toml` | 11.1 |
| **11.3** | **Package data includes .so module** | `pyproject.toml` | 11.2 |
| **11.4** | **Man page & desktop entry** | `dcc-exam.desktop`, `dcc-exam.1` | 11.3 |
| **11.5** | **Build wheel & test install** | `dist/` | 11.4 |

---

## Milestone 12: PyInstaller Spec & Hooks (Main MS #12)

| Task | Description | Files | Dependencies |
|------|-------------|-------|--------------|
| **12.1** | **dcc.spec with hiddenimports** | `dcc.spec` | MS #11 |
| **12.2** | **Binary deps: OpenSSL, yaml-cpp** | `dcc.spec` | 12.1 |
| **12.3** | **Qt plugins & datas** | `dcc.spec` | 12.2 |
| **12.4** | **One-dir mode build** | `dist/` | 12.3 |
| **12.5** | **Onefile mode build** | `dist/` | 12.3 |
| **12.6** | **UPX compression & version file** | `dcc.spec` | 12.4 |
| **12.7** | **Cold start test < 3s** | `dist/` | 12.6 |

---

## Milestone 13: Platform Installers (Main MS #13)

| Task | Description | Files | Dependencies |
|------|-------------|-------|--------------|
| **13.1** | **Windows NSIS installer** | `installer.nsi` | MS #12 |
| **13.2** | **macOS create-dmg script** | `create_dmg.sh` | MS #12 |
| **13.3** | **Linux AppImage** | `linuxdeploy`, `AppImage` | MS #12 |
| **13.4** | **Linux .deb package** | `dpkg-deb` | MS #12 |
| **13.5** | **Installer testing on each platform** | All installers | 13.1-13.4 |

---

## Milestone 14: Smoke Test & CI (Main MS #14)

| Task | Description | Files | Dependencies |
|------|-------------|-------|--------------|
| **14.1** | **smoke_test.py end-to-end** | `tests/smoke_test.py` | All prior |
| **14.2** | **GitHub Actions: Linux build** | `.github/workflows/build.yml` | 14.1 |
| **14.3** | **GitHub Actions: Run smoke test** | `.github/workflows/test.yml` | 14.1 |
| **14.4** | **GitHub Actions: Build installers** | `.github/workflows/release.yml` | 14.2 |
| **14.5** | **Badge & documentation** | `README.md` | 14.4 |

---

## Dependency Graph

```
MS #1-6 (Core) → MS #7 (UI Scaffold)
    ↓
MS #7.1-7.9 → MS #8.1-8.3 (Question widgets)
    ↓
MS #8.4-8.12 (Student Exam View)
    ↓
MS #9.1-9.7 (Submission Export)
    ↓
MS #7.1-7.9 → MS #10.1-10.11 (Admin View, parallel to MS #8-9)
    ↓
MS #11 (Packaging)
    ↓
MS #12 (PyInstaller)
    ↓
MS #13 (Installers)
    ↓
MS #14 (CI/Smoke Test)
```

---

## Current Status

| Granular Task | Status |
|---------------|--------|
| 7.1 Project structure & config | ✅ Done |
| 7.2 Dark theme stylesheet | ✅ Done |
| 7.3 Main entry point | ✅ Done |
| 7.4 MainWindow with stacked modes | ✅ Done |
| 7.5 Network indicator widget | ✅ Done |
| 7.6 Menu bar, toolbar, status bar | ✅ Done |
| 7.7 Command-line argument parsing | ✅ Done |
| 7.8 Welcome screen with mode selection | ✅ Done |
| 7.9 Integration test & verification | ✅ Done |
| **Milestone 7 Complete** | ✅ **Done** |
| 8.1 QuestionWidget base & MCQ | ✅ Done |
| 8.2 Fill-blank question widget | ✅ Done |
| 8.3 Short-answer question widget | ✅ Done |
| 8.4 StudentExamView layout & navigation | ✅ Done |
| 8.5 Countdown timer | ✅ Done |
| 8.6 Progress bar & question navigator | ✅ Done |
| 8.7 Student info dialog | ✅ Done |
| 8.8 Exam start flow | ✅ Done |
| 8.9 Network lock overlay | ✅ Done |
| 8.10 Submit confirmation dialog | ✅ Done |
| 8.11 Auto-save draft answers | ⬜ Pending |
| 8.12 End-to-end student flow test | ⬜ Pending |
| **Milestone 8** | 🔄 **~90% Done** |
| 9.1-9.7 Submission Export | ⬜ Pending |
| **Milestone 9** | ⬜ Pending |
| 10.1-10.11 Admin Mode View | ✅ **Done** (mostly complete in MS #7) |
| **Milestone 10** | ✅ **Done** |
| 11.1-11.5 Packaging | ⬜ Pending |
| 12.1-12.7 PyInstaller | ⬜ Pending |
| 13.1-13.5 Installers | ⬜ Pending |
| 14.1-14.5 CI/Smoke Test | ⬜ Pending |

---

## Next Actions

1. **Complete 8.11** - Auto-save draft answers (localStorage/JSON temp file)
2. **Complete 8.12** - End-to-end student flow test
3. **Start 9.1-9.7** - Submission Export
4. **Then 11-14** - Packaging, PyInstaller, Installers, CI
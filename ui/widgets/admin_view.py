"""
Admin View - Collation and grading interface.

Provides tabs for:
- Collation: Input folder, master password, output settings, start collation
- Results: Tree view of checker folders with submission previews
- Settings: Application configuration
"""

from PyQt6.QtWidgets import (
    QWidget, QVBoxLayout, QHBoxLayout, QTabWidget, QLabel,
    QPushButton, QLineEdit, QFileDialog, QSpinBox, QComboBox,
    QGroupBox, QFormLayout, QMessageBox, QProgressBar, QTreeWidget,
    QTreeWidgetItem, QSplitter, QTextEdit, QCheckBox, QFrame,
    QListWidget, QListWidgetItem
)
from PyQt6.QtCore import Qt, pyqtSignal, QThread, QTimer
from PyQt6.QtGui import QFont

from ui.utils.styles import COLORS


class CollationWorker(QThread):
    """Background worker for collation process."""
    
    progress_updated = pyqtSignal(int, str)  # progress %, message
    collation_finished = pyqtSignal(bool, str, dict)  # success, message, result_data
    file_status = pyqtSignal(str, bool, str)  # filename, success, error_message
    
    def __init__(self, input_dir: str, output_dir: str, master_password: str, 
                 num_checkers: int, export_format: str, test_paper_path: str = ""):
        super().__init__()
        self._input_dir = input_dir
        self._output_dir = output_dir
        self._master_password = master_password
        self._num_checkers = num_checkers
        self._export_format = export_format
        self._test_paper_path = test_paper_path
        self._cancelled = False
    
    def cancel(self):
        """Request cancellation."""
        self._cancelled = True
    
    def run(self):
        """Run the collation process."""
        try:
            import dcc_core
            import os
            
            self.progress_updated.emit(5, "Initializing collator...")
            
            if self._cancelled:
                return
            
            # First, scan for .exam files and report status
            exam_files = sorted([f for f in os.listdir(self._input_dir) if f.endswith('.exam')])
            self.progress_updated.emit(10, f"Found {len(exam_files)} .exam file(s): {', '.join(exam_files[:5])}{'...' if len(exam_files) > 5 else ''}")
            
            if not exam_files:
                raise RuntimeError("No .exam files found in input directory")
            
            if self._cancelled:
                return
            
            # Run collator
            self.progress_updated.emit(20, "Decrypting submissions...")
            
            # Use dcc_core Collator
            result = dcc_core.Collator.run(
                input_dir=self._input_dir,
                output_dir=self._output_dir,
                master_password=self._master_password,
                num_checkers=self._num_checkers,
                format=self._export_format,
                test_paper_path=self._test_paper_path
            )
            
            if self._cancelled:
                return
            
            self.progress_updated.emit(90, "Finalizing...")
            
            # Parse result for summary
            result_data = {
                'total_submissions': getattr(result, 'total_submissions', 0),
                'num_checkers': self._num_checkers,
                'output_dir': self._output_dir,
                'format': self._export_format,
            }
            
            self.progress_updated.emit(100, "Collation complete!")
            self.collation_finished.emit(True, "Collation completed successfully", result_data)
            
        except Exception as e:
            import traceback
            error_details = traceback.format_exc()
            self.collation_finished.emit(False, f"Collation failed: {str(e)}", {'error_details': error_details})


class AdminView(QWidget):
    """Main admin interface with tabbed layout."""
    
    # Signals
    back_to_welcome = pyqtSignal()
    
    def __init__(self, parent=None):
        super().__init__(parent)
        self._collation_worker = None
        self._progress_dialog = None
        self._init_ui()
    
    def _init_ui(self) -> None:
        """Initialize the admin view UI."""
        main_layout = QVBoxLayout(self)
        main_layout.setContentsMargins(0, 0, 0, 0)
        main_layout.setSpacing(0)
        
        # Header bar
        header = self._create_header()
        main_layout.addWidget(header)
        
        # Tab widget
        self._tab_widget = QTabWidget()
        self._tab_widget.setDocumentMode(True)
        main_layout.addWidget(self._tab_widget, 1)
        
        # Create tabs
        self._collation_tab = self._create_collation_tab()
        self._distribution_tab = self._create_distribution_tab()
        self._results_tab = self._create_results_tab()
        self._settings_tab = self._create_settings_tab()
        
        self._tab_widget.addTab(self._collation_tab, "Collation")
        self._tab_widget.addTab(self._distribution_tab, "Distribution")
        self._tab_widget.addTab(self._results_tab, "Results")
        self._tab_widget.addTab(self._settings_tab, "Settings")
        
        # Connect tab change signal
        self._tab_widget.currentChanged.connect(self._on_tab_changed)
    
    def _create_header(self) -> QWidget:
        """Create header bar with title and back button."""
        header = QFrame()
        header.setProperty("card", True)
        header.setFixedHeight(64)
        layout = QHBoxLayout(header)
        layout.setContentsMargins(24, 8, 24, 8)
        layout.setSpacing(16)
        
        # Back button
        self._btn_back = QPushButton("← Back")
        self._btn_back.setMinimumSize(100, 40)
        self._btn_back.clicked.connect(self.back_to_welcome.emit)
        layout.addWidget(self._btn_back)
        
        # Title
        title = QLabel("Admin Mode - Collation & Grading")
        title.setProperty("heading", True)
        title.setStyleSheet("font-size: 20px;")
        layout.addWidget(title)
        
        layout.addStretch()
        
        # Status indicator
        self._status_label = QLabel("Ready")
        self._status_label.setProperty("muted", True)
        layout.addWidget(self._status_label)
        
        return header
    
    def _create_collation_tab(self) -> QWidget:
        """Create the collation configuration tab."""
        tab = QWidget()
        layout = QVBoxLayout(tab)
        layout.setContentsMargins(24, 24, 24, 24)
        layout.setSpacing(20)
        
        # Input folder group
        input_group = QGroupBox("Input Submissions")
        input_group.setProperty("card", True)
        input_layout = QFormLayout(input_group)
        input_layout.setSpacing(12)
        input_layout.setContentsMargins(16, 16, 16, 16)
        
        # Input folder picker
        input_folder_layout = QHBoxLayout()
        self._input_folder_edit = QLineEdit()
        self._input_folder_edit.setPlaceholderText("Select folder containing .exam files...")
        self._input_folder_edit.setReadOnly(True)
        input_folder_layout.addWidget(self._input_folder_edit, 1)
        
        self._btn_browse_input = QPushButton("Browse...")
        self._btn_browse_input.setMinimumWidth(100)
        self._btn_browse_input.clicked.connect(self._browse_input_folder)
        input_folder_layout.addWidget(self._btn_browse_input)
        
        input_layout.addRow("Submissions Folder:", input_folder_layout)
        
        # Exam files list
        self._exam_files_list = QListWidget()
        self._exam_files_list.setMinimumHeight(120)
        self._exam_files_list.setMaximumHeight(200)
        self._exam_files_list.setAlternatingRowColors(True)
        self._exam_files_list.setVerticalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAsNeeded)
        self._exam_files_list.setHorizontalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAsNeeded)
        self._exam_files_list.setStyleSheet("""
            QListWidget {
                border: 1px solid #374151;
                border-radius: 6px;
                background-color: #1f2937;
                font-family: monospace;
                font-size: 12px;
            }
            QListWidget::item {
                padding: 6px 8px;
                border-bottom: 1px solid #374151;
            }
            QListWidget::item:alternate {
                background-color: #111827;
            }
            QListWidget::item:selected {
                background-color: #3b82f6;
                color: white;
            }
            QScrollBar:vertical {
                border: none;
                background: #1f2937;
                width: 8px;
                margin: 0px;
            }
            QScrollBar::handle:vertical {
                background: #4b5563;
                min-height: 20px;
                border-radius: 4px;
            }
            QScrollBar::handle:vertical:hover {
                background: #6b7280;
            }
            QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
                height: 0px;
            }
        """)
        self._exam_files_list.setToolTip("Double-click to refresh")
        self._exam_files_list.itemDoubleClicked.connect(self._refresh_exam_files)
        input_layout.addRow("Found .exam files:", self._exam_files_list)
        
        # Decryption password
        self._master_password_edit = QLineEdit()
        self._master_password_edit.setPlaceholderText("Enter the password used by students when submitting...")
        self._master_password_edit.setEchoMode(QLineEdit.EchoMode.Password)
        self._master_password_edit.setMinimumHeight(40)
        input_layout.addRow("Decryption Password:", self._master_password_edit)
        
        # Hint label
        hint_label = QLabel("This must match the password students used when encrypting their submissions.")
        hint_label.setProperty("muted", True)
        hint_label.setWordWrap(True)
        hint_label.setStyleSheet("font-size: 11px;")
        input_layout.addRow("", hint_label)
        
        # Show password checkbox
        self._chk_show_password = QCheckBox("Show password")
        self._chk_show_password.toggled.connect(self._toggle_password_visibility)
        input_layout.addRow("", self._chk_show_password)
        
        layout.addWidget(input_group)
        
        # Output settings group
        output_group = QGroupBox("Output Configuration")
        output_group.setProperty("card", True)
        output_layout = QFormLayout(output_group)
        output_layout.setSpacing(12)
        output_layout.setContentsMargins(16, 16, 16, 16)
        
        # Output folder picker
        output_folder_layout = QHBoxLayout()
        self._output_folder_edit = QLineEdit()
        self._output_folder_edit.setPlaceholderText("Select output folder for checker bundles...")
        self._output_folder_edit.setReadOnly(True)
        output_folder_layout.addWidget(self._output_folder_edit, 1)
        
        self._btn_browse_output = QPushButton("Browse...")
        self._btn_browse_output.setMinimumWidth(100)
        self._btn_browse_output.clicked.connect(self._browse_output_folder)
        output_folder_layout.addWidget(self._btn_browse_output)
        
        output_layout.addRow("Output Folder:", output_folder_layout)
        
        # Number of checkers
        self._checkers_spin = QSpinBox()
        self._checkers_spin.setRange(1, 2**31 - 1)
        self._checkers_spin.setValue(1)
        self._checkers_spin.setMinimumHeight(40)
        self._checkers_spin.setToolTip("Number of human checkers to divide submissions among")
        output_layout.addRow("Number of Checkers:", self._checkers_spin)
        
        # Export format
        self._format_combo = QComboBox()
        self._format_combo.addItems(["HTML Only"])
        self._format_combo.setMinimumHeight(40)
        output_layout.addRow("Export Format:", self._format_combo)
        
        layout.addWidget(output_group)
        
        # Test Paper for Detailed HTML Export (Required)
        test_paper_group = QGroupBox("Test Paper for Grading (Required)")
        test_paper_group.setProperty("card", True)
        test_paper_layout = QFormLayout(test_paper_group)
        test_paper_layout.setSpacing(12)
        test_paper_layout.setContentsMargins(16, 16, 16, 16)
        
        # Test paper YAML file picker
        test_paper_layout_row = QHBoxLayout()
        self._test_paper_edit = QLineEdit()
        self._test_paper_edit.setPlaceholderText("Select question paper YAML for detailed HTML with questions, answers, and scoring...")
        self._test_paper_edit.setReadOnly(True)
        test_paper_layout_row.addWidget(self._test_paper_edit, 1)
        
        self._btn_browse_test_paper = QPushButton("Browse...")
        self._btn_browse_test_paper.setMinimumWidth(100)
        self._btn_browse_test_paper.clicked.connect(self._browse_test_paper)
        test_paper_layout_row.addWidget(self._btn_browse_test_paper)
        
        test_paper_layout.addRow("Question Paper (YAML):", test_paper_layout_row)
        
        # Hint label
        test_paper_hint = QLabel("Required: Provides question text, answer keys, and auto-grading in HTML output. Enables per-student HTML files with scoring inputs.")
        test_paper_hint.setProperty("muted", True)
        test_paper_hint.setWordWrap(True)
        test_paper_hint.setStyleSheet("font-size: 11px;")
        test_paper_layout.addRow("", test_paper_hint)
        
        layout.addWidget(test_paper_group)
        
        # Action buttons
        btn_layout = QHBoxLayout()
        btn_layout.setSpacing(12)
        
        btn_layout.addStretch()
        
        self._btn_clear = QPushButton("Clear Form")
        self._btn_clear.setMinimumSize(120, 44)
        self._btn_clear.clicked.connect(self._clear_form)
        btn_layout.addWidget(self._btn_clear)
        
        self._btn_start_collation = QPushButton("Start Collation")
        self._btn_start_collation.setProperty("primary", True)
        self._btn_start_collation.setMinimumSize(160, 44)
        self._btn_start_collation.clicked.connect(self._start_collation)
        btn_layout.addWidget(self._btn_start_collation)
        
        layout.addLayout(btn_layout)
        layout.addStretch()
        
        return tab

    def _create_distribution_tab(self) -> QWidget:
        """Create the distribution tab for encrypting/decrypting question papers."""
        tab = QWidget()
        layout = QVBoxLayout(tab)
        layout.setContentsMargins(24, 24, 24, 24)
        layout.setSpacing(20)
        
        # === Encrypt Question Paper Section ===
        encrypt_group = QGroupBox("Encrypt Question Paper")
        encrypt_group.setProperty("card", True)
        encrypt_layout = QFormLayout(encrypt_group)
        encrypt_layout.setSpacing(12)
        encrypt_layout.setContentsMargins(16, 16, 16, 16)
        
        # Input YAML file picker
        encrypt_input_layout = QHBoxLayout()
        self._encrypt_input_edit = QLineEdit()
        self._encrypt_input_edit.setPlaceholderText("Select question paper YAML file...")
        self._encrypt_input_edit.setReadOnly(True)
        encrypt_input_layout.addWidget(self._encrypt_input_edit, 1)
        
        self._btn_browse_encrypt_input = QPushButton("Browse...")
        self._btn_browse_encrypt_input.setMinimumWidth(100)
        self._btn_browse_encrypt_input.clicked.connect(self._browse_encrypt_input)
        encrypt_input_layout.addWidget(self._btn_browse_encrypt_input)
        
        encrypt_layout.addRow("Question Paper (YAML):", encrypt_input_layout)
        
        # Encryption password
        self._encrypt_password_edit = QLineEdit()
        self._encrypt_password_edit.setPlaceholderText("Enter password to encrypt the question paper...")
        self._encrypt_password_edit.setEchoMode(QLineEdit.EchoMode.Password)
        self._encrypt_password_edit.setMinimumHeight(40)
        encrypt_layout.addRow("Encryption Password:", self._encrypt_password_edit)
        
        # Show password checkbox
        self._chk_show_encrypt_password = QCheckBox("Show password")
        self._chk_show_encrypt_password.toggled.connect(self._toggle_encrypt_password_visibility)
        encrypt_layout.addRow("", self._chk_show_encrypt_password)
        
        # Output file picker
        encrypt_output_layout = QHBoxLayout()
        self._encrypt_output_edit = QLineEdit()
        self._encrypt_output_edit.setPlaceholderText("Select output location for encrypted file...")
        self._encrypt_output_edit.setReadOnly(True)
        encrypt_output_layout.addWidget(self._encrypt_output_edit, 1)
        
        self._btn_browse_encrypt_output = QPushButton("Browse...")
        self._btn_browse_encrypt_output.setMinimumWidth(100)
        self._btn_browse_encrypt_output.clicked.connect(self._browse_encrypt_output)
        encrypt_output_layout.addWidget(self._btn_browse_encrypt_output)
        
        encrypt_layout.addRow("Output File (.enc):", encrypt_output_layout)
        
        # Encrypt button
        encrypt_btn_layout = QHBoxLayout()
        encrypt_btn_layout.addStretch()
        
        self._btn_encrypt = QPushButton("Encrypt & Save")
        self._btn_encrypt.setProperty("primary", True)
        self._btn_encrypt.setMinimumSize(160, 44)
        self._btn_encrypt.clicked.connect(self._encrypt_question_paper)
        encrypt_btn_layout.addWidget(self._btn_encrypt)
        
        encrypt_layout.addRow("", encrypt_btn_layout)
        
        # Status label
        self._encrypt_status_label = QLabel("")
        self._encrypt_status_label.setProperty("muted", True)
        self._encrypt_status_label.setWordWrap(True)
        self._encrypt_status_label.setStyleSheet("font-size: 11px;")
        encrypt_layout.addRow("", self._encrypt_status_label)
        
        layout.addWidget(encrypt_group)
        
        # === Decrypt Question Paper Section ===
        decrypt_group = QGroupBox("Decrypt Question Paper (for testing)")
        decrypt_group.setProperty("card", True)
        decrypt_layout = QFormLayout(decrypt_group)
        decrypt_layout.setSpacing(12)
        decrypt_layout.setContentsMargins(16, 16, 16, 16)
        
        # Input encrypted file picker
        decrypt_input_layout = QHBoxLayout()
        self._decrypt_input_edit = QLineEdit()
        self._decrypt_input_edit.setPlaceholderText("Select encrypted question paper (.enc)...")
        self._decrypt_input_edit.setReadOnly(True)
        decrypt_input_layout.addWidget(self._decrypt_input_edit, 1)
        
        self._btn_browse_decrypt_input = QPushButton("Browse...")
        self._btn_browse_decrypt_input.setMinimumWidth(100)
        self._btn_browse_decrypt_input.clicked.connect(self._browse_decrypt_input)
        decrypt_input_layout.addWidget(self._btn_browse_decrypt_input)
        
        decrypt_layout.addRow("Encrypted File:", decrypt_input_layout)
        
        # Decryption password
        self._decrypt_password_edit = QLineEdit()
        self._decrypt_password_edit.setPlaceholderText("Enter password to decrypt...")
        self._decrypt_password_edit.setEchoMode(QLineEdit.EchoMode.Password)
        self._decrypt_password_edit.setMinimumHeight(40)
        decrypt_layout.addRow("Decryption Password:", self._decrypt_password_edit)
        
        # Show password checkbox
        self._chk_show_decrypt_password = QCheckBox("Show password")
        self._chk_show_decrypt_password.toggled.connect(self._toggle_decrypt_password_visibility)
        decrypt_layout.addRow("", self._chk_show_decrypt_password)
        
        # Output file picker
        decrypt_output_layout = QHBoxLayout()
        self._decrypt_output_edit = QLineEdit()
        self._decrypt_output_edit.setPlaceholderText("Select output location for decrypted YAML...")
        self._decrypt_output_edit.setReadOnly(True)
        decrypt_output_layout.addWidget(self._decrypt_output_edit, 1)
        
        self._btn_browse_decrypt_output = QPushButton("Browse...")
        self._btn_browse_decrypt_output.setMinimumWidth(100)
        self._btn_browse_decrypt_output.clicked.connect(self._browse_decrypt_output)
        decrypt_output_layout.addWidget(self._btn_browse_decrypt_output)
        
        decrypt_layout.addRow("Output File (.yaml):", decrypt_output_layout)
        
        # Decrypt button
        decrypt_btn_layout = QHBoxLayout()
        decrypt_btn_layout.addStretch()
        
        self._btn_decrypt = QPushButton("Decrypt & Save")
        self._btn_decrypt.setProperty("primary", True)
        self._btn_decrypt.setMinimumSize(160, 44)
        self._btn_decrypt.clicked.connect(self._decrypt_question_paper)
        decrypt_btn_layout.addWidget(self._btn_decrypt)
        
        decrypt_layout.addRow("", decrypt_btn_layout)
        
        # Status label
        self._decrypt_status_label = QLabel("")
        self._decrypt_status_label.setProperty("muted", True)
        self._decrypt_status_label.setWordWrap(True)
        self._decrypt_status_label.setStyleSheet("font-size: 11px;")
        decrypt_layout.addRow("", self._decrypt_status_label)
        
        layout.addWidget(decrypt_group)
        layout.addStretch()
        
        return tab
    
    def _create_results_tab(self) -> QWidget:
        """Create the results viewer tab."""
        tab = QWidget()
        layout = QVBoxLayout(tab)
        layout.setContentsMargins(24, 24, 24, 24)
        layout.setSpacing(16)
        
        # Toolbar
        toolbar = QHBoxLayout()
        toolbar.setSpacing(12)
        
        self._btn_refresh_results = QPushButton("Refresh")
        self._btn_refresh_results.setMinimumWidth(100)
        self._btn_refresh_results.clicked.connect(self._refresh_results)
        toolbar.addWidget(self._btn_refresh_results)
        
        self._btn_open_output_folder = QPushButton("Open Output Folder")
        self._btn_open_output_folder.setMinimumWidth(140)
        self._btn_open_output_folder.clicked.connect(self._open_output_folder)
        toolbar.addWidget(self._btn_open_output_folder)
        
        toolbar.addStretch()
        
        # Last collation info
        self._last_collation_label = QLabel("No collation run yet")
        self._last_collation_label.setProperty("muted", True)
        toolbar.addWidget(self._last_collation_label)
        
        layout.addLayout(toolbar)
        
        # Splitter for tree view and preview
        splitter = QSplitter(Qt.Orientation.Horizontal)
        splitter.setChildrenCollapsible(False)
        
        # Left: Checker tree view
        self._tree_widget = QTreeWidget()
        self._tree_widget.setHeaderLabels(["Checker / File", "Details"])
        self._tree_widget.setColumnWidth(0, 300)
        self._tree_widget.itemClicked.connect(self._on_tree_item_clicked)
        splitter.addWidget(self._tree_widget)
        
        # Right: Preview pane
        self._preview_pane = QTextEdit()
        self._preview_pane.setReadOnly(True)
        self._preview_pane.setPlaceholderText("Select a file from the tree to preview...")
        self._preview_pane.setFont(QFont("Monospace", 10))
        splitter.addWidget(self._preview_pane)
        
        splitter.setSizes([400, 500])
        layout.addWidget(splitter, 1)
        
        return tab
    
    def _create_settings_tab(self) -> QWidget:
        """Create the settings tab."""
        tab = QWidget()
        layout = QVBoxLayout(tab)
        layout.setContentsMargins(24, 24, 24, 24)
        layout.setSpacing(20)
        
        # General settings
        general_group = QGroupBox("General")
        general_group.setProperty("card", True)
        general_layout = QFormLayout(general_group)
        general_layout.setSpacing(12)
        general_layout.setContentsMargins(16, 16, 16, 16)
        
        # Default checkers
        self._default_checkers_spin = QSpinBox()
        self._default_checkers_spin.setRange(1, 20)
        self._default_checkers_spin.setValue(3)
        self._default_checkers_spin.setMinimumHeight(40)
        general_layout.addRow("Default Checkers:", self._default_checkers_spin)
        
        # Default export format
        self._default_format_combo = QComboBox()
        self._default_format_combo.addItems(["HTML Only"])
        self._default_format_combo.setMinimumHeight(40)
        general_layout.addRow("Default Export Format:", self._default_format_combo)
        
        # Auto-open output folder
        self._chk_auto_open = QCheckBox("Automatically open output folder after collation")
        self._chk_auto_open.setChecked(True)
        general_layout.addRow("", self._chk_auto_open)
        
        # Confirm before overwriting
        self._chk_confirm_overwrite = QCheckBox("Confirm before overwriting existing output")
        self._chk_confirm_overwrite.setChecked(True)
        general_layout.addRow("", self._chk_confirm_overwrite)
        
        layout.addWidget(general_group)
        
        # Network settings
        network_group = QGroupBox("Network")
        network_group.setProperty("card", True)
        network_layout = QFormLayout(network_group)
        network_layout.setSpacing(12)
        network_layout.setContentsMargins(16, 16, 16, 16)
        
        self._chk_enforce_offline = QCheckBox("Enforce network isolation during admin operations")
        self._chk_enforce_offline.setChecked(False)
        self._chk_enforce_offline.setToolTip("Require network to be disabled even for admin collation")
        network_layout.addRow("", self._chk_enforce_offline)
        
        layout.addWidget(network_group)
        
        # Save settings button
        btn_layout = QHBoxLayout()
        btn_layout.addStretch()
        
        self._btn_save_settings = QPushButton("Save Settings")
        self._btn_save_settings.setProperty("primary", True)
        self._btn_save_settings.setMinimumSize(140, 44)
        self._btn_save_settings.clicked.connect(self._save_settings)
        btn_layout.addWidget(self._btn_save_settings)
        
        layout.addLayout(btn_layout)
        layout.addStretch()
        
        return tab
    
    # --- Event Handlers ---
    
    def _on_tab_changed(self, index: int) -> None:
        """Handle tab change."""
        tab_names = ["Collation", "Distribution", "Results", "Settings"]
        self._status_label.setText(f"Viewing: {tab_names[index]}")
    
    def _browse_input_folder(self) -> None:
        """Browse for input submissions folder."""
        folder = QFileDialog.getExistingDirectory(
            self, "Select Submissions Folder", "", 
            QFileDialog.Option.ShowDirsOnly | QFileDialog.Option.DontResolveSymlinks
        )
        if folder:
            self._input_folder_edit.setText(folder)
            # Auto-set output folder if empty
            if not self._output_folder_edit.text():
                self._output_folder_edit.setText(folder + "_output")
            # Refresh exam files list
            self._refresh_exam_files()
    
    def _refresh_exam_files(self) -> None:
        """Refresh the list of .exam files in the input folder."""
        self._exam_files_list.clear()
        folder = self._input_folder_edit.text().strip()
        if not folder:
            return
        
        import os
        try:
            if os.path.exists(folder):
                exam_files = sorted([f for f in os.listdir(folder) if f.endswith('.exam')])
                if exam_files:
                    for filename in exam_files:
                        filepath = os.path.join(folder, filename)
                        size = os.path.getsize(filepath)
                        size_str = self._format_file_size(size)
                        item = QListWidgetItem(f"{filename}  ({size_str})")
                        item.setData(Qt.ItemDataRole.UserRole, filepath)
                        item.setToolTip(f"Path: {filepath}\nSize: {size_str}")
                        self._exam_files_list.addItem(item)
                    self._status_label.setText(f"Found {len(exam_files)} .exam file(s)")
                else:
                    item = QListWidgetItem("No .exam files found")
                    item.setFlags(item.flags() & ~Qt.ItemFlag.ItemIsEnabled)
                    item.setForeground(Qt.GlobalColor.gray)
                    self._exam_files_list.addItem(item)
                    self._status_label.setText("No .exam files found in selected folder")
            else:
                item = QListWidgetItem("Folder does not exist")
                item.setFlags(item.flags() & ~Qt.ItemFlag.ItemIsEnabled)
                item.setForeground(Qt.GlobalColor.red)
                self._exam_files_list.addItem(item)
        except Exception as e:
            item = QListWidgetItem(f"Error reading folder: {str(e)}")
            item.setFlags(item.flags() & ~Qt.ItemFlag.ItemIsEnabled)
            item.setForeground(Qt.GlobalColor.red)
            self._exam_files_list.addItem(item)
    
    def _browse_output_folder(self) -> None:
        """Browse for output folder."""
        folder = QFileDialog.getExistingDirectory(
            self, "Select Output Folder", "",
            QFileDialog.Option.ShowDirsOnly | QFileDialog.Option.DontResolveSymlinks
        )
        if folder:
            self._output_folder_edit.setText(folder)
    
    def _toggle_password_visibility(self, checked: bool) -> None:
        """Toggle password field visibility."""
        if checked:
            self._master_password_edit.setEchoMode(QLineEdit.EchoMode.Normal)
        else:
            self._master_password_edit.setEchoMode(QLineEdit.EchoMode.Password)
    
    def _browse_test_paper(self) -> None:
        """Browse for question paper YAML file for detailed HTML export."""
        file_path, _ = QFileDialog.getOpenFileName(
            self, "Select Question Paper YAML", "", "YAML Files (*.yaml *.yml)"
        )
        if file_path:
            self._test_paper_edit.setText(file_path)
            self._status_label.setText(f"Test paper selected: {file_path}")
    
    # --- Distribution Tab Event Handlers ---
    
    def _browse_encrypt_input(self) -> None:
        """Browse for question paper YAML file to encrypt."""
        file_path, _ = QFileDialog.getOpenFileName(
            self, "Select Question Paper", "", "YAML Files (*.yaml *.yml)"
        )
        if file_path:
            self._encrypt_input_edit.setText(file_path)
            # Auto-suggest output filename
            import os
            base = os.path.splitext(file_path)[0]
            if not self._encrypt_output_edit.text():
                self._encrypt_output_edit.setText(base + ".enc")
            self._encrypt_status_label.setText("")
    
    def _browse_encrypt_output(self) -> None:
        """Browse for output encrypted file location."""
        file_path, _ = QFileDialog.getSaveFileName(
            self, "Save Encrypted File", "", "Encrypted Files (*.enc *.encrypted)"
        )
        if file_path:
            self._encrypt_output_edit.setText(file_path)
            self._encrypt_status_label.setText("")
    
    def _toggle_encrypt_password_visibility(self, checked: bool) -> None:
        """Toggle encrypt password field visibility."""
        if checked:
            self._encrypt_password_edit.setEchoMode(QLineEdit.EchoMode.Normal)
        else:
            self._encrypt_password_edit.setEchoMode(QLineEdit.EchoMode.Password)
    
    def _browse_decrypt_input(self) -> None:
        """Browse for encrypted file to decrypt."""
        file_path, _ = QFileDialog.getOpenFileName(
            self, "Select Encrypted File", "", "Encrypted Files (*.enc *.encrypted)"
        )
        if file_path:
            self._decrypt_input_edit.setText(file_path)
            # Auto-suggest output filename
            import os
            base = os.path.splitext(file_path)[0]
            if base.endswith('.enc'):
                base = base[:-4]
            if not self._decrypt_output_edit.text():
                self._decrypt_output_edit.setText(base + "_decrypted.yaml")
            self._decrypt_status_label.setText("")
    
    def _browse_decrypt_output(self) -> None:
        """Browse for output decrypted YAML file location."""
        file_path, _ = QFileDialog.getSaveFileName(
            self, "Save Decrypted File", "", "YAML Files (*.yaml *.yml)"
        )
        if file_path:
            self._decrypt_output_edit.setText(file_path)
            self._decrypt_status_label.setText("")
    
    def _toggle_decrypt_password_visibility(self, checked: bool) -> None:
        """Toggle decrypt password field visibility."""
        if checked:
            self._decrypt_password_edit.setEchoMode(QLineEdit.EchoMode.Normal)
        else:
            self._decrypt_password_edit.setEchoMode(QLineEdit.EchoMode.Password)
    
    def _encrypt_question_paper(self) -> None:
        """Encrypt the question paper YAML file."""
        # Validate inputs
        input_path = self._encrypt_input_edit.text().strip()
        password = self._encrypt_password_edit.text()
        output_path = self._encrypt_output_edit.text().strip()
        
        if not input_path:
            self._encrypt_status_label.setText("Error: Please select a question paper YAML file")
            self._encrypt_status_label.setStyleSheet("color: #ef4444; font-size: 11px;")
            return
        
        if not password:
            self._encrypt_status_label.setText("Error: Please enter an encryption password")
            self._encrypt_status_label.setStyleSheet("color: #ef4444; font-size: 11px;")
            return
        
        if not output_path:
            self._encrypt_status_label.setText("Error: Please select an output file location")
            self._encrypt_status_label.setStyleSheet("color: #ef4444; font-size: 11px;")
            return
        
        import os
        if not os.path.exists(input_path):
            self._encrypt_status_label.setText("Error: Input file does not exist")
            self._encrypt_status_label.setStyleSheet("color: #ef4444; font-size: 11px;")
            return
        
        # Disable button during encryption
        self._btn_encrypt.setEnabled(False)
        self._btn_encrypt.setText("Encrypting...")
        self._encrypt_status_label.setText("Encrypting...")
        self._encrypt_status_label.setStyleSheet("color: #f97316; font-size: 11px;")
        
        try:
            import dcc_core
            dcc_core.CryptoEngine.encrypt_file(input_path, output_path, password)
            
            # Success
            file_size = os.path.getsize(output_path)
            size_str = self._format_file_size(file_size)
            self._encrypt_status_label.setText(
                f"Success! Encrypted file saved: {output_path} ({size_str})"
            )
            self._encrypt_status_label.setStyleSheet("color: #22c55e; font-size: 11px;")
            
        except Exception as e:
            self._encrypt_status_label.setText(f"Error: {str(e)}")
            self._encrypt_status_label.setStyleSheet("color: #ef4444; font-size: 11px;")
        finally:
            self._btn_encrypt.setEnabled(True)
            self._btn_encrypt.setText("Encrypt & Save")
    
    def _decrypt_question_paper(self) -> None:
        """Decrypt the encrypted question paper file."""
        # Validate inputs
        input_path = self._decrypt_input_edit.text().strip()
        password = self._decrypt_password_edit.text()
        output_path = self._decrypt_output_edit.text().strip()
        
        if not input_path:
            self._decrypt_status_label.setText("Error: Please select an encrypted file")
            self._decrypt_status_label.setStyleSheet("color: #ef4444; font-size: 11px;")
            return
        
        if not password:
            self._decrypt_status_label.setText("Error: Please enter a decryption password")
            self._decrypt_status_label.setStyleSheet("color: #ef4444; font-size: 11px;")
            return
        
        if not output_path:
            self._decrypt_status_label.setText("Error: Please select an output file location")
            self._decrypt_status_label.setStyleSheet("color: #ef4444; font-size: 11px;")
            return
        
        import os
        if not os.path.exists(input_path):
            self._decrypt_status_label.setText("Error: Input file does not exist")
            self._decrypt_status_label.setStyleSheet("color: #ef4444; font-size: 11px;")
            return
        
        # Disable button during decryption
        self._btn_decrypt.setEnabled(False)
        self._btn_decrypt.setText("Decrypting...")
        self._decrypt_status_label.setText("Decrypting...")
        self._decrypt_status_label.setStyleSheet("color: #f97316; font-size: 11px;")
        
        try:
            import dcc_core
            dcc_core.CryptoEngine.decrypt_file(input_path, output_path, password)
            
            # Success
            file_size = os.path.getsize(output_path)
            size_str = self._format_file_size(file_size)
            self._decrypt_status_label.setText(
                f"Success! Decrypted file saved: {output_path} ({size_str})"
            )
            self._decrypt_status_label.setStyleSheet("color: #22c55e; font-size: 11px;")
            
        except Exception as e:
            self._decrypt_status_label.setText(f"Error: {str(e)}")
            self._decrypt_status_label.setStyleSheet("color: #ef4444; font-size: 11px;")
        finally:
            self._btn_decrypt.setEnabled(True)
            self._btn_decrypt.setText("Decrypt & Save")
    
    def _clear_form(self) -> None:
        """Clear the collation form."""
        self._input_folder_edit.clear()
        self._output_folder_edit.clear()
        self._master_password_edit.clear()
        self._test_paper_edit.clear()
        self._checkers_spin.setValue(1)
        self._format_combo.setCurrentIndex(0)
        self._exam_files_list.clear()
        self._status_label.setText("Form cleared")
    
    def _validate_collation_inputs(self) -> tuple[bool, str]:
        """Validate collation form inputs."""
        if not self._input_folder_edit.text().strip():
            return False, "Please select an input folder containing .exam files"
        
        if not self._master_password_edit.text():
            return False, "Please enter the master decryption password"
        
        if not self._output_folder_edit.text().strip():
            return False, "Please select an output folder"
        
        import os
        if not os.path.exists(self._input_folder_edit.text()):
            return False, "Input folder does not exist"
        
        if not os.path.exists(self._output_folder_edit.text()):
            # Try to create it
            try:
                os.makedirs(self._output_folder_edit.text(), exist_ok=True)
            except Exception as e:
                return False, f"Cannot create output folder: {str(e)}"
        
        # Check for .exam files
        exam_files = [f for f in os.listdir(self._input_folder_edit.text()) if f.endswith('.exam')]
        if not exam_files:
            return False, "No .exam files found in input folder"
        
        # Validate test paper (required for grading)
        test_paper_path = self._test_paper_edit.text().strip()
        if not test_paper_path:
            return False, "Please select a question paper YAML file for grading"
        
        if not os.path.exists(test_paper_path):
            return False, "Selected question paper YAML file does not exist"
        
        return True, ""
    
    def _start_collation(self) -> None:
        """Start the collation process in background."""
        # Validate inputs
        valid, msg = self._validate_collation_inputs()
        if not valid:
            QMessageBox.warning(self, "Validation Error", msg)
            return
        
        # Disable form during collation
        self._set_collation_form_enabled(False)
        
        # Create progress dialog
        self._progress_dialog = QProgressBar(self)
        self._progress_dialog.setRange(0, 100)
        self._progress_dialog.setValue(0)
        self._progress_dialog.setFormat("Starting collation... %p%")
        self._progress_dialog.setMinimumWidth(400)
        self._progress_dialog.setMinimumHeight(30)
        
        
        
        self._collation_worker = CollationWorker(
            input_dir=self._input_folder_edit.text(),
            output_dir=self._output_folder_edit.text(),
            master_password=self._master_password_edit.text(),
            num_checkers=self._checkers_spin.value(),
            export_format="html",
            test_paper_path=self._test_paper_edit.text().strip()
        )
        
        self._collation_worker.progress_updated.connect(self._on_collation_progress)
        self._collation_worker.collation_finished.connect(self._on_collation_finished)
        self._collation_worker.start()
        
        self._status_label.setText("Collation in progress...")
    
    def _on_collation_progress(self, progress: int, message: str) -> None:
        """Update progress dialog."""
        if self._progress_dialog:
            self._progress_dialog.setValue(progress)
            self._progress_dialog.setFormat(f"{message} %p%")
    
    def _on_collation_finished(self, success: bool, message: str, result_data: dict) -> None:
        """Handle collation completion."""
        # Clean up
        self._set_collation_form_enabled(True)
        
        if self._progress_dialog:
            self._progress_dialog.deleteLater()
            self._progress_dialog = None
        
        # Use deleteLater to ensure worker is deleted after thread fully stops
        if self._collation_worker:
            self._collation_worker.deleteLater()
            self._collation_worker = None
        
        if success:
            QMessageBox.information(self, "Collation Complete", message)
            self._status_label.setText("Collation completed successfully")
            
            # Update results tab
            self._populate_results_tree(result_data)
            
            # Switch to results tab (index 2 after adding Distribution tab)
            self._tab_widget.setCurrentIndex(2)
            
            # Auto-open output folder if enabled
            if self._chk_auto_open.isChecked():
                self._open_output_folder()
        else:
            # Show detailed error dialog
            error_details = result_data.get('error_details', '')
            if error_details:
                # Create a detailed error dialog with scrollable text
                from PyQt6.QtWidgets import QDialog, QVBoxLayout, QTextEdit, QPushButton, QHBoxLayout
                detail_dialog = QDialog(self)
                detail_dialog.setWindowTitle("Collation Failed - Details")
                detail_dialog.setMinimumSize(600, 400)
                detail_layout = QVBoxLayout(detail_dialog)
                
                detail_label = QLabel(message)
                detail_label.setWordWrap(True)
                detail_layout.addWidget(detail_label)
                
                detail_text = QTextEdit()
                detail_text.setPlainText(error_details)
                detail_text.setReadOnly(True)
                detail_text.setFont(QFont("Monospace", 9))
                detail_layout.addWidget(detail_text)
                
                btn_layout = QHBoxLayout()
                btn_layout.addStretch()
                close_btn = QPushButton("Close")
                close_btn.clicked.connect(detail_dialog.accept)
                btn_layout.addWidget(close_btn)
                detail_layout.addLayout(btn_layout)
                
                detail_dialog.exec()
            else:
                QMessageBox.critical(self, "Collation Failed", message)
            self._status_label.setText("Collation failed")
    
    def _set_collation_form_enabled(self, enabled: bool) -> None:
        """Enable/disable collation form controls."""
        self._input_folder_edit.setEnabled(enabled)
        self._btn_browse_input.setEnabled(enabled)
        self._master_password_edit.setEnabled(enabled)
        self._chk_show_password.setEnabled(enabled)
        self._output_folder_edit.setEnabled(enabled)
        self._btn_browse_output.setEnabled(enabled)
        self._checkers_spin.setEnabled(enabled)
        self._format_combo.setEnabled(enabled)
        self._btn_clear.setEnabled(enabled)
        self._btn_start_collation.setEnabled(enabled)
        self._btn_start_collation.setText("Start Collation" if enabled else "Running...")
    
    def _refresh_results(self) -> None:
        """Refresh the results tree view."""
        output_dir = self._output_folder_edit.text()
        if output_dir:
            import os
            if os.path.exists(output_dir):
                self._populate_results_tree_from_disk(output_dir)
            else:
                self._tree_widget.clear()
                self._last_collation_label.setText("Output folder not found")
        else:
            self._tree_widget.clear()
            self._last_collation_label.setText("No output folder configured")
    
    def _populate_results_tree(self, result_data: dict) -> None:
        """Populate tree from collation result data."""
        self._tree_widget.clear()
        
        output_dir = result_data.get('output_dir', '')
        total_submissions = result_data.get('total_submissions', 0)
        num_checkers = result_data.get('num_checkers', 0)
        
        self._last_collation_label.setText(
            f"Last collation: {total_submissions} submissions → {num_checkers} checkers"
        )
        
        if output_dir:
            self._populate_results_tree_from_disk(output_dir)
    
    def _populate_results_tree_from_disk(self, output_dir: str) -> None:
        """Populate tree by scanning output directory."""
        self._tree_widget.clear()
        
        import os
        import json
        
        try:
            # Look for Checker_N folders
            checker_dirs = sorted([
                d for d in os.listdir(output_dir) 
                if d.startswith("Checker_") and os.path.isdir(os.path.join(output_dir, d))
            ])
            
            if not checker_dirs:
                # Check for manifest.json
                manifest_path = os.path.join(output_dir, "manifest.json")
                if os.path.exists(manifest_path):
                    with open(manifest_path, 'r') as f:
                        manifest = json.load(f)
                    
                    for checker_info in manifest.get('checkers', []):
                        checker_name = checker_info.get('folder', '')
                        checker_path = os.path.join(output_dir, checker_name)
                        self._add_checker_to_tree(checker_name, checker_path, checker_info)
                return
            
            for checker_dir in checker_dirs:
                checker_path = os.path.join(output_dir, checker_dir)
                self._add_checker_to_tree(checker_dir, checker_path, {})
                
        except Exception as e:
            self._tree_widget.clear()
            error_item = QTreeWidgetItem(["Error loading results", str(e)])
            self._tree_widget.addTopLevelItem(error_item)
    
    def _add_checker_to_tree(self, checker_name: str, checker_path: str, checker_info: dict) -> None:
        """Add a checker folder to the tree."""
        import os
        
        checker_item = QTreeWidgetItem([checker_name, ""])
        checker_item.setData(0, Qt.ItemDataRole.UserRole, checker_path)
        self._tree_widget.addTopLevelItem(checker_item)
        
        # Add files in checker folder
        files = sorted([f for f in os.listdir(checker_path) if os.path.isfile(os.path.join(checker_path, f))])
        
        for filename in files:
            file_path = os.path.join(checker_path, filename)
            file_size = os.path.getsize(file_path)
            size_str = self._format_file_size(file_size)
            
            file_item = QTreeWidgetItem([filename, f"{size_str}"])
            file_item.setData(0, Qt.ItemDataRole.UserRole, file_path)
            checker_item.addChild(file_item)
        
        # Expand checker
        checker_item.setExpanded(True)
    
    def _format_file_size(self, size: int) -> str:
        """Format file size for display."""
        if size < 1024:
            return f"{size} B"
        elif size < 1024 * 1024:
            return f"{size / 1024:.1f} KB"
        else:
            return f"{size / (1024 * 1024):.1f} MB"
    
    def _on_tree_item_clicked(self, item: QTreeWidgetItem, column: int) -> None:
        """Handle tree item click - show preview."""
        file_path = item.data(0, Qt.ItemDataRole.UserRole)
        
        if not file_path:
            self._preview_pane.setPlainText("No file selected")
            return
        
        import os
        if os.path.isdir(file_path):
            self._preview_pane.setPlainText(f"Folder: {file_path}")
            return
        
        # Preview file content
        try:
            if file_path.endswith('.json'):
                import json
                with open(file_path, 'r') as f:
                    data = json.load(f)
                self._preview_pane.setPlainText(json.dumps(data, indent=2))
            elif file_path.endswith('.html'):
                with open(file_path, 'r') as f:
                    content = f.read()[:5000]  # Limit to 5KB
                self._preview_pane.setPlainText(content)
                if len(content) == 5000:
                    self._preview_pane.append("\n... (truncated)")
            else:
                with open(file_path, 'r') as f:
                    content = f.read()[:5000]
                self._preview_pane.setPlainText(content)
        except Exception as e:
            self._preview_pane.setPlainText(f"Error previewing file: {str(e)}")
    
    def _open_output_folder(self) -> None:
        """Open output folder in file manager."""
        output_dir = self._output_folder_edit.text()
        if not output_dir:
            output_dir = self._tree_widget.topLevelItem(0).data(0, Qt.ItemDataRole.UserRole) if self._tree_widget.topLevelItemCount() > 0 else ""
        
        if output_dir:
            import os
            import subprocess
            import sys
            
            if sys.platform == "win32":
                os.startfile(output_dir)
            elif sys.platform == "darwin":
                subprocess.run(["open", output_dir])
            else:
                subprocess.run(["xdg-open", output_dir])
        else:
            QMessageBox.warning(self, "No Folder", "No output folder to open")
    
    def _save_settings(self) -> None:
        """Save settings to config."""
        try:
            from ui.utils.config import get_config
            config = get_config()
            config.set("default_checkers", self._default_checkers_spin.value())
            config.set("default_export_format", self._default_format_combo.currentIndex())
            config.set("auto_open_output", self._chk_auto_open.isChecked())
            config.set("confirm_overwrite", self._chk_confirm_overwrite.isChecked())
            config.set("enforce_offline_admin", self._chk_enforce_offline.isChecked())
            QMessageBox.information(self, "Settings Saved", "Settings have been saved successfully")
            self._status_label.setText("Settings saved")
        except Exception as e:
            QMessageBox.critical(self, "Error", f"Failed to save settings: {str(e)}")
    
    # --- Public API ---
    
    def set_collation_params(self, input_dir: str = None, output_dir: str = None, 
                             num_checkers: int = None, export_format: str = None,
                             test_paper_path: str = None) -> None:
        """Pre-fill collation parameters (called from MainWindow)."""
        if input_dir:
            self._input_folder_edit.setText(input_dir)
        if output_dir:
            self._output_folder_edit.setText(output_dir)
        if num_checkers:
            self._checkers_spin.setValue(num_checkers)
        if export_format in ("html", "all"):
            self._format_combo.setCurrentIndex(0)
        if test_paper_path:
            self._test_paper_edit.setText(test_paper_path)
    
    def closeEvent(self, event) -> None:
        """Clean up on close."""
        if self._collation_worker and self._collation_worker.isRunning():
            self._collation_worker.cancel()
            # Wait for thread to actually finish (generous timeout)
            self._collation_worker.wait(10000)
            # Last resort: force terminate if still running
            if self._collation_worker.isRunning():
                self._collation_worker.terminate()
                self._collation_worker.wait(1000)
        if self._progress_dialog:
            self._progress_dialog.deleteLater()
        super().closeEvent(event)


# Test function
def test_admin_view():
    """Quick test of the AdminView."""
    from PyQt6.QtWidgets import QApplication
    import sys
    
    app = QApplication(sys.argv)
    
    from ui.utils.styles import apply_stylesheet
    apply_stylesheet(app)
    
    view = AdminView()
    view.resize(1000, 700)
    view.show()
    
    sys.exit(app.exec())


if __name__ == "__main__":
    test_admin_view()
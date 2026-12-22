"""
DCC Exam - Main Window.

Main application window with stacked widget for Student/Admin modes.
Network monitoring with exam lock on network detection.
"""

import os

from PyQt6.QtWidgets import (
    QMainWindow, QStackedWidget, QWidget, QVBoxLayout, QLabel,
    QMessageBox, QHBoxLayout, QPushButton, QProgressBar, QDialog, QFileDialog
)
from PyQt6.QtCore import Qt, QTimer
from PyQt6.QtGui import QIcon

from ui.utils.config import AppConfig, get_config
from ui.widgets.network_indicator import NetworkStatusLabel, DCC_CORE_AVAILABLE
from ui.widgets.student_view import StudentExamView
from ui.widgets.admin_view import AdminView
from ui.dialogs.student_info import StudentInfoDialog
from ui.dialogs.test_countdown import run_test_countdown
from ui.utils.schedule import parse_available_from, is_available


class MainWindow(QMainWindow):
    """Main application window with mode switching."""
    
    def __init__(self, config: AppConfig):
        super().__init__()
        self._config = config
        self._network_indicator = NetworkStatusLabel(self)
        self._exam_lock_dialog = None
        self._exam_lock_timer = None
        self._dialog_check_timer = None
        self._init_ui()
        self._restore_window_state()
    
    def _init_ui(self) -> None:
        """Initialize the user interface."""
        self.setWindowTitle("DCC Exam")
        self.setMinimumSize(800, 600)
        
        # Check for offline mode via environment variable (for testing only)
        self._offline_mode = os.environ.get("DCC_OFFLINE_MODE", "").lower() in ("1", "true", "yes")
        
        # Central stacked widget for mode switching
        self._stack = QStackedWidget()
        self.setCentralWidget(self._stack)
        
        # Pages
        self._welcome_page = self._create_welcome_page()
        self._student_exam_view = StudentExamView()
        self._student_exam_view.exam_submitted.connect(self._on_exam_submitted)
        self._admin_view = AdminView()
        self._admin_view.back_to_welcome.connect(self.show_welcome)
        
        self._stack.addWidget(self._welcome_page)          # Index 0
        self._stack.addWidget(self._student_exam_view)     # Index 1
        self._stack.addWidget(self._admin_view)            # Index 2
        
        # Start with welcome page
        self._stack.setCurrentIndex(0)
        
        # Start network monitoring
        self._start_network_monitoring()
    
    def _start_network_monitoring(self) -> None:
        """Start network status monitoring."""
        if self._offline_mode:
            self._network_monitor_available = True
            self._set_welcome_network_hint("Network checks disabled (test mode)", "checking")
            return

        self._network_monitor_available = False
        if not DCC_CORE_AVAILABLE:
            self._set_welcome_network_hint("Core binaries unavailable.", "unavailable")
            return

        # Connect before starting so the initial poll updates the welcome screen.
        monitor = self._network_indicator._monitor_wrapper
        monitor.status_changed.connect(self._on_network_status_changed)
        monitor.error_occurred.connect(self._on_network_monitor_error)
        self._network_monitor_available = self._network_indicator.start_monitoring()

        if not self._network_monitor_available:
            self._set_welcome_network_hint("Network: Unavailable", "unavailable")
    
    def _stop_network_monitoring(self) -> None:
        """Stop network status monitoring."""
        if self._offline_mode:
            return
        if self._network_indicator:
            try:
                self._network_indicator._monitor_wrapper.status_changed.disconnect(self._on_network_status_changed)
                self._network_indicator._monitor_wrapper.error_occurred.disconnect(self._on_network_monitor_error)
            except Exception:
                pass
            self._network_indicator.stop_monitoring()
    
    def _on_network_status_changed(self, is_online: bool, message: str) -> None:
        """Handle network status changes during exam."""
        if self._offline_mode:
            return

        self._network_monitor_available = True
        status = "Online — disconnect to start an exam" if is_online else "Offline — ready to start an exam"
        self._set_welcome_network_hint(f"Network: {status}", "online" if is_online else "offline")

        # Queue the check so a connection detected while the student-info dialog
        # is closing cannot be missed before the exam page becomes active.
        if is_online:
            QTimer.singleShot(0, self._enforce_exam_network_lock)
        elif not is_online and hasattr(self, '_exam_lock_dialog') and self._exam_lock_dialog:
            # Network went offline, close lock dialog if open
            self._exam_lock_dialog.accept()
            self._exam_lock_dialog = None

    def _enforce_exam_network_lock(self) -> None:
        """Lock an active exam whenever the current network state is online."""
        if (
            self._offline_mode
            or not self._network_monitor_available
            or self._stack.currentIndex() != 1
        ):
            return

        if self._network_indicator.is_online():
            self._show_exam_network_lock_dialog()

    def _on_network_monitor_error(self, error_message: str) -> None:
        """Block exam entry when the network state can no longer be verified."""
        if self._offline_mode:
            return

        self._network_monitor_available = False
        self._set_welcome_network_hint("Network: Unavailable", "unavailable")

    def _set_welcome_network_hint(self, text: str, status: str) -> None:
        """Display the latest network-monitor state on the welcome page."""
        status_colors = {
            "online": "#ef4444",      # Network access blocks the exam.
            "offline": "#22c55e",     # Offline is the safe exam state.
            "checking": "#f97316",
            "unavailable": "#ef4444",
        }
        self._network_hint.setText(text)
        self._network_hint.setProperty("network", status)
        self._network_hint.setStyleSheet(
            f"color: {status_colors.get(status, '#a0a0b0')}; font-weight: 600;"
        )
        self._network_hint.style().unpolish(self._network_hint)
        self._network_hint.style().polish(self._network_hint)
    
    def _show_exam_network_lock_dialog(self) -> None:
        """Show blocking dialog when network detected during exam."""
        # Prevent multiple dialogs
        if hasattr(self, '_exam_lock_dialog') and self._exam_lock_dialog:
            return
        
        # Disable central widget (exam view)
        self._stack.setEnabled(False)
        
        dialog = QDialog(self)
        dialog.setWindowTitle("Network Detected - Exam Locked")
        dialog.setModal(True)
        dialog.setMinimumWidth(450)
        dialog.setWindowFlags(dialog.windowFlags() & ~Qt.WindowType.WindowCloseButtonHint)
        
        layout = QVBoxLayout(dialog)
        layout.setSpacing(16)
        layout.setContentsMargins(24, 24, 24, 24)
        
        # Warning icon and title
        title = QLabel("🔒  Exam Locked - Network Detected")
        title.setProperty("heading", True)
        title.setAlignment(Qt.AlignmentFlag.AlignCenter)
        title.setStyleSheet("color: #ef4444;")
        layout.addWidget(title)
        
        # Message
        msg = QLabel(
            "A network connection has been detected during the exam.<br>"
            "All exam operations are <b>blocked</b> until you disable network access.<br><br>"
            "Please disconnect from Wi-Fi/Ethernet and click <b>Recheck</b>."
        )
        msg.setWordWrap(True)
        msg.setAlignment(Qt.AlignmentFlag.AlignCenter)
        layout.addWidget(msg)
        
        # Status display
        self._exam_lock_status_label = QLabel("Status: Online ⛔")
        self._exam_lock_status_label.setProperty("network", "offline")
        self._exam_lock_status_label.setAlignment(Qt.AlignmentFlag.AlignCenter)
        layout.addWidget(self._exam_lock_status_label)
        
        # Progress bar
        self._exam_lock_progress = QProgressBar()
        self._exam_lock_progress.setRange(0, 0)
        self._exam_lock_progress.setTextVisible(False)
        self._exam_lock_progress.setProperty("error", True)
        layout.addWidget(self._exam_lock_progress)
        
        # Buttons
        btn_layout = QVBoxLayout()
        btn_layout.setSpacing(12)
        
        self._exam_lock_recheck_btn = QPushButton("Recheck")
        self._exam_lock_recheck_btn.setProperty("primary", True)
        self._exam_lock_recheck_btn.setMinimumWidth(120)
        self._exam_lock_recheck_btn.clicked.connect(lambda: self._recheck_exam_network(dialog))
        btn_layout.addStretch()
        btn_layout.addWidget(self._exam_lock_recheck_btn)
        btn_layout.addStretch()
        layout.addLayout(btn_layout)
        
        # Auto-recheck timer
        self._exam_lock_timer = QTimer(dialog)
        self._exam_lock_timer.setInterval(1000)
        self._exam_lock_timer.timeout.connect(lambda: self._update_exam_lock_status(dialog))
        self._exam_lock_timer.start()
        
        # Store reference
        self._exam_lock_dialog = dialog
        
        # Initial check
        self._update_exam_lock_status(dialog)
        
        dialog.finished.connect(self._on_exam_lock_dialog_closed)
        dialog.exec()
    
    def _update_exam_lock_status(self, dialog) -> None:
        """Update network status in the exam lock dialog."""
        if not self._network_indicator:
            return
        
        is_online = self._network_indicator.is_online()
        
        if is_online:
            self._exam_lock_status_label.setText("Status: Online ⛔")
            self._exam_lock_status_label.setProperty("network", "offline")
            self._exam_lock_recheck_btn.setEnabled(True)
            self._exam_lock_progress.setProperty("error", True)
            self._exam_lock_progress.setProperty("success", False)
        else:
            self._exam_lock_status_label.setText("Status: Offline ✓")
            self._exam_lock_status_label.setProperty("network", "online")
            self._exam_lock_progress.setProperty("error", False)
            self._exam_lock_progress.setProperty("success", True)
            self._exam_lock_recheck_btn.setText("Resume Exam")
            try:
                self._exam_lock_recheck_btn.clicked.disconnect()
            except Exception:
                pass
            self._exam_lock_recheck_btn.clicked.connect(lambda: self._on_exam_lock_resume(dialog))
        
        # Refresh styling
        self._exam_lock_status_label.style().unpolish(self._exam_lock_status_label)
        self._exam_lock_status_label.style().polish(self._exam_lock_status_label)
        self._exam_lock_progress.style().unpolish(self._exam_lock_progress)
        self._exam_lock_progress.style().polish(self._exam_lock_progress)
    
    def _recheck_exam_network(self, dialog) -> None:
        """Manual recheck during exam lock."""
        self._update_exam_lock_status(dialog)
    
    def _on_exam_lock_resume(self, dialog) -> None:
        """Handle resume button when network is offline."""
        if self._exam_lock_timer:
            self._exam_lock_timer.stop()
        dialog.accept()
    
    def _on_exam_lock_dialog_closed(self) -> None:
        """Clean up when exam lock dialog closes."""
        if self._exam_lock_timer:
            self._exam_lock_timer.stop()
        self._exam_lock_dialog = None
        # Re-enable central widget
        self._stack.setEnabled(True)
    
    def _create_welcome_page(self) -> QWidget:
        """Create the welcome screen with mode selection."""
        page = QWidget()
        page.setProperty("card", True)
        layout = QVBoxLayout(page)
        layout.setAlignment(Qt.AlignmentFlag.AlignCenter)
        layout.setSpacing(24)
        layout.setContentsMargins(48, 48, 48, 48)
        
        # Title
        title = QLabel("DCC Exam")
        title.setProperty("heading", True)
        title.setAlignment(Qt.AlignmentFlag.AlignCenter)
        
        # Subtitle
        subtitle = QLabel("Offline Test-Taking Application")
        subtitle.setProperty("subheading", True)
        subtitle.setAlignment(Qt.AlignmentFlag.AlignCenter)
        
        # Mode description
        desc = QLabel("Select a mode to continue:")
        desc.setProperty("muted", True)
        desc.setAlignment(Qt.AlignmentFlag.AlignCenter)
        
        layout.addWidget(title)
        layout.addWidget(subtitle)
        layout.addSpacing(16)
        layout.addWidget(desc)
        
        # Mode buttons container
        btn_layout = QHBoxLayout()
        btn_layout.setSpacing(16)
        btn_layout.setAlignment(Qt.AlignmentFlag.AlignCenter)
        
        # Student Mode button
        self._welcome_btn_student = QPushButton("Student Mode")
        self._welcome_btn_student.setProperty("primary", True)
        self._welcome_btn_student.setMinimumSize(200, 50)
        self._welcome_btn_student.setToolTip("Take an exam (select encrypted .enc file)")
        self._welcome_btn_student.clicked.connect(self._on_student_mode_clicked)
        
        # Admin Mode button
        self._welcome_btn_admin = QPushButton("Admin Mode")
        self._welcome_btn_admin.setMinimumSize(200, 50)
        self._welcome_btn_admin.setToolTip("Collate and grade submissions, encrypt/decrypt question papers")
        self._welcome_btn_admin.clicked.connect(self.show_admin_mode)
        
        btn_layout.addWidget(self._welcome_btn_student)
        btn_layout.addWidget(self._welcome_btn_admin)
        layout.addLayout(btn_layout)
        
        # Network status hint
        self._network_hint = QLabel("Network: Checking...")
        self._network_hint.setProperty("muted", True)
        self._network_hint.setAlignment(Qt.AlignmentFlag.AlignCenter)
        layout.addSpacing(24)
        layout.addWidget(self._network_hint)
        
        return page
    
    def _on_student_mode_clicked(self) -> None:
        """Handle Student Mode button click - checks network before proceeding."""
        if self._offline_mode:
            # In offline mode, bypass all network checks
            self._proceed_to_student_mode()
            return
        
        if (
         not DCC_CORE_AVAILABLE
         or not self._network_monitor_available
         or self._network_indicator is None
        ):
            self._show_network_unavailable_error()
            return
        
        # Check current network status
        if self._network_indicator.is_online():
            self._show_network_block_dialog()
        else:
            # Network is offline, proceed to student mode
            self._proceed_to_student_mode()
    
    def _show_network_block_dialog(self) -> None:
        """Show blocking dialog when network is active at startup."""
        class NetworkBlockDialog(QDialog):
            def reject(self) -> None:
                pass

        dialog = NetworkBlockDialog(self)
        dialog.setWindowTitle("Network Active - Exam Blocked")
        dialog.setModal(True)
        dialog.setMinimumWidth(450)
        dialog.setWindowFlags(dialog.windowFlags() & ~Qt.WindowType.WindowCloseButtonHint)
        
        layout = QVBoxLayout(dialog)
        layout.setSpacing(16)
        layout.setContentsMargins(24, 24, 24, 24)
        
        # Warning icon and title
        title = QLabel("⚠  Network Connection Detected")
        title.setProperty("heading", True)
        title.setAlignment(Qt.AlignmentFlag.AlignCenter)
        title.setStyleSheet("color: #ef4444;")
        layout.addWidget(title)
        
        # Message
        msg = QLabel(
            "The exam requires a <b>completely offline environment</b>.<br>"
            "Please disable all network connections (Wi-Fi, Ethernet, tethering)<br>"
            "and click <b>Recheck</b> to continue."
        )
        msg.setWordWrap(True)
        msg.setAlignment(Qt.AlignmentFlag.AlignCenter)
        layout.addWidget(msg)
        
        # Status display
        self._dialog_status_label = QLabel("Status: Online (Checking...)")
        self._dialog_status_label.setProperty("network", "checking")
        self._dialog_status_label.setAlignment(Qt.AlignmentFlag.AlignCenter)
        layout.addWidget(self._dialog_status_label)
        
        # Progress bar (indeterminate)
        self._dialog_progress = QProgressBar()
        self._dialog_progress.setRange(0, 0)  # Indeterminate
        self._dialog_progress.setTextVisible(False)
        self._dialog_progress.setProperty("error", True)
        layout.addWidget(self._dialog_progress)
        
        # Buttons
        btn_layout = QVBoxLayout()
        btn_layout.setSpacing(12)
        
        self._dialog_recheck_btn = QPushButton("Recheck")
        self._dialog_recheck_btn.setProperty("primary", True)
        self._dialog_recheck_btn.setMinimumWidth(120)
        self._dialog_recheck_btn.clicked.connect(lambda: self._on_dialog_network_action(dialog))
        btn_layout.addStretch()
        btn_layout.addWidget(self._dialog_recheck_btn)
        btn_layout.addStretch()
        layout.addLayout(btn_layout)
        
        # Start monitoring for this dialog
        self._dialog_check_timer = QTimer(dialog)
        self._dialog_check_timer.setInterval(1000)
        self._dialog_check_timer.timeout.connect(lambda: self._update_dialog_network_status(dialog))
        self._dialog_check_timer.start()
        
        # Initial check
        self._update_dialog_network_status(dialog)
        
        dialog.exec()
    
    def _update_dialog_network_status(self, dialog) -> bool:
        """Update network status in the blocking dialog."""
        if not self._network_indicator:
            return True
        
        is_online = self._network_indicator.is_online()
        
        if is_online:
            self._dialog_status_label.setText("Status: Online ⛔")
            self._dialog_status_label.setProperty("network", "offline")
            self._dialog_recheck_btn.setEnabled(True)
            self._dialog_recheck_btn.setText("Recheck")
            self._dialog_progress.setProperty("error", True)
            self._dialog_progress.setProperty("success", False)
        else:
            self._dialog_status_label.setText("Status: Offline ✓")
            self._dialog_status_label.setProperty("network", "online")
            self._dialog_progress.setProperty("error", False)
            self._dialog_progress.setProperty("success", True)
            self._dialog_recheck_btn.setText("Continue")
        
        # Refresh styling
        self._dialog_status_label.style().unpolish(self._dialog_status_label)
        self._dialog_status_label.style().polish(self._dialog_status_label)
        self._dialog_progress.style().unpolish(self._dialog_progress)
        self._dialog_progress.style().polish(self._dialog_progress)
        return is_online
    
    def _on_dialog_network_action(self, dialog) -> None:
        """Recheck online state or continue only while offline."""
        if self._update_dialog_network_status(dialog):
            return
        self._on_dialog_continue(dialog)
    
    def _on_dialog_continue(self, dialog) -> None:
        """Handle continue button when network is offline."""
        if self._dialog_check_timer:
            self._dialog_check_timer.stop()
        dialog.accept()
        self._proceed_to_student_mode()
    
    def _show_network_unavailable_error(self) -> None:
        """Show error when network monitor is unavailable."""
        QMessageBox.critical(
            self,
            "Network Monitor Unavailable",
            "Cannot verify network status.\n"
            "The dcc_core module is not available.\n\n"
            "Please ensure the application is properly installed."
        )
    
    def _proceed_to_student_mode(self) -> None:
        """Actually switch to student mode after network check passes."""
        # If no test paper loaded, ask user to select one
        if not (hasattr(self, '_pending_test_paper') and self._pending_test_paper):
            self._select_test_file()
        else:
            self._show_student_info_dialog()
    
    def _select_test_file(self) -> None:
        """Show file dialog to select encrypted exam file (.enc)."""
        file_path, _ = QFileDialog.getOpenFileName(
            self, "Select Encrypted Exam", "", "Encrypted Exam Files (*.enc *.encrypted)"
        )
        if file_path:
            # Get decryption password
            password, ok = self._get_decryption_password()
            if not ok or not password:
                return
            
            try:
                import dcc_core
                # Decrypt and parse in one call (in-memory, no temp files)
                test_paper = dcc_core.CryptoEngine.decrypt_and_parse(file_path, password)
                self._pending_test_paper = test_paper
                self._show_student_info_dialog()
            except Exception as e:
                QMessageBox.critical(self, "Error Loading Exam", f"Failed to decrypt/parse exam:\n{str(e)}")
        # If cancelled, stay on welcome page

    def _get_decryption_password(self) -> tuple[str, bool]:
        """Show dialog to get decryption password for encrypted exam."""
        from PyQt6.QtWidgets import QDialog, QVBoxLayout, QLabel, QLineEdit, QPushButton, QHBoxLayout
        from PyQt6.QtCore import Qt
        
        dialog = QDialog(self)
        dialog.setWindowTitle("Decrypt Exam")
        dialog.setModal(True)
        dialog.setFixedWidth(400)
        
        layout = QVBoxLayout(dialog)
        layout.setContentsMargins(24, 24, 24, 24)
        layout.setSpacing(16)
        
        # Title
        title = QLabel("Enter Decryption Password")
        title.setProperty("heading", True)
        title.setAlignment(Qt.AlignmentFlag.AlignCenter)
        layout.addWidget(title)
        
        # Description
        desc = QLabel(
            "Enter the password to decrypt the exam file. "
            "This password was set by the exam administrator."
        )
        desc.setWordWrap(True)
        desc.setProperty("muted", True)
        layout.addWidget(desc)
        
        # Password field
        pwd_label = QLabel("Password")
        pwd_label.setStyleSheet("font-weight: 500;")
        layout.addWidget(pwd_label)
        
        pwd_input = QLineEdit()
        pwd_input.setEchoMode(QLineEdit.EchoMode.Password)
        pwd_input.setPlaceholderText("Enter password")
        pwd_input.setMinimumHeight(44)
        layout.addWidget(pwd_input)
        
        # Error label
        error_label = QLabel("")
        error_label.setStyleSheet("color: #ef4444; font-size: 12px;")
        error_label.setVisible(False)
        layout.addWidget(error_label)
        
        # Buttons
        btn_layout = QHBoxLayout()
        btn_layout.setSpacing(12)
        
        cancel_btn = QPushButton("Cancel")
        cancel_btn.setAutoDefault(False)
        cancel_btn.clicked.connect(dialog.reject)
        btn_layout.addWidget(cancel_btn)
        
        btn_layout.addStretch()
        
        decrypt_btn = QPushButton("Decrypt & Open")
        decrypt_btn.setProperty("primary", True)
        decrypt_btn.setAutoDefault(False)
        decrypt_btn.setEnabled(False)
        
        def validate_password():
            pwd = pwd_input.text()
            if pwd and len(pwd) >= 4:
                decrypt_btn.setEnabled(True)
                error_label.setVisible(False)
            else:
                decrypt_btn.setEnabled(False)
                if pwd and len(pwd) < 4:
                    error_label.setText("Password must be at least 4 characters")
                    error_label.setVisible(True)
        
        pwd_input.textChanged.connect(validate_password)
        
        def on_decrypt():
            pwd = pwd_input.text()
            if pwd and len(pwd) >= 4:
                dialog._password = pwd
                dialog.accept()
            else:
                error_label.setText("Password too short")
                error_label.setVisible(True)
        
        decrypt_btn.clicked.connect(on_decrypt)
        pwd_input.returnPressed.connect(on_decrypt)
        btn_layout.addWidget(decrypt_btn)
        
        layout.addLayout(btn_layout)
        
        if dialog.exec() == QDialog.DialogCode.Accepted:
            return getattr(dialog, '_password', ''), True
        return "", False
    
    def _show_student_info_dialog(self) -> None:
        """Show student info dialog and then load exam."""
        # Get exam info for dialog
        exam_title = ""
        exam_duration = 0
        available_from_str = ""
        if hasattr(self, '_pending_test_paper') and self._pending_test_paper:
            exam_title = getattr(self._pending_test_paper, 'title', '')
            exam_duration = getattr(self._pending_test_paper, 'duration_minutes', 0)
            available_from_str = getattr(self._pending_test_paper, 'available_from', '')

        # First, show student info dialog
        info = StudentInfoDialog.get_student_info_static(
            exam_title=exam_title,
            exam_duration_minutes=exam_duration,
            parent=self
        )
        
        if info is None:
            # User cancelled - stay on welcome page
            return
        
        # Then check scheduled availability
        if available_from_str:
            scheduled = parse_available_from(available_from_str)
            if not is_available(scheduled):
                # Show countdown dialog
                completed = run_test_countdown(exam_title, scheduled, self)
                if not completed:
                    # User cancelled - stay on welcome page
                    return
        
        # Add start time
        import time
        info['started_at'] = int(time.time())
        
        # Load exam if test paper is available
        if hasattr(self, '_pending_test_paper') and self._pending_test_paper:
            self._student_exam_view.load_exam(self._pending_test_paper, info)
            self._pending_test_paper = None
        
        # Switch to student exam view
        self.show_student_mode()
    
    def _on_exam_submitted(self, submission_data: dict) -> None:
        """Handle exam submission - encrypt and save .exam file."""
        # Ask for encryption password
        password, ok = self._get_submission_password()
        if not ok or not password:
            QMessageBox.warning(self, "Cancelled", "Submission not saved. No password provided.")
            self._student_exam_view.resume_after_submission_cancelled()
            return
        
        # Encrypt submission
        encrypted_data = self._student_exam_view.export_submission(password)
        if encrypted_data is None:
            QMessageBox.critical(self, "Error", "Failed to encrypt submission.")
            self._student_exam_view.resume_after_submission_cancelled()
            return
        
        # Save .exam file
        default_filename = f"{submission_data.get('student_name', 'student').replace(' ', '_')}.exam"
        file_path, _ = QFileDialog.getSaveFileName(
            self, "Save Submission", default_filename, "Exam Files (*.exam)"
        )
        
        if not file_path:
            QMessageBox.warning(self, "Cancelled", "Submission not saved.")
            self._student_exam_view.resume_after_submission_cancelled()
            return
        
        try:
            with open(file_path, 'wb') as f:
                f.write(encrypted_data)
        except Exception as e:
            QMessageBox.critical(self, "Error", f"Failed to save file:\n{str(e)}")
            self._student_exam_view.resume_after_submission_cancelled()
            return

        self._student_exam_view.complete_submission()
        # Show success with copy-to-USB hint
        self._show_submission_success(file_path)
        self.show_welcome()
    
    def _get_submission_password(self) -> tuple[str, bool]:
        """Show dialog to get encryption password."""
        from PyQt6.QtWidgets import QDialog, QVBoxLayout, QLabel, QLineEdit, QPushButton, QHBoxLayout
        from PyQt6.QtCore import Qt
        
        dialog = QDialog(self)
        dialog.setWindowTitle("Encrypt Submission")
        dialog.setModal(True)
        dialog.setFixedWidth(400)
        
        layout = QVBoxLayout(dialog)
        layout.setContentsMargins(24, 24, 24, 24)
        layout.setSpacing(16)
        
        # Title
        title = QLabel("Set Encryption Password")
        title.setProperty("heading", True)
        title.setAlignment(Qt.AlignmentFlag.AlignCenter)
        layout.addWidget(title)
        
        # Description
        desc = QLabel(
            "Enter a password to encrypt your submission file. "
            "This password will be required by the administrator to decrypt and grade your exam."
        )
        desc.setWordWrap(True)
        desc.setProperty("muted", True)
        layout.addWidget(desc)
        
        # Password field
        pwd_label = QLabel("Password")
        pwd_label.setStyleSheet("font-weight: 500;")
        layout.addWidget(pwd_label)
        
        pwd_input = QLineEdit()
        pwd_input.setEchoMode(QLineEdit.EchoMode.Password)
        pwd_input.setPlaceholderText("Enter password")
        pwd_input.setMinimumHeight(44)
        layout.addWidget(pwd_input)
        
        # Confirm password
        confirm_label = QLabel("Confirm Password")
        confirm_label.setStyleSheet("font-weight: 500;")
        layout.addWidget(confirm_label)
        
        confirm_input = QLineEdit()
        confirm_input.setEchoMode(QLineEdit.EchoMode.Password)
        confirm_input.setPlaceholderText("Confirm password")
        confirm_input.setMinimumHeight(44)
        layout.addWidget(confirm_input)
        
        # Error label
        error_label = QLabel("")
        error_label.setStyleSheet("color: #ef4444; font-size: 12px;")
        error_label.setVisible(False)
        layout.addWidget(error_label)
        
        # Buttons
        btn_layout = QHBoxLayout()
        btn_layout.setSpacing(12)
        
        cancel_btn = QPushButton("Cancel")
        cancel_btn.setAutoDefault(False)
        cancel_btn.clicked.connect(dialog.reject)
        btn_layout.addWidget(cancel_btn)
        
        btn_layout.addStretch()
        
        save_btn = QPushButton("Encrypt & Save")
        save_btn.setProperty("primary", True)
        save_btn.setAutoDefault(False)
        save_btn.setEnabled(False)
        
        def validate_passwords():
            pwd = pwd_input.text()
            confirm = confirm_input.text()
            if pwd and pwd == confirm and len(pwd) >= 4:
                save_btn.setEnabled(True)
                error_label.setVisible(False)
            else:
                save_btn.setEnabled(False)
                if pwd and pwd != confirm:
                    error_label.setText("Passwords do not match")
                    error_label.setVisible(True)
                elif pwd and len(pwd) < 4:
                    error_label.setText("Password must be at least 4 characters")
                    error_label.setVisible(True)
        
        pwd_input.textChanged.connect(validate_passwords)
        confirm_input.textChanged.connect(validate_passwords)
        
        def on_save():
            pwd = pwd_input.text()
            confirm = confirm_input.text()
            if pwd == confirm and len(pwd) >= 4:
                dialog._password = pwd
                dialog.accept()
            else:
                error_label.setText("Passwords do not match or too short")
                error_label.setVisible(True)
        
        save_btn.clicked.connect(on_save)
        pwd_input.returnPressed.connect(confirm_input.setFocus)
        confirm_input.returnPressed.connect(on_save)
        btn_layout.addWidget(save_btn)
        
        layout.addLayout(btn_layout)
        
        if dialog.exec() == QDialog.DialogCode.Accepted:
            return getattr(dialog, '_password', ''), True
        return "", False
    
    def _show_submission_success(self, file_path: str) -> None:
        """Show success dialog with copy-to-USB hint."""
        from PyQt6.QtWidgets import QDialog, QVBoxLayout, QLabel, QPushButton, QHBoxLayout
        from PyQt6.QtCore import Qt
        import os
        
        dialog = QDialog(self)
        dialog.setWindowTitle("Submission Saved")
        dialog.setModal(True)
        dialog.setFixedWidth(500)
        
        layout = QVBoxLayout(dialog)
        layout.setContentsMargins(24, 24, 24, 24)
        layout.setSpacing(16)
        
        # Success icon and title
        title = QLabel("✓  Submission Saved Successfully")
        title.setProperty("heading", True)
        title.setAlignment(Qt.AlignmentFlag.AlignCenter)
        title.setStyleSheet("color: #22c55e;")
        layout.addWidget(title)
        
        # File info
        file_name = os.path.basename(file_path)
        file_size = os.path.getsize(file_path)
        size_kb = file_size / 1024
        
        info = QLabel(
            f"Your encrypted submission has been saved as:<br>"
            f"<b>{file_name}</b> ({size_kb:.1f} KB)<br><br>"
            f"<b>Next step:</b> Copy this file to a USB flash drive and "
            f"submit it to your instructor."
        )
        info.setWordWrap(True)
        info.setAlignment(Qt.AlignmentFlag.AlignCenter)
        layout.addWidget(info)
        
        # USB hint with icon
        usb_hint = QLabel("💾  Copy to USB → Submit to Instructor")
        usb_hint.setAlignment(Qt.AlignmentFlag.AlignCenter)
        usb_hint.setStyleSheet("""
            background-color: rgba(59, 130, 246, 0.1);
            color: #3b82f6;
            padding: 16px;
            border-radius: 8px;
            font-weight: 500;
            font-size: 14px;
        """)
        layout.addWidget(usb_hint)
        
        # OK button
        btn_layout = QHBoxLayout()
        btn_layout.addStretch()
        
        ok_btn = QPushButton("Done")
        ok_btn.setProperty("primary", True)
        ok_btn.setMinimumWidth(120)
        ok_btn.clicked.connect(dialog.accept)
        btn_layout.addWidget(ok_btn)
        
        btn_layout.addStretch()
        layout.addLayout(btn_layout)
        
        dialog.exec()
    
    def _restore_window_state(self) -> None:
        """Restore window geometry from config."""
        if self._config.window_maximized:
            self.showMaximized()
        else:
            self.resize(self._config.window_width, self._config.window_height)
    
    def _save_window_state(self) -> None:
        """Save window geometry to config."""
        config_mgr = get_config()
        if self.isMaximized():
            config_mgr.set("window_maximized", True)
        else:
            config_mgr.set("window_maximized", False)
            config_mgr.set("window_width", self.width())
            config_mgr.set("window_height", self.height())
    
    def closeEvent(self, event) -> None:
        """Handle window close event."""
        self._stop_network_monitoring()
        self._save_window_state()
        super().closeEvent(event)
    
    # --- Public API for mode switching ---
    
    def show_welcome(self) -> None:
        """Show welcome screen."""
        if self.isFullScreen():
            self.showNormal()
        self._stack.setCurrentIndex(0)
    
    def show_student_mode(self) -> None:
        """Show student exam view."""
        self._stack.setCurrentIndex(1)
        self.showFullScreen()
        # Recheck the current state after the exam page is active. This covers a
        # connection that appeared while file selection or student details were open.
        QTimer.singleShot(0, self._enforce_exam_network_lock)
    
    def show_admin_mode(self) -> None:
        """Show admin collation view."""
        if self.isFullScreen():
            self.showNormal()
        self._stack.setCurrentIndex(2)
    
    def set_admin_mode(self, input_dir=None, output_dir=None, num_checkers=1, export_format="all", test_paper_path=None) -> None:
        """Switch to admin mode with optional parameters."""
        self.show_admin_mode()
        # Pass parameters to admin view
        if hasattr(self, '_admin_view'):
            self._admin_view.set_collation_params(input_dir, output_dir, num_checkers, export_format, test_paper_path)
    
    def load_test_file(self, test_file) -> None:
        """Load a test file and switch to student mode. Supports both .yaml and .enc files."""
        if not DCC_CORE_AVAILABLE:
            QMessageBox.critical(self, "Error", "dcc_core module not available")
            return
        
        try:
            import dcc_core
            import os
            
            # Check file extension
            _, ext = os.path.splitext(test_file)
            ext = ext.lower()
            
            if ext in ('.enc', '.encrypted'):
                # Encrypted file - need password
                password, ok = self._get_decryption_password()
                if not ok or not password:
                    return
                test_paper = dcc_core.CryptoEngine.decrypt_and_parse(test_file, password)
            else:
                # Plain YAML file
                test_paper = dcc_core.TestParser.parse(test_file)
            
            self._pending_test_paper = test_paper
            # Proceed to student mode (will show network check, then info dialog)
            self._on_student_mode_clicked()
        except Exception as e:
            QMessageBox.critical(self, "Error Loading Test", f"Failed to load test file:\n{str(e)}")

"""
Student Info Dialog.

Dialog to collect student information before starting an exam.
"""

from PyQt6.QtWidgets import (
    QDialog, QVBoxLayout, QHBoxLayout, QLabel, QLineEdit,
    QPushButton, QMessageBox, QFrame
)
from PyQt6.QtCore import Qt, pyqtSignal
from PyQt6.QtGui import QFont

from ui.utils.styles import COLORS


class StudentInfoDialog(QDialog):
    """
    Dialog for collecting student information.
    
    Fields:
    - Student Name (required)
    - Student ID (required)
    - Additional optional fields
    """
    
    # Signal emitted when info is submitted
    info_submitted = pyqtSignal(dict)
    
    def __init__(self, exam_title: str = "", exam_duration_minutes: int = 0, parent=None):
        super().__init__(parent)
        self._exam_title = exam_title
        self._exam_duration_minutes = exam_duration_minutes
        self._student_info = {}
        
        self.setWindowTitle("Student Information")
        self.setModal(True)
        self.setFixedWidth(480)
        self._init_ui()
    
    def _init_ui(self) -> None:
        """Initialize the UI."""
        layout = QVBoxLayout(self)
        layout.setContentsMargins(24, 24, 24, 24)
        layout.setSpacing(16)
        
        # Header
        header_layout = QVBoxLayout()
        header_layout.setSpacing(8)
        
        title = QLabel("Student Information")
        title.setProperty("heading", True)
        title.setAlignment(Qt.AlignmentFlag.AlignCenter)
        header_layout.addWidget(title)
        
        if self._exam_title:
            exam_label = QLabel(f"Exam: {self._exam_title}")
            exam_label.setProperty("subheading", True)
            exam_label.setAlignment(Qt.AlignmentFlag.AlignCenter)
            exam_label.setStyleSheet("color: #3b82f6;")
            header_layout.addWidget(exam_label)
        
        if self._exam_duration_minutes > 0:
            duration_label = QLabel(f"Duration: {self._exam_duration_minutes} minutes")
            duration_label.setProperty("muted", True)
            duration_label.setAlignment(Qt.AlignmentFlag.AlignCenter)
            header_layout.addWidget(duration_label)
        
        # Important notice
        notice = QLabel(
            "⚠ Please enter your details carefully. This information will be "
            "used for exam identification and cannot be changed after starting."
        )
        notice.setWordWrap(True)
        notice.setProperty("muted", True)
        notice.setStyleSheet("background-color: rgba(59, 130, 246, 0.1); padding: 12px; border-radius: 6px;")
        header_layout.addWidget(notice)
        
        layout.addLayout(header_layout)
        
        # Form fields
        form_frame = QFrame()
        form_frame.setProperty("card", True)
        form_layout = QVBoxLayout(form_frame)
        form_layout.setContentsMargins(20, 20, 20, 20)
        form_layout.setSpacing(16)
        
        # Student Name
        name_layout = QVBoxLayout()
        name_layout.setSpacing(4)
        name_label = QLabel("Full Name *")
        name_label.setStyleSheet("font-weight: 500;")
        name_layout.addWidget(name_label)
        
        self._name_input = QLineEdit()
        self._name_input.setPlaceholderText("Enter your full name")
        self._name_input.setMinimumHeight(44)
        self._name_input.setStyleSheet("font-size: 14px;")
        self._name_input.textChanged.connect(self._validate_form)
        name_layout.addWidget(self._name_input)
        form_layout.addLayout(name_layout)
        
        # Student ID
        id_layout = QVBoxLayout()
        id_layout.setSpacing(4)
        id_label = QLabel("Student ID *")
        id_label.setStyleSheet("font-weight: 500;")
        id_layout.addWidget(id_label)
        
        self._id_input = QLineEdit()
        self._id_input.setPlaceholderText("Enter your student ID")
        self._id_input.setMinimumHeight(44)
        self._id_input.setStyleSheet("font-size: 14px;")
        self._id_input.textChanged.connect(self._validate_form)
        self._name_input.returnPressed.connect(self._id_input.setFocus)
        self._id_input.returnPressed.connect(self._on_submit)
        id_layout.addWidget(self._id_input)
        form_layout.addLayout(id_layout)
        
        layout.addWidget(form_frame)
        
        # Buttons
        btn_layout = QHBoxLayout()
        btn_layout.setSpacing(12)
        
        self._btn_cancel = QPushButton("Cancel")
        self._btn_cancel.setMinimumHeight(44)
        self._btn_cancel.clicked.connect(self.reject)
        btn_layout.addWidget(self._btn_cancel)
        
        btn_layout.addStretch()
        
        self._btn_start = QPushButton("Start Exam")
        self._btn_start.setProperty("primary", True)
        self._btn_start.setMinimumHeight(44)
        self._btn_start.setMinimumWidth(140)
        self._btn_start.setAutoDefault(False)
        self._btn_start.setEnabled(False)
        self._btn_start.clicked.connect(self._on_submit)
        btn_layout.addWidget(self._btn_start)
        
        layout.addLayout(btn_layout)
    
    def _validate_form(self) -> None:
        """Validate form and enable/disable submit button."""
        name = self._name_input.text().strip()
        student_id = self._id_input.text().strip()
        
        is_valid = bool(name and student_id)
        self._btn_start.setEnabled(is_valid)
    
    def _on_submit(self) -> None:
        """Handle submit button click."""
        name = self._name_input.text().strip()
        student_id = self._id_input.text().strip()
        
        if not name or not student_id:
            QMessageBox.warning(
                self, "Missing Information",
                "Please enter both your name and student ID."
            )
            return
        
        # Confirm details
        reply = QMessageBox.question(
            self, "Confirm Details",
            f"Please confirm your information:\n\n"
            f"Name: {name}\n"
            f"Student ID: {student_id}\n\n"
            f"This cannot be changed after starting the exam.",
            QMessageBox.StandardButton.Yes | QMessageBox.StandardButton.No,
            QMessageBox.StandardButton.Yes
        )
        
        if reply == QMessageBox.StandardButton.Yes:
            self._student_info = {
                'name': name,
                'id': student_id,
            }
            self.info_submitted.emit(self._student_info)
            self.accept()
    
    def get_student_info(self) -> dict:
        """Get the submitted student info."""
        return self._student_info
    
    @staticmethod
    def get_student_info_static(exam_title: str = "", exam_duration_minutes: int = 0, parent=None) -> dict | None:
        """
        Static method to show dialog and return student info.
        
        Returns:
            Dict with 'name' and 'id' keys, or None if cancelled.
        """
        dialog = StudentInfoDialog(exam_title, exam_duration_minutes, parent)
        if dialog.exec() == QDialog.DialogCode.Accepted:
            return dialog.get_student_info()
        return None


# Test
def test_student_info_dialog():
    from PyQt6.QtWidgets import QApplication
    app = QApplication([])
    
    from ui.utils.styles import apply_stylesheet
    apply_stylesheet(app)
    
    info = StudentInfoDialog.get_student_info_static(
        exam_title="Sample Test",
        exam_duration_minutes=60
    )
    print("Student info:", info)
    
    print("Test passed!")


if __name__ == "__main__":
    test_student_info_dialog()
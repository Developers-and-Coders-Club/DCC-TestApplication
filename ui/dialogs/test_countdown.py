"""
Test Countdown Dialog.

Fullscreen modal dialog showing time remaining until a scheduled test becomes available.
Automatically continues when the countdown reaches zero.
"""

from PyQt6.QtWidgets import (
    QDialog, QVBoxLayout, QLabel, QPushButton, QHBoxLayout
)
from PyQt6.QtCore import Qt, QTimer, pyqtSignal
from PyQt6.QtGui import QFont

from ui.utils.schedule import seconds_until, format_remaining, format_scheduled
from ui.utils.styles import COLORS


class TestCountdownDialog(QDialog):
    """
    Fullscreen countdown dialog for scheduled test availability.

    Shows exam title, scheduled time, and a large updating countdown.
    Auto-accepts when time reaches zero.
    """

    def __init__(self, exam_title: str, scheduled_time, parent=None):
        super().__init__(parent)
        self._exam_title = exam_title
        self._scheduled_time = scheduled_time
        self._timer: QTimer | None = None
        self._init_ui()
        self._start_timer()

    def _init_ui(self) -> None:
        self.setWindowTitle("Test Starting Soon")
        self.setModal(True)
        self.setWindowFlags(
            Qt.WindowType.FramelessWindowHint |
            Qt.WindowType.Dialog
        )
        # Fullscreen
        self.showFullScreen()

        layout = QVBoxLayout(self)
        layout.setAlignment(Qt.AlignmentFlag.AlignCenter)
        layout.setSpacing(24)
        layout.setContentsMargins(48, 48, 48, 48)

        # Exam title
        title = QLabel(self._exam_title)
        title.setProperty("heading", True)
        title.setAlignment(Qt.AlignmentFlag.AlignCenter)
        title.setStyleSheet(f"font-size: 32px; color: {COLORS['text_primary']};")
        layout.addWidget(title)

        # Scheduled time label
        scheduled_label = QLabel(f"Scheduled for: {format_scheduled(self._scheduled_time)}")
        scheduled_label.setProperty("subheading", True)
        scheduled_label.setAlignment(Qt.AlignmentFlag.AlignCenter)
        scheduled_label.setStyleSheet(f"color: {COLORS['text_muted']}; font-size: 16px;")
        layout.addWidget(scheduled_label)

        # Countdown display
        self._countdown_label = QLabel("00:00:00")
        self._countdown_label.setProperty("heading", True)
        self._countdown_label.setAlignment(Qt.AlignmentFlag.AlignCenter)
        countdown_font = QFont()
        countdown_font.setPointSize(72)
        countdown_font.setBold(True)
        self._countdown_label.setFont(countdown_font)
        self._countdown_label.setStyleSheet(f"""
            color: {COLORS['accent_blue']};
            background-color: {COLORS['bg_secondary']};
            border-radius: 16px;
            padding: 32px;
        """)
        layout.addWidget(self._countdown_label)

        # Status message
        self._status_label = QLabel("Waiting for scheduled start time...")
        self._status_label.setProperty("muted", True)
        self._status_label.setAlignment(Qt.AlignmentFlag.AlignCenter)
        self._status_label.setStyleSheet(f"color: {COLORS['text_muted']}; font-size: 14px;")
        layout.addWidget(self._status_label)

        layout.addStretch()

        # Cancel/Back button
        btn_layout = QHBoxLayout()
        btn_layout.setAlignment(Qt.AlignmentFlag.AlignCenter)
        self._btn_cancel = QPushButton("Back to Welcome")
        self._btn_cancel.setProperty("secondary", True)
        self._btn_cancel.setMinimumSize(200, 50)
        self._btn_cancel.setStyleSheet(f"font-size: 14px;")
        self._btn_cancel.clicked.connect(self.reject)
        btn_layout.addWidget(self._btn_cancel)
        layout.addLayout(btn_layout)

    def _start_timer(self) -> None:
        self._timer = QTimer(self)
        self._timer.setInterval(1000)  # 1 second
        self._timer.timeout.connect(self._update_countdown)
        self._timer.start()
        # Initial update
        self._update_countdown()

    def _update_countdown(self) -> None:
        remaining = seconds_until(self._scheduled_time)
        if remaining <= 0:
            self._timer.stop()
            self._countdown_label.setText("00:00:00")
            self._status_label.setText("Test is now available. Starting...")
            self._status_label.setStyleSheet(f"color: {COLORS['accent_green']}; font-size: 14px; font-weight: 500;")
            # Auto-accept after a brief pause
            QTimer.singleShot(500, self.accept)
            return

        self._countdown_label.setText(format_remaining(remaining))

    def closeEvent(self, event) -> None:
        if self._timer:
            self._timer.stop()
        super().closeEvent(event)


def run_test_countdown(exam_title: str, scheduled_time, parent=None) -> bool:
    """
    Show the countdown dialog and return True if it completed (time reached),
    False if user cancelled.

    Args:
        exam_title: Title of the exam.
        scheduled_time: datetime object for when the test becomes available.
        parent: Parent widget.

    Returns:
        True if countdown finished, False if cancelled.
    """
    dialog = TestCountdownDialog(exam_title, scheduled_time, parent)
    return dialog.exec() == QDialog.DialogCode.Accepted
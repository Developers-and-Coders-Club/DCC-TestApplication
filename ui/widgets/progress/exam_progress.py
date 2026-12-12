"""
Exam Progress Bar Widget.

Displays exam progress with question navigation and answer tracking.
"""

from PyQt6.QtWidgets import (
    QWidget, QVBoxLayout, QHBoxLayout, QLabel, QProgressBar,
    QScrollArea, QPushButton
)
from PyQt6.QtCore import Qt, pyqtSignal
from PyQt6.QtGui import QFont

from ui.utils.styles import COLORS


class ExamProgressBar(QWidget):
    """
    Exam progress widget with progress bar, question navigator, and statistics.
    
    Features:
    - Progress bar with percentage
    - Question navigator (clickable buttons for each question)
    - Answered/unanswered state tracking
    - Current question indicator
    """
    
    # Signal emitted when user clicks a question in navigator
    question_selected = pyqtSignal(int)  # question_index
    
    def __init__(self, parent=None):
        super().__init__(parent)
        self._total_questions = 0
        self._current_question = 0
        self._answered_questions = set()
        self._nav_buttons = []
        
        self._init_ui()
    
    def _init_ui(self) -> None:
        """Initialize the UI."""
        layout = QVBoxLayout(self)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(8)
        
        # Progress header row
        header_layout = QHBoxLayout()
        header_layout.setSpacing(8)
        
        self._progress_label = QLabel("Question 0 of 0")
        self._progress_label.setProperty("muted", True)
        self._progress_label.setAlignment(Qt.AlignmentFlag.AlignLeft)
        header_layout.addWidget(self._progress_label, 1)
        
        self._progress_percent = QLabel("0%")
        self._progress_percent.setProperty("muted", True)
        self._progress_percent.setAlignment(Qt.AlignmentFlag.AlignRight)
        self._progress_percent.setMinimumWidth(40)
        header_layout.addWidget(self._progress_percent)
        
        layout.addLayout(header_layout)
        
        # Progress bar
        self._progress_bar = QProgressBar()
        self._progress_bar.setRange(0, 100)
        self._progress_bar.setValue(0)
        self._progress_bar.setFixedHeight(8)
        self._progress_bar.setTextVisible(False)
        self._progress_bar.setStyleSheet(f"""
            QProgressBar {{
                background-color: {COLORS['bg_secondary']};
                border: none;
                border-radius: 4px;
            }}
            QProgressBar::chunk {{
                background-color: {COLORS['accent_blue']};
                border-radius: 4px;
            }}
        """)
        layout.addWidget(self._progress_bar)
        
        # Question navigator
        nav_label = QLabel("Questions:")
        nav_label.setStyleSheet("font-size: 14px; font-weight: 600;")
        nav_label.setProperty("muted", True)
        layout.addWidget(nav_label)
        
        # Scrollable navigator
        self._nav_container = QWidget()
        self._nav_layout = QHBoxLayout(self._nav_container)
        self._nav_layout.setContentsMargins(0, 0, 0, 0)
        self._nav_layout.setSpacing(6)
        self._nav_layout.setAlignment(Qt.AlignmentFlag.AlignLeft)
        
        self._nav_scroll = QScrollArea()
        self._nav_scroll.setWidget(self._nav_container)
        self._nav_scroll.setWidgetResizable(True)
        self._nav_scroll.setHorizontalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAsNeeded)
        self._nav_scroll.setVerticalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAlwaysOff)
        self._nav_scroll.setFixedHeight(44)
        self._nav_scroll.setStyleSheet("""
            QScrollArea { border: none; background: transparent; }
            QScrollArea > QWidget > QWidget { background: transparent; }
        """)
        
        layout.addWidget(self._nav_scroll)
    
    def set_total_questions(self, total: int) -> None:
        """Set total number of questions and rebuild navigator."""
        self._total_questions = total
        self._rebuild_navigator()
        self._update_display()
    
    def _rebuild_navigator(self) -> None:
        """Rebuild navigator buttons."""
        # Clear existing
        for btn in self._nav_buttons:
            btn.deleteLater()
        self._nav_buttons = []
        
        while self._nav_layout.count():
            item = self._nav_layout.takeAt(0)
            if item.widget():
                item.widget().deleteLater()
        
        # Create buttons
        for i in range(self._total_questions):
            btn = QPushButton(str(i + 1))
            btn.setFixedSize(36, 36)
            btn.setStyleSheet("padding: 0px; font-size: 15px; font-weight: 600;")
            btn.setCheckable(True)
            btn.setCursor(Qt.CursorShape.PointingHandCursor)
            btn.clicked.connect(lambda checked, idx=i: self.question_selected.emit(idx))
            self._nav_buttons.append(btn)
            self._nav_layout.addWidget(btn)
        
        self._nav_layout.addStretch()
    
    def set_current_question(self, index: int) -> None:
        """Set the current question index (0-based)."""
        self._current_question = max(0, min(index, self._total_questions - 1))
        self._update_display()
    
    def mark_answered(self, question_index: int, answered: bool = True) -> None:
        """Mark a question as answered or unanswered."""
        if 0 <= question_index < self._total_questions:
            if answered:
                self._answered_questions.add(question_index)
            else:
                self._answered_questions.discard(question_index)
            self._update_navigator_buttons()
            self._update_display()
    
    def set_answers(self, answered_indices: set) -> None:
        """Set multiple answered questions at once."""
        self._answered_questions = set(answered_indices)
        self._update_navigator_buttons()
        self._update_display()
    
    def _update_navigator_buttons(self) -> None:
        """Update navigator button visual states."""
        for i, btn in enumerate(self._nav_buttons):
            btn.setChecked(i == self._current_question)
            
            if i in self._answered_questions:
                btn.setProperty("answered", True)
            else:
                btn.setProperty("answered", False)
            
            btn.style().unpolish(btn)
            btn.style().polish(btn)
    
    def _update_display(self) -> None:
        """Update progress bar and labels."""
        if self._total_questions > 0:
            answered_count = len(self._answered_questions)
            percent = int((answered_count / self._total_questions) * 100)
            
            self._progress_bar.setValue(percent)
            self._progress_label.setText(f"Question {self._current_question + 1} of {self._total_questions}")
            self._progress_percent.setText(f"{percent}%")
        else:
            self._progress_bar.setValue(0)
            self._progress_label.setText("Question 0 of 0")
            self._progress_percent.setText("0%")
        
        self._update_navigator_buttons()
    
    @property
    def total_questions(self) -> int:
        return self._total_questions
    
    @property
    def current_question(self) -> int:
        return self._current_question
    
    @property
    def answered_count(self) -> int:
        return len(self._answered_questions)
    
    @property
    def progress_percent(self) -> int:
        if self._total_questions == 0:
            return 0
        return int((len(self._answered_questions) / self._total_questions) * 100)
    
    def get_unanswered_indices(self) -> list:
        """Get list of unanswered question indices."""
        return [i for i in range(self._total_questions) if i not in self._answered_questions]
    
    def is_complete(self) -> bool:
        """Check if all questions are answered."""
        return len(self._answered_questions) == self._total_questions


class CompactProgressBar(QWidget):
    """
    Compact progress bar for top bar usage.
    
    Shows only the progress bar with percentage label.
    """
    
    def __init__(self, parent=None):
        super().__init__(parent)
        self._total = 0
        self._answered = 0
        self._init_ui()
    
    def _init_ui(self) -> None:
        layout = QVBoxLayout(self)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(4)
        
        header_layout = QHBoxLayout()
        self._label = QLabel("Question 0 of 0")
        self._label.setProperty("muted", True)
        header_layout.addWidget(self._label)
        
        self._percent = QLabel("0%")
        self._percent.setProperty("muted", True)
        self._percent.setAlignment(Qt.AlignmentFlag.AlignRight)
        self._percent.setMinimumWidth(40)
        header_layout.addWidget(self._percent)
        
        layout.addLayout(header_layout)
        
        self._bar = QProgressBar()
        self._bar.setRange(0, 100)
        self._bar.setValue(0)
        self._bar.setFixedHeight(8)
        self._bar.setTextVisible(False)
        self._bar.setStyleSheet(f"""
            QProgressBar {{
                background-color: {COLORS['bg_secondary']};
                border: none;
                border-radius: 4px;
            }}
            QProgressBar::chunk {{
                background-color: {COLORS['accent_blue']};
                border-radius: 4px;
            }}
        """)
        layout.addWidget(self._bar)
    
    def update_progress(self, current: int, total: int, answered: int) -> None:
        """Update progress display."""
        self._total = total
        self._answered = answered
        
        if total > 0:
            percent = int((answered / total) * 100)
            self._bar.setValue(percent)
            self._label.setText(f"Question {current + 1} of {total}")
            self._percent.setText(f"{percent}%")
        else:
            self._bar.setValue(0)
            self._label.setText("Question 0 of 0")
            self._percent.setText("0%")